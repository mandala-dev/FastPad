#include "FolderSearch.h"

#include <charconv>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace
{
struct Match { std::string path, text; int line, column; };
struct Query
{
    std::string folder, text, glob;
    bool regex, matchCase, wholeWord;
    std::vector<Match> matches;
    bool truncated = false;
};

struct Search
{
    GtkWidget* dialog;
    GtkWidget* entry;
    GtkWidget* folder;
    GtkWidget* status;
    GtkListStore* results;
    GtkWidget *regex, *matchCase, *wholeWord, *glob;
    GCancellable* cancel{};

    void stop()
    {
        if (cancel)
        {
            g_cancellable_cancel(cancel);
            g_clear_object(&cancel);
        }
    }

    ~Search() { stop(); }
};

bool readNumber(std::string_view& line, int& number)
{
    auto colon = line.find(':');
    if (colon == line.npos)
        return false;
    auto parsed = std::from_chars(line.data(), line.data() + colon, number);
    if (parsed.ec != std::errc{} || parsed.ptr != line.data() + colon || number < 1)
        return false;
    line.remove_prefix(colon + 1);
    return true;
}

void run(GTask* task, gpointer, gpointer data, GCancellable* cancel)
{
    auto& query = *static_cast<Query*>(data);
    auto* launcher = g_subprocess_launcher_new(static_cast<GSubprocessFlags>(
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE));
    g_subprocess_launcher_set_cwd(launcher, query.folder.c_str());
    GError* error = nullptr;
    std::vector<const gchar*> args{"rg", "--no-config", "--no-heading", "--with-filename", "--null",
        "--line-number", "--column", "--color", "never", "--max-columns", "300", "--max-columns-preview"};
    args.push_back(query.matchCase ? "--case-sensitive" : "--ignore-case");
    if (!query.regex)
        args.push_back("--fixed-strings");
    if (query.wholeWord)
        args.push_back("--word-regexp");
    if (!query.glob.empty())
        args.insert(args.end(), {"--glob", query.glob.c_str()});
    args.insert(args.end(), {"-e", query.text.c_str(), "--", ".", nullptr});
    auto* process = g_subprocess_launcher_spawnv(launcher, args.data(), &error);
    g_object_unref(launcher);
    if (!process)
    {
        g_task_return_error(task, error);
        return;
    }
    auto* stream = g_data_input_stream_new(g_subprocess_get_stdout_pipe(process));
    while (!g_cancellable_is_cancelled(cancel))
    {
        gsize pathLength = 0;
        auto* path = g_data_input_stream_read_upto(stream, "\0", 1, &pathLength, cancel, &error);
        if (!path)
            break;
        // read_upto leaves the NUL separator buffered.
        g_data_input_stream_read_byte(stream, cancel, &error);
        auto* line = error ? nullptr : g_data_input_stream_read_line(stream, nullptr, cancel, &error);
        if (line)
        {
            std::string_view fields(line);
            int row = 0, col = 0;
            if (readNumber(fields, row) && readNumber(fields, col))
            {
                gchar* valid = g_utf8_make_valid(fields.data(), fields.size());
                query.matches.push_back({std::string(path, pathLength), valid, row, col});
                g_free(valid);
            }
        }
        g_free(path);
        g_free(line);
        if (error || query.matches.size() == 2000)
        {
            query.truncated = !error;
            break;
        }
    }
    if (error || query.truncated || g_cancellable_is_cancelled(cancel))
        g_subprocess_force_exit(process);
    else if (g_subprocess_wait(process, cancel, &error) &&
             (!g_subprocess_get_if_exited(process) || g_subprocess_get_exit_status(process) > 1))
        g_set_error_literal(&error, G_IO_ERROR, G_IO_ERROR_FAILED, "Search failed. Check the pattern, file filter, and folder permissions.");
    g_object_unref(stream);
    g_object_unref(process);
    if (error)
        g_task_return_error(task, error);
    else
        g_task_return_boolean(task, TRUE);
}

void finished(GObject* object, GAsyncResult* result, gpointer)
{
    auto* task = G_TASK(result);
    auto* search = static_cast<Search*>(g_object_get_data(object, "folder-search"));
    if (!search || search->cancel != g_task_get_cancellable(task))
        return;
    const auto& query = *static_cast<Query*>(g_task_get_task_data(task));
    GError* error = nullptr;
    g_task_propagate_boolean(task, &error);
    for (const auto& match : query.matches)
    {
        gchar* path = g_build_filename(query.folder.c_str(), match.path.c_str(), nullptr);
        gchar* display = g_filename_display_name(match.path.c_str());
        gtk_list_store_insert_with_values(search->results, nullptr, -1, 0, display, 1, match.line,
            2, match.text.c_str(), 3, path, 4, match.column, -1);
        g_free(display);
        g_free(path);
    }
    std::string status = std::to_string(query.matches.size()) + " matching lines";
    if (query.truncated)
        status = "Showing the first 2000 matching lines";
    if (error)
    {
        status += std::string(" — ") + error->message;
        g_error_free(error);
    }
    gtk_label_set_text(GTK_LABEL(search->status), status.c_str());
    g_clear_object(&search->cancel);
}

void start(GtkWidget*, gpointer data)
{
    auto& search = *static_cast<Search*>(data);
    search.stop();
    gtk_list_store_clear(search.results);
    const char* text = gtk_entry_get_text(GTK_ENTRY(search.entry));
    if (!*text)
    {
        gtk_label_set_text(GTK_LABEL(search.status), "");
        gtk_widget_grab_focus(search.entry);
        return;
    }
    char* directory = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(search.folder));
    if (!directory)
    {
        gtk_label_set_text(GTK_LABEL(search.status), "Choose a local folder.");
        return;
    }
    auto active = [](GtkWidget* toggle) { return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)) != FALSE; };
    auto* query = new Query{directory, text, gtk_entry_get_text(GTK_ENTRY(search.glob)),
        active(search.regex), active(search.matchCase), active(search.wholeWord), {}};
    g_free(directory);
    gtk_label_set_text(GTK_LABEL(search.status), "Searching…");
    search.cancel = g_cancellable_new();
    auto* task = g_task_new(search.dialog, search.cancel, finished, nullptr);
    g_task_set_task_data(task, query, [](gpointer data) { delete static_cast<Query*>(data); });
    g_task_run_in_thread(task, run);
    g_object_unref(task);
}
}

