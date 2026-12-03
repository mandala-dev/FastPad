#include "DependencyView.h"
#include <algorithm>
#include <memory>

namespace
{
constexpr int width = 206, height = 42, columnStep = 290, rowStep = 66;
struct Diagram
{
    GtkWidget* dialog;
    GtkWidget* canvas;
    GtkWidget* status;
    GtkWidget* unresolved;
    std::filesystem::path root, active, selected;
    Includes::Buffers edits;
    Includes::Graph graph;
    std::vector<std::pair<int,int>> positions;
    std::atomic_bool stop{false};
    std::string error;
};

void arrange(Diagram& view)
{
    auto* children = gtk_container_get_children(GTK_CONTAINER(view.canvas));
    for (auto* item = children; item; item = item->next)
        gtk_widget_destroy(GTK_WIDGET(item->data));
    g_list_free(children);
    bool unresolved = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(view.unresolved));
    int left = 0, right = 0, bottom = 0, visible = 0;
    for (const auto& node : view.graph.nodes)
        if (unresolved || !node.path.empty())
            left = std::min(left, node.level);
    std::map<int,int> rows;
    view.positions.assign(view.graph.nodes.size(), {-1,-1});
    for (size_t i = 0; i < view.graph.nodes.size(); ++i)
    {
        const auto& node = view.graph.nodes[i];
        if (!unresolved && node.path.empty())
            continue;
        int x = 16 + (node.level - left) * columnStep;
        int y = 16 + rows[node.level]++ * rowStep;
        view.positions[i] = {x,y};
        right = std::max(right, x + width);
        bottom = std::max(bottom, y + height);
        ++visible;
        auto* button = gtk_button_new_with_label(node.name.c_str());
        gtk_label_set_ellipsize(GTK_LABEL(gtk_bin_get_child(GTK_BIN(button))), PANGO_ELLIPSIZE_MIDDLE);
        gtk_widget_set_tooltip_text(button, node.name.c_str());
        gtk_widget_set_size_request(button, width, height);
        gtk_widget_set_sensitive(button, !node.path.empty());
        g_object_set_data(G_OBJECT(button), "node-index", GSIZE_TO_POINTER(i));
        if (node.path == view.active)
            gtk_style_context_add_class(gtk_widget_get_style_context(button), GTK_STYLE_CLASS_SUGGESTED_ACTION);
        g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkButton* button, gpointer data) {
            auto& view = *static_cast<Diagram*>(data);
            auto i = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(button), "node-index"));
            view.selected = view.graph.nodes[i].path;
            gtk_dialog_response(GTK_DIALOG(view.dialog), GTK_RESPONSE_ACCEPT);
        }), &view);
        gtk_layout_put(GTK_LAYOUT(view.canvas), button, x, y);
        gtk_widget_show(button);
    }
    gtk_layout_set_size(GTK_LAYOUT(view.canvas), right + 16, bottom + 16);
    const char* message = "Included by  →  Active file  →  Includes";
    if (visible <= 1)
        message = unresolved ? "No literal include relationships found." : "No resolved workspace dependencies.";
    if (view.graph.incomplete)
        message = "Some files could not be scanned.";
    gtk_label_set_text(GTK_LABEL(view.status), view.error.empty() ? message : view.error.c_str());
    gtk_widget_queue_draw(view.canvas);
}

