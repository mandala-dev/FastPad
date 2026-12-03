#include "CodeReview.h"
#include "../Review/Scanner.h"

#include <mutex>
#include <vector>

namespace
{
std::string utf8(const std::wstring& text)
{
    std::vector<gunichar> codepoints(text.begin(), text.end());
    if (codepoints.empty())
        return {};
    auto* converted = g_ucs4_to_utf8(codepoints.data(), codepoints.size(), nullptr, nullptr, nullptr);
    std::string result(converted ? converted : "");
    g_free(converted);
    return result;
}

struct ScanJob
{
    std::filesystem::path root, engine;
    std::atomic_bool stop{false};
    std::mutex mutex;
    std::vector<Finding> pending;
    std::string status;
    bool complete = false;
};

struct Review
{
    GtkWindow* parent;
    GtkWidget* frame;
    GtkWidget* status;
    GtkWidget* showAll;
    GtkTreeView* view;
    GtkTreeModelFilter* filter;
    GtkListStore* store;
    OpenReviewLocation open;
    std::shared_ptr<ScanJob> job;
    std::vector<Finding> findings;
    guint timer{};
};

void run(GTask* task, gpointer, gpointer data, GCancellable*)
{
    auto& job = **static_cast<std::shared_ptr<ScanJob>*>(data);
    bool inGit = false;
    std::string summary;
    try
    {
        summary = utf8(Scan(job.root, job.engine, job.stop, inGit, [&](Finding finding) {
            std::lock_guard lock(job.mutex);
            job.pending.push_back(std::move(finding));
        }, [&](std::wstring progress) {
            std::lock_guard lock(job.mutex);
            job.status = utf8(progress);
        }));
    }
    catch (const std::exception& error)
    {
        summary = error.what();
    }
    {
        std::lock_guard lock(job.mutex);
        job.status = job.stop ? "Scan stopped." : std::move(summary);
        job.complete = true;
    }
    g_task_return_boolean(task, TRUE);
}

gboolean refresh(gpointer data)
{
    auto& review = *static_cast<Review*>(data);
    auto& job = *review.job;
    std::vector<Finding> pending;
    std::string status;
    bool complete;
    {
        std::lock_guard lock(job.mutex);
        job.pending.swap(pending);
        status = job.status;
        complete = job.complete;
    }
    gtk_label_set_text(GTK_LABEL(review.status), status.c_str());
    for (auto& f : pending)
    {
        int index = review.findings.size();
        auto* display = g_filename_display_name(f.first.file.c_str());
        gtk_list_store_insert_with_values(review.store, nullptr, -1, 0, utf8(f.kind).c_str(), 1, display,
            2, f.first.line, 3, utf8(f.detail).c_str(), 4, index, 5, f.first.changed || f.other.changed, -1);
        g_free(display);
        review.findings.push_back(std::move(f));
    }
    if (complete)
        review.timer = 0;
    return !complete;
}

void jump(Review& review, bool other)
{
    GtkTreeIter iter;
    auto* selection = gtk_tree_view_get_selection(review.view);
    if (!gtk_tree_selection_get_selected(selection, nullptr, &iter))
        return;
    int index;
    gtk_tree_model_get(GTK_TREE_MODEL(review.filter), &iter, 4, &index, -1);
    auto& finding = review.findings.at(index);
    const auto& spot = other ? finding.other : finding.first;
    if (spot.file.empty())
        return;
    auto path = review.job->root / spot.file;
    auto* file = g_file_new_for_path(path.c_str());
    review.open(gtk_window_get_application(review.parent), file, spot.line);
    g_object_unref(file);
}
}

