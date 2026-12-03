#include "Workspace.h"
#include "Preferences.h"
#include "WorkspaceGit.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace
{
enum Column { Label, File, Directory, Loaded, Icon, Generation, Count };

struct Workspace;
struct DirectoryWatch
{
    Workspace& workspace;
    GtkTreeRowReference* row;
    GFileMonitor* monitor;
    guint timer{};

    ~DirectoryWatch()
    {
        if (timer)
            g_source_remove(timer);
        g_object_unref(monitor);
        gtk_tree_row_reference_free(row);
    }
};

struct Workspace
{
    GtkTreeView* tree;
    GtkApplication* app;
    OpenWorkspaceFile open;
    GFile* root{};
    GFile* reveal{};
    GCancellable* cancel{g_cancellable_new()};
    GCancellable* gitCancel{};
    WorkspaceStatus marks;
    std::map<std::string, std::unique_ptr<DirectoryWatch>> watches;
    guint gitTimer{};

    ~Workspace()
    {
        if (gitTimer)
            g_source_remove(gitTimer);
        if (gitCancel)
        {
            g_cancellable_cancel(gitCancel);
            g_object_unref(gitCancel);
        }
        g_cancellable_cancel(cancel);
        g_object_unref(cancel);
        g_clear_object(&root);
        g_clear_object(&reveal);
    }
};

void startStatus(Workspace& state)
{
    if (!state.root)
        return;
    if (state.gitCancel)
    {
        g_cancellable_cancel(state.gitCancel);
        g_clear_object(&state.gitCancel);
    }
    state.gitCancel = g_cancellable_new();
    auto* task = g_task_new(state.root, state.gitCancel, +[](GObject*, GAsyncResult* result, gpointer data) {
        auto* task = G_TASK(result);
        if (g_cancellable_is_cancelled(g_task_get_cancellable(task)))
            return;
        auto* marks = static_cast<WorkspaceStatus*>(g_task_propagate_pointer(task, nullptr));
        if (marks)
        {
            auto& state = *static_cast<Workspace*>(data);
            state.marks = std::move(*marks);
            delete marks;
            gtk_widget_queue_draw(GTK_WIDGET(state.tree));
        }
    }, &state);
    g_task_run_in_thread(task, +[](GTask* task, gpointer source, gpointer, GCancellable* cancel) {
        auto* marks = new WorkspaceStatus(readWorkspaceStatus(G_FILE(source), cancel));
        g_task_return_pointer(task, marks, [](gpointer data) { delete static_cast<WorkspaceStatus*>(data); });
    });
    g_object_unref(task);
}

struct Listing
{
    struct Entry { std::string name, display; bool directory; };
    GtkTreeRowReference* parent;
    GFile* folder;
    std::vector<Entry> entries;
    guint generation;

    ~Listing()
    {
        gtk_tree_row_reference_free(parent);
        g_object_unref(folder);
    }
};

void enumerate(GTask* task, gpointer, gpointer data, GCancellable* cancel)
{
    auto& listing = *static_cast<Listing*>(data);
    GError* error = nullptr;
    auto* files = g_file_enumerate_children(listing.folder,
        "standard::name,standard::display-name,standard::type", G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, cancel, &error);
    if (files)
    {
        while (auto* info = g_file_enumerator_next_file(files, cancel, &error))
        {
            const char* name = g_file_info_get_name(info);
            if (!g_str_equal(name, ".git"))
                listing.entries.push_back({name, g_file_info_get_display_name(info),
                    g_file_info_get_file_type(info) == G_FILE_TYPE_DIRECTORY});
            g_object_unref(info);
        }
        g_object_unref(files);
    }
    if (error)
    {
        g_task_return_error(task, error);
        return;
    }
    g_task_return_boolean(task, TRUE);
}

void selectRequestedFile(Workspace& state)
{
    if (!state.reveal)
        return;
    auto* model = gtk_tree_view_get_model(state.tree);
    GtkTreeIter node;
    if (!gtk_tree_model_get_iter_first(model, &node))
        return;
    while (true)
    {
        auto* path = gtk_tree_model_get_path(model, &node);
        gtk_tree_view_expand_row(state.tree, path, FALSE);
        gtk_tree_path_free(path);
        GtkTreeIter child;
        if (!gtk_tree_model_iter_children(model, &child, &node))
            return;
        bool descend = false;
        do
        {
            GFile* file = nullptr;
            gtk_tree_model_get(model, &child, File, &file, -1);
            if (!file)
                continue;
            bool found = g_file_equal(file, state.reveal);
            descend = g_file_has_prefix(state.reveal, file);
            g_object_unref(file);
            if (found)
            {
                auto* target = gtk_tree_model_get_path(model, &child);
                gtk_tree_view_set_cursor(state.tree, target, nullptr, FALSE);
                gtk_tree_view_scroll_to_cell(state.tree, target, nullptr, FALSE, 0, 0);
                gtk_tree_path_free(target);
                g_clear_object(&state.reveal);
                return;
            }
            if (descend)
            {
                node = child;
                break;
            }
        } while (gtk_tree_model_iter_next(model, &child));
        if (!descend)
            return;
    }
}

void loaded(GObject* object, GAsyncResult* result, gpointer data)
{
    auto* task = G_TASK(result);
    auto& listing = *static_cast<Listing*>(g_task_get_task_data(task));
    auto* path = gtk_tree_row_reference_get_path(listing.parent);
    if (!path || g_cancellable_is_cancelled(g_task_get_cancellable(task)))
    {
        if (path)
            gtk_tree_path_free(path);
        return;
    }
    auto* store = GTK_TREE_STORE(object);
    GtkTreeIter parent;
    gtk_tree_model_get_iter(GTK_TREE_MODEL(store), &parent, path);
    gtk_tree_path_free(path);
    guint generation = 0;
    gtk_tree_model_get(GTK_TREE_MODEL(store), &parent, Generation, &generation, -1);
    if (generation != listing.generation)
        return;

    std::map<std::string, GtkTreeIter> old;
    std::vector<GtkTreeIter> stale;
    GtkTreeIter row;
    if (gtk_tree_model_iter_children(GTK_TREE_MODEL(store), &row, &parent))
    {
        do
        {
            GFile* file = nullptr;
            gtk_tree_model_get(GTK_TREE_MODEL(store), &row, File, &file, -1);
            if (file)
            {
                auto* name = g_file_get_basename(file);
                old.emplace(name, row);
                g_free(name);
                g_object_unref(file);
            }
            else
                stale.push_back(row);
        } while (gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &row));
    }
    GError* error = nullptr;
    if (!g_task_propagate_boolean(task, &error))
    {
        GtkTreeIter message;
        gtk_tree_store_insert_with_values(store, &message, &parent, -1, Label, error->message, -1);
        g_error_free(error);
    }
    else
    {
        for (const auto& entry : listing.entries)
        {
            auto existing = old.find(entry.name);
            if (existing != old.end())
            {
                gboolean folder = FALSE;
                gtk_tree_model_get(GTK_TREE_MODEL(store), &existing->second, Directory, &folder, -1);
                if (static_cast<bool>(folder) == entry.directory)
                {
                    old.erase(existing);
                    continue;
                }
            }
            auto* child = g_file_get_child(listing.folder, entry.name.c_str());
            GtkTreeIter item;
            gtk_tree_store_insert_with_values(store, &item, &parent, -1, Label, entry.display.c_str(),
                File, child, Directory, entry.directory, Icon, entry.directory ? "folder" : "text-x-generic", -1);
            if (entry.directory)
            {
                GtkTreeIter dummy;
                gtk_tree_store_insert_with_values(store, &dummy, &item, -1, Label, "Loading…", -1);
            }
            g_object_unref(child);
        }
        for (auto& [name, iter] : old)
            stale.push_back(iter);
    }
    for (auto iter : stale)
        gtk_tree_store_remove(store, &iter);
    selectRequestedFile(*static_cast<Workspace*>(data));
}

