#include "ChoiceList.h"

int chooseRow(GtkWindow* parent, const char* title, const char* prompt, const char* accept,
              const std::vector<ChoiceRow>& rows, int initial)
{
    auto* dialog = gtk_dialog_new_with_buttons(title, parent, GTK_DIALOG_MODAL,
        "_Cancel", GTK_RESPONSE_CANCEL, accept, GTK_RESPONSE_ACCEPT, nullptr);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 560, 420);
    auto* box = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    auto* query = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(query), prompt);
    gtk_container_add(GTK_CONTAINER(box), query);
    auto* list = gtk_list_box_new();
    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), list);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
    for (const auto& choice : rows)
    {
        auto* row = gtk_list_box_row_new();
        auto* text = g_strdup((choice.title + " " + choice.detail).c_str());
        g_object_set_data_full(G_OBJECT(row), "search-text", text, g_free);
        auto* items = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_container_set_border_width(GTK_CONTAINER(items), 4);
        gtk_container_add(GTK_CONTAINER(items), gtk_label_new(choice.title.c_str()));
        auto* detail = gtk_label_new(choice.detail.c_str());
        gtk_label_set_ellipsize(GTK_LABEL(detail), PANGO_ELLIPSIZE_MIDDLE);
        gtk_label_set_xalign(GTK_LABEL(detail), 1);
        gtk_widget_set_tooltip_text(row, choice.detail.c_str());
        gtk_box_pack_end(GTK_BOX(items), detail, TRUE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(row), items);
        gtk_container_add(GTK_CONTAINER(list), row);
    }
    gtk_list_box_set_filter_func(GTK_LIST_BOX(list), +[](GtkListBoxRow* row, gpointer data) -> gboolean {
        auto* text = static_cast<const char*>(g_object_get_data(G_OBJECT(row), "search-text"));
        return g_str_match_string(gtk_entry_get_text(GTK_ENTRY(data)), text, TRUE);
    }, query, nullptr);
    g_signal_connect(query, "changed", G_CALLBACK(+[](GtkEntry*, gpointer data) {
        auto* list = GTK_LIST_BOX(data);
        gtk_list_box_invalidate_filter(list);
        for (int i = 0; auto* row = gtk_list_box_get_row_at_index(list, i); ++i)
            if (gtk_widget_get_child_visible(GTK_WIDGET(row)))
            {
                gtk_list_box_select_row(list, row);
                break;
            }
    }), list);
    g_signal_connect(query, "activate", G_CALLBACK(+[](GtkEntry*, gpointer d) {
        gtk_dialog_response(GTK_DIALOG(d), GTK_RESPONSE_ACCEPT);
    }), dialog);
    g_signal_connect(list, "row-activated", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow*, gpointer d) {
        gtk_dialog_response(GTK_DIALOG(d), GTK_RESPONSE_ACCEPT);
    }), dialog);
    gtk_widget_show_all(dialog);
    gtk_list_box_select_row(GTK_LIST_BOX(list), gtk_list_box_get_row_at_index(GTK_LIST_BOX(list), initial));
    gtk_widget_grab_focus(query);
    int selected = -1;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
        if (auto* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(list)); row && gtk_widget_get_child_visible(GTK_WIDGET(row)))
            selected = gtk_list_box_row_get_index(row);
    gtk_widget_destroy(dialog);
    return selected;
}