gboolean drawLinks(GtkWidget* canvas, cairo_t* cr, gpointer data)
{
    auto& view = *static_cast<Diagram*>(data);
    if (!gtk_cairo_should_draw_window(cr, gtk_layout_get_bin_window(GTK_LAYOUT(canvas))))
        return FALSE;
    cairo_save(cr);
    gtk_cairo_transform_to_window(cr, canvas, gtk_layout_get_bin_window(GTK_LAYOUT(canvas)));
    GdkRGBA color{};
    gtk_style_context_get_color(gtk_widget_get_style_context(canvas), GTK_STATE_FLAG_NORMAL, &color);
    cairo_set_source_rgba(cr, color.red, color.green, color.blue, 0.6);
    for (auto [from, to] : view.graph.edges)
    {
        if (from >= view.positions.size() || to >= view.positions.size())
            continue;
        auto [x1,y1] = view.positions[from];
        auto [x2,y2] = view.positions[to];
        if (x1 < 0 || x2 < 0)
            continue;
        x1 += width;
        y1 += height / 2;
        y2 += height / 2;
        cairo_move_to(cr, x1, y1);
        auto mid = (x1 + x2) / 2;
        cairo_curve_to(cr, mid, y1, mid, y2, x2, y2);
        cairo_move_to(cr, x2 - 7, y2 - 4);
        cairo_line_to(cr, x2, y2);
        cairo_line_to(cr, x2 - 7, y2 + 4);
    }
    cairo_stroke(cr);
    cairo_restore(cr);
    return FALSE;
}
}

std::filesystem::path chooseDependency(GtkWindow* parent, const std::filesystem::path& root,
    const std::filesystem::path& active, Includes::Buffers edits)
{
    auto view = std::make_shared<Diagram>();
    view->root = root;
    view->active = active;
    view->edits = std::move(edits);
    view->dialog = gtk_dialog_new_with_buttons("File Dependencies", parent, GTK_DIALOG_MODAL,
        "_Close", GTK_RESPONSE_CLOSE, nullptr);
    gtk_window_set_default_size(GTK_WINDOW(view->dialog), 950, 510);
    auto* box = gtk_dialog_get_content_area(GTK_DIALOG(view->dialog));
    view->status = gtk_label_new("Scanning workspace includes…");
    gtk_container_add(GTK_CONTAINER(box), view->status);
    view->unresolved = gtk_check_button_new_with_label("Show unresolved includes");
    gtk_container_add(GTK_CONTAINER(box), view->unresolved);
    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    view->canvas = gtk_layout_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), view->canvas);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
    g_signal_connect(view->canvas, "draw", G_CALLBACK(drawLinks), view.get());
    gtk_widget_set_sensitive(view->unresolved, FALSE);
    auto* task = g_task_new(nullptr, nullptr, +[](GObject*, GAsyncResult* result, gpointer) {
        auto view = *static_cast<std::shared_ptr<Diagram>*>(g_task_get_task_data(G_TASK(result)));
        if (view->stop)
            return;
        GError* error = nullptr;
        auto* graph = static_cast<Includes::Graph*>(g_task_propagate_pointer(G_TASK(result), &error));
        if (graph)
        {
            view->graph = std::move(*graph);
            delete graph;
        }
        else
        {
            view->error = error->message;
            g_error_free(error);
        }
        arrange(*view);
        gtk_widget_set_sensitive(view->unresolved, TRUE);
        g_signal_connect(view->unresolved, "toggled", G_CALLBACK(+[](GtkToggleButton*, gpointer data) {
            arrange(*static_cast<Diagram*>(data));
        }), view.get());
        for (size_t i = 0; i < view->graph.nodes.size(); ++i)
            if (view->graph.nodes[i].path == view->active)
            {
                auto* adjustment = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view->canvas));
                gtk_adjustment_set_value(adjustment, view->positions[i].first - 250);
                break;
            }
    }, nullptr);
    g_task_set_task_data(task, new std::shared_ptr<Diagram>(view), [](gpointer data) {
        delete static_cast<std::shared_ptr<Diagram>*>(data);
    });
    g_task_run_in_thread(task, +[](GTask* task, gpointer, gpointer data, GCancellable*) {
        auto view = *static_cast<std::shared_ptr<Diagram>*>(data);
        try
        {
            auto* graph = new Includes::Graph(Includes::Scan(view->root, view->active, view->edits, view->stop));
            g_task_return_pointer(task, graph, [](gpointer data) { delete static_cast<Includes::Graph*>(data); });
        }
        catch (const std::exception& e)
        {
            g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "%s", e.what());
        }
    });
    g_object_unref(task);
    gtk_widget_show_all(view->dialog);
    gtk_dialog_run(GTK_DIALOG(view->dialog));
    view->stop = true;
    gtk_widget_destroy(view->dialog);
    return view->selected;
}