void requestListing(Workspace& workspace, GtkTreeIter& iter, GtkTreePath* path)
{
    auto* model = gtk_tree_view_get_model(workspace.tree);
    guint generation = 0;
    GFile* folder = nullptr;
    gtk_tree_model_get(model, &iter, Generation, &generation, File, &folder, -1);
    if (!folder)
        return;
    gtk_tree_store_set(GTK_TREE_STORE(model), &iter, Loaded, TRUE, Generation, ++generation, -1);
    auto* task = g_task_new(model, workspace.cancel, loaded, &workspace);
    g_task_set_task_data(task, new Listing{gtk_tree_row_reference_new(model, path), folder, {}, generation},
        [](gpointer data) { delete static_cast<Listing*>(data); });
    g_task_run_in_thread(task, enumerate);
    g_object_unref(task);
}

void queueGitStatus(Workspace& state)
{
    if (!state.root || state.gitTimer)
        return;
    state.gitTimer = g_timeout_add(250, +[](gpointer data) -> gboolean {
        auto& state = *static_cast<Workspace*>(data);
        state.gitTimer = 0;
        startStatus(state);
        return G_SOURCE_REMOVE;
    }, &state);
}

void expand(GtkTreeView* tree, GtkTreeIter* iter, GtkTreePath* path, gpointer data)
{
    auto& workspace = *static_cast<Workspace*>(data);
    auto* model = gtk_tree_view_get_model(tree);
    gboolean started = FALSE;
    GFile* folder = nullptr;
    gtk_tree_model_get(model, iter, Loaded, &started, File, &folder, -1);
    if (!started && folder)
    {
        requestListing(workspace, *iter, path);
        std::erase_if(workspace.watches, [](const auto& entry) {
            return !gtk_tree_row_reference_valid(entry.second->row);
        });
        auto* monitor = g_file_monitor_directory(folder, G_FILE_MONITOR_WATCH_MOVES, nullptr, nullptr);
        if (monitor)
        {
            auto* watch = new DirectoryWatch{workspace, gtk_tree_row_reference_new(model, path), monitor};
            char* uri = g_file_get_uri(folder);
            workspace.watches[uri].reset(watch);
            g_free(uri);
            g_signal_connect(monitor, "changed", G_CALLBACK(+[](GFileMonitor*, GFile*, GFile*, GFileMonitorEvent event, gpointer data) {
                auto& watch = *static_cast<DirectoryWatch*>(data);
                queueGitStatus(watch.workspace);
                if (event != G_FILE_MONITOR_EVENT_CREATED && event != G_FILE_MONITOR_EVENT_DELETED &&
                    event != G_FILE_MONITOR_EVENT_RENAMED && event != G_FILE_MONITOR_EVENT_MOVED_IN &&
                    event != G_FILE_MONITOR_EVENT_MOVED_OUT)
                    return;
                if (watch.timer)
                    g_source_remove(watch.timer);
                watch.timer = g_timeout_add(150, +[](gpointer data) -> gboolean {
                    auto& watch = *static_cast<DirectoryWatch*>(data);
                    watch.timer = 0;
                    if (auto* path = gtk_tree_row_reference_get_path(watch.row))
                    {
                        GtkTreeIter iter;
                        if (gtk_tree_model_get_iter(gtk_tree_row_reference_get_model(watch.row), &iter, path))
                            requestListing(watch.workspace, iter, path);
                        gtk_tree_path_free(path);
                    }
                    return G_SOURCE_REMOVE;
                }, &watch);
            }), watch);
        }
    }
    g_clear_object(&folder);
}