void findInFolder(GtkWindow* parent, GFile* folder, OpenSearchMatch open)
{
    auto* dialog = gtk_dialog_new_with_buttons("Find in Folder", parent, GTK_DIALOG_MODAL,
        "_Close", GTK_RESPONSE_CLOSE, "_Open Match", GTK_RESPONSE_ACCEPT, nullptr);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 800, 480);
    auto* layout = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    gtk_container_set_border_width(GTK_CONTAINER(layout), 8);
    auto* controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    auto* entry = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Find in files");
    gtk_box_pack_start(GTK_BOX(controls), entry, TRUE, TRUE, 0);
    auto* chooser = gtk_file_chooser_button_new("Search folder", GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER);
    gtk_file_chooser_set_file(GTK_FILE_CHOOSER(chooser), folder, nullptr);
    gtk_container_add(GTK_CONTAINER(controls), chooser);
    auto* go = gtk_button_new_with_label("Search");
    gtk_container_add(GTK_CONTAINER(controls), go);
    gtk_container_add(GTK_CONTAINER(layout), controls);
    auto* options = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    auto* regex = gtk_check_button_new_with_label("Regex");
    auto* matchCase = gtk_check_button_new_with_label("Match case");
    auto* wholeWord = gtk_check_button_new_with_label("Whole word");
    for (auto* toggle : {regex, matchCase, wholeWord})
        gtk_container_add(GTK_CONTAINER(options), toggle);
    auto* glob = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(glob), "File pattern (e.g. *.cpp)");
    gtk_widget_set_tooltip_text(glob, "Include files matching this glob, or prefix it with ! to exclude matches.");
    gtk_widget_set_name(glob, "file-pattern");
    gtk_box_pack_start(GTK_BOX(options), glob, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(layout), options);
    auto* status = gtk_label_new("");
    gtk_widget_set_halign(status, GTK_ALIGN_START);
    gtk_container_add(GTK_CONTAINER(layout), status);
    auto* results = gtk_list_store_new(5, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT);
    auto* list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(results));
    g_object_unref(results);
    const char* titles[] = {"File", "Line", "Text"};
    for (int i = 0; i < 3; ++i)
        gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(list), -1, titles[i],
            gtk_cell_renderer_text_new(), "text", i, nullptr);
    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), list);
    gtk_box_pack_start(GTK_BOX(layout), scroll, TRUE, TRUE, 0);
    Search search{dialog, entry, chooser, status, results, regex, matchCase, wholeWord, glob};
    g_object_set_data(G_OBJECT(dialog), "folder-search", &search);
    g_signal_connect(go, "clicked", G_CALLBACK(start), &search);
    g_signal_connect(glob, "activate", G_CALLBACK(start), &search);
    g_signal_connect(entry, "activate", G_CALLBACK(start), &search);
    g_signal_connect(list, "row-activated", G_CALLBACK(+[](GtkTreeView*, GtkTreePath*, GtkTreeViewColumn*, gpointer dialog) {
        gtk_dialog_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
    }), dialog);
    gtk_widget_show_all(dialog);
    gtk_widget_grab_focus(entry);
    GFile* file = nullptr;
    int line = 0, column = 0;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
    {
        GtkTreeIter iter;
        auto* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(list));
        if (gtk_tree_selection_get_selected(selection, nullptr, &iter))
        {
            char* path = nullptr;
            gtk_tree_model_get(GTK_TREE_MODEL(results), &iter, 3, &path, 1, &line, 4, &column, -1);
            file = g_file_new_for_path(path);
            g_free(path);
        }
    }
    search.stop();
    g_object_set_data(G_OBJECT(dialog), "folder-search", nullptr);
    gtk_widget_destroy(dialog);
    if (file)
    {
        open(gtk_window_get_application(parent), file, line, column);
        g_object_unref(file);
    }
}