void showCodeReview(GtkWindow* parent, GFile* folder, OpenReviewLocation open)
{
    if (auto* existing = g_object_get_data(G_OBJECT(parent), "code-review"))
    {
        gtk_window_present(GTK_WINDOW(existing));
        return;
    }
    auto* path = g_file_get_path(folder);
    auto* engine = g_find_program_in_path("cppcheck");
    if (!engine || !path)
    {
        auto* message = gtk_message_dialog_new(parent, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_CLOSE,
            "%s", engine ? "Choose a local workspace to review." : "Code Review requires cppcheck on PATH.");
        gtk_dialog_run(GTK_DIALOG(message));
        gtk_widget_destroy(message);
        g_free(path);
        g_free(engine);
        return;
    }
    auto job = std::make_shared<ScanJob>();
    job->root = path;
    job->engine = engine;
    g_free(path);
    g_free(engine);
    auto* dialog = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(dialog), "Code Review");
    gtk_window_set_transient_for(GTK_WINDOW(dialog), parent);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 900, 480);
    auto* layout = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(layout), 8);
    gtk_container_add(GTK_CONTAINER(dialog), layout);
    auto* status = gtk_label_new("Starting Cppcheck…");
    gtk_label_set_ellipsize(GTK_LABEL(status), PANGO_ELLIPSIZE_MIDDLE);
    gtk_widget_set_halign(status, GTK_ALIGN_START);
    gtk_container_add(GTK_CONTAINER(layout), status);
    auto* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_container_add(GTK_CONTAINER(layout), row);
    auto* showAll = gtk_check_button_new_with_label("Show all findings");
    gtk_container_add(GTK_CONTAINER(row), showAll);
    auto* stop = gtk_button_new_with_label("Stop scan");
    gtk_container_add(GTK_CONTAINER(row), stop);
    auto* first = gtk_button_new_with_label("Open location");
    gtk_container_add(GTK_CONTAINER(row), first);
    auto* second = gtk_button_new_with_label("Open duplicate");
    gtk_container_add(GTK_CONTAINER(row), second);
    auto* store = gtk_list_store_new(6, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_INT, G_TYPE_BOOLEAN);
    auto* filter = GTK_TREE_MODEL_FILTER(gtk_tree_model_filter_new(GTK_TREE_MODEL(store), nullptr));
    auto* view = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(filter)));
    g_object_unref(filter);
    g_object_unref(store);
    auto* review = new Review{parent, dialog, status, showAll, view, filter, store, open, job, {}};
    gtk_tree_model_filter_set_visible_func(filter, +[](GtkTreeModel* model, GtkTreeIter* iter, gpointer data) -> gboolean {
        auto& review = *static_cast<Review*>(data);
        gboolean changed;
        gtk_tree_model_get(model, iter, 5, &changed, -1);
        return changed || gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(review.showAll));
    }, review, nullptr);
    g_signal_connect_swapped(showAll, "toggled", G_CALLBACK(gtk_tree_model_filter_refilter), filter);
    const char* labels[] = {"Finding", "File", "Line", "Detail"};
    for (int i = 0; i < 4; ++i)
        gtk_tree_view_insert_column_with_attributes(view, -1, labels[i], gtk_cell_renderer_text_new(), "text", i, nullptr);
    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(view));
    gtk_box_pack_start(GTK_BOX(layout), scroll, TRUE, TRUE, 0);
    g_signal_connect(stop, "clicked", G_CALLBACK(+[](GtkButton* button, gpointer data) {
        static_cast<Review*>(data)->job->stop = true;
        gtk_widget_set_sensitive(GTK_WIDGET(button), FALSE);
    }), review);
    g_signal_connect(first, "clicked", G_CALLBACK(+[](GtkButton*, gpointer data) { jump(*static_cast<Review*>(data), false); }), review);
    g_signal_connect(second, "clicked", G_CALLBACK(+[](GtkButton*, gpointer data) { jump(*static_cast<Review*>(data), true); }), review);
    g_signal_connect(view, "row-activated", G_CALLBACK(+[](GtkTreeView*, GtkTreePath*, GtkTreeViewColumn*, gpointer data) {
        jump(*static_cast<Review*>(data), false);
    }), review);
    g_object_set_data(G_OBJECT(parent), "code-review", dialog);
    g_object_set_data_full(G_OBJECT(dialog), "review", review, [](gpointer data) { delete static_cast<Review*>(data); });
    g_signal_connect(dialog, "destroy", G_CALLBACK(+[](GtkWidget*, gpointer data) {
        auto& review = *static_cast<Review*>(data);
        review.job->stop = true;
        if (review.timer)
            g_source_remove(review.timer);
        g_object_set_data(G_OBJECT(review.parent), "code-review", nullptr);
    }), review);
    review->timer = g_timeout_add(100, refresh, review);
    auto* task = g_task_new(nullptr, nullptr, nullptr, nullptr);
    g_task_set_task_data(task, new std::shared_ptr<ScanJob>(job), [](gpointer data) {
        delete static_cast<std::shared_ptr<ScanJob>*>(data);
    });
    g_task_run_in_thread(task, run);
    g_object_unref(task);
    gtk_widget_show_all(dialog);
}