void activate(GtkTreeView* tree, GtkTreePath* path, GtkTreeViewColumn*, gpointer data)
{
    auto& workspace = *static_cast<Workspace*>(data);
    auto* model = gtk_tree_view_get_model(tree);
    GtkTreeIter iter;
    gtk_tree_model_get_iter(model, &iter, path);
    GFile* file = nullptr;
    gboolean directory = FALSE;
    gtk_tree_model_get(model, &iter, File, &file, Directory, &directory, -1);
    if (directory)
    {
        if (gtk_tree_view_row_expanded(tree, path))
            gtk_tree_view_collapse_row(tree, path);
        else
            gtk_tree_view_expand_row(tree, path, FALSE);
    }
    else if (file)
        workspace.open(workspace.app, file);
    g_clear_object(&file);
}
}

GtkWidget* createWorkspace(GtkApplication* app, OpenWorkspaceFile open)
{
    auto* pane = gtk_scrolled_window_new(nullptr, nullptr);
    auto* store = gtk_tree_store_new(Count, G_TYPE_STRING, G_TYPE_FILE, G_TYPE_BOOLEAN, G_TYPE_BOOLEAN, G_TYPE_STRING, G_TYPE_UINT);
    gtk_tree_sortable_set_sort_func(GTK_TREE_SORTABLE(store), Label, +[](GtkTreeModel* model, GtkTreeIter* left,
        GtkTreeIter* right, gpointer) -> gint {
        char *a, *b;
        gboolean folderA, folderB;
        gtk_tree_model_get(model, left, Label, &a, Directory, &folderA, -1);
        gtk_tree_model_get(model, right, Label, &b, Directory, &folderB, -1);
        int order = folderA != folderB ? folderB - folderA : g_utf8_collate(a ? a : "", b ? b : "");
        g_free(a);
        g_free(b);
        return order;
    }, nullptr, nullptr);
    gtk_tree_sortable_set_sort_column_id(GTK_TREE_SORTABLE(store), Label, GTK_SORT_ASCENDING);
    auto* tree = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(store)));
    g_object_unref(store);
    auto* state = new Workspace{tree, app, open};
    g_object_set_data_full(G_OBJECT(pane), "workspace", state, [](gpointer data) { delete static_cast<Workspace*>(data); });
    gtk_tree_view_set_headers_visible(tree, FALSE);
    gtk_tree_view_set_activate_on_single_click(tree, TRUE);
    auto* column = gtk_tree_view_column_new();
    auto* icon = gtk_cell_renderer_pixbuf_new();
    gtk_tree_view_column_pack_start(column, icon, FALSE);
    gtk_tree_view_column_add_attribute(column, icon, "icon-name", Icon);
    auto* text = gtk_cell_renderer_text_new();
    gtk_tree_view_column_pack_start(column, text, TRUE);
    gtk_tree_view_column_add_attribute(column, text, "text", Label);
    auto* badge = gtk_cell_renderer_text_new();
    gtk_tree_view_column_pack_end(column, badge, FALSE);
    gtk_tree_view_column_set_cell_data_func(column, badge, +[](GtkTreeViewColumn*, GtkCellRenderer* renderer,
        GtkTreeModel* model, GtkTreeIter* iter, gpointer data) {
        auto& workspace = *static_cast<Workspace*>(data);
        GFile* file = nullptr;
        gtk_tree_model_get(model, iter, File, &file, -1);
        auto* path = file ? g_file_get_path(file) : nullptr;
        auto mark = path ? workspace.marks.find(path) : workspace.marks.end();
        std::string text;
        if (mark != workspace.marks.end())
        {
            if (mark->second.index != ' ') text += mark->second.index;
            if (mark->second.worktree != ' ' && mark->second.worktree != '?') text += mark->second.worktree;
        }
        g_object_set(renderer, "text", text.c_str(), "weight", PANGO_WEIGHT_BOLD, nullptr);
        g_free(path);
        g_clear_object(&file);
    }, state, nullptr);
    gtk_tree_view_append_column(tree, column);
    g_signal_connect(tree, "row-expanded", G_CALLBACK(expand), state);
    g_signal_connect(tree, "row-activated", G_CALLBACK(activate), state);
    gtk_container_add(GTK_CONTAINER(pane), GTK_WIDGET(tree));
    return pane;
}

