#include "Peek.h"
#include <string>

bool peekDefinition(GtkWindow* parent, const char* title, std::string_view text, int line)
{
    const int first = std::max(0, line - 4), last = line + 8;
    std::string excerpt;
    auto* dialog = gtk_dialog_new_with_buttons("Peek Definition", parent, GTK_DIALOG_MODAL,
        "_Close", GTK_RESPONSE_CLOSE, "_Open Definition", GTK_RESPONSE_ACCEPT, nullptr);
    auto* content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    auto* label = gtk_label_new(title);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_MIDDLE);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_container_add(GTK_CONTAINER(content), label);
    auto* view = gtk_text_view_new();
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), TRUE);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 8);
    auto* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(buffer, &end);
    auto* strong = gtk_text_buffer_create_tag(buffer, "definition", "weight", PANGO_WEIGHT_BOLD, nullptr);
    for (int row = 0; row <= last && !text.empty(); ++row)
    {
        auto split = text.find_first_of("\r\n");
        auto fragment = text.substr(0, split);
        if (row >= first)
        {
            auto* valid = g_utf8_make_valid(fragment.data(), fragment.size());
            excerpt = std::to_string(row + 1) + "   " + valid + "\n";
            g_free(valid);
            if (row == line)
                gtk_text_buffer_insert_with_tags(buffer, &end, excerpt.c_str(), -1, strong, nullptr);
            else
                gtk_text_buffer_insert(buffer, &end, excerpt.c_str(), -1);
        }
        if (split == text.npos)
            break;
        text.remove_prefix(split + (text.substr(split).starts_with("\r\n") ? 2 : 1));
    }
    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), view);
    gtk_box_pack_start(GTK_BOX(content), scroll, TRUE, TRUE, 0);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 740, 330);
    gtk_widget_show_all(dialog);
    bool open = gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT;
    gtk_widget_destroy(dialog);
    return open;
}