GFile* workspaceFolder(GtkWidget* pane)
{
    return static_cast<Workspace*>(g_object_get_data(G_OBJECT(pane), "workspace"))->root;
}

void setWorkspaceFolder(GtkWidget* pane, GFile* directory)
{
    auto& state = *static_cast<Workspace*>(g_object_get_data(G_OBJECT(pane), "workspace"));
    g_cancellable_cancel(state.cancel);
    g_object_unref(state.cancel);
    state.cancel = g_cancellable_new();
    g_clear_object(&state.reveal);
    g_set_object(&state.root, directory);
    state.watches.clear();
    state.marks.clear();
    startStatus(state);
    Preferences::get().remember("folders", directory);
    auto* store = GTK_TREE_STORE(gtk_tree_view_get_model(state.tree));
    gtk_tree_store_clear(store);
    GtkTreeIter root, placeholder;
    auto* name = g_file_get_parse_name(directory);
    gtk_tree_store_insert_with_values(store, &root, nullptr, 0, Label, name, File, directory,
        Directory, TRUE, Icon, "folder", -1);
    g_free(name);
    gtk_tree_store_insert_with_values(store, &placeholder, &root, 0, Label, "Loading…", -1);
    auto* path = gtk_tree_path_new_first();
    gtk_tree_view_expand_row(state.tree, path, FALSE);
    gtk_tree_path_free(path);
    gtk_widget_show(pane);
}

void refreshWorkspaceStatus(GtkWidget* pane)
{
    auto& state = *static_cast<Workspace*>(g_object_get_data(G_OBJECT(pane), "workspace"));
    queueGitStatus(state);
}


void revealWorkspaceFile(GtkWidget* pane, GFile* file)
{
    auto& state = *static_cast<Workspace*>(g_object_get_data(G_OBJECT(pane), "workspace"));
    if (!state.root || !g_file_has_prefix(file, state.root))
    {
        auto* parent = g_file_get_parent(file);
        if (!parent)
            return;
        setWorkspaceFolder(pane, parent);
        g_object_unref(parent);
    }
    gtk_widget_show(pane);
    g_set_object(&state.reveal, file);
    selectRequestedFile(state);
}
