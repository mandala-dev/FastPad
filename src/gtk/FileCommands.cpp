#include "FileCommands.h"

namespace
{
gchar* pathText(GFile* file)
{
    auto* path = g_file_get_path(file);
    auto* text = path ? g_filename_to_utf8(path, -1, nullptr, nullptr, nullptr) : nullptr;
    g_free(path);
    return text ? text : g_file_get_parse_name(file);
}

void properties(GtkWindow* parent, GFile* file)
{
    GError* error = nullptr;
    auto* info = g_file_query_info(file, "standard::display-name,standard::size,standard::content-type,time::modified",
                                   G_FILE_QUERY_INFO_NONE, nullptr, &error);
    if (!info)
    {
        auto* dialog = gtk_message_dialog_new(parent, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
                                              GTK_BUTTONS_CLOSE, "%s", error->message);
        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
        g_error_free(error);
        return;
    }
    auto* dialog = gtk_dialog_new_with_buttons("File Properties", parent, GTK_DIALOG_MODAL,
                                                "_Close", GTK_RESPONSE_CLOSE, nullptr);
    auto* grid = gtk_grid_new();
    gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid);
    int row = 0;
    auto add = [&](const char* title, const char* text) {
        if (!text)
            return;
        auto* label = gtk_label_new(title);
        auto* value = gtk_label_new(text);
        gtk_label_set_selectable(GTK_LABEL(value), TRUE);
        gtk_label_set_line_wrap(GTK_LABEL(value), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(value), 72);
        gtk_label_set_xalign(GTK_LABEL(value), 0);
        gtk_widget_set_halign(label, GTK_ALIGN_START);
        gtk_grid_attach(GTK_GRID(grid), label, 0, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), value, 1, row++, 1, 1);
    };
    add("Name", g_file_info_get_display_name(info));
    auto* path = pathText(file);
    add("Location", path);
    g_free(path);
    auto* type = g_file_info_get_content_type(info);
    auto* description = type ? g_content_type_get_description(type) : nullptr;
    add("Type", description);
    g_free(description);
    auto* size = g_format_size_full(g_file_info_get_size(info), G_FORMAT_SIZE_LONG_FORMAT);
    add("Size", size);
    g_free(size);
    if (g_file_info_has_attribute(info, G_FILE_ATTRIBUTE_TIME_MODIFIED))
    {
        auto* time = g_date_time_new_from_unix_local(g_file_info_get_attribute_uint64(info, G_FILE_ATTRIBUTE_TIME_MODIFIED));
        if (time)
        {
            auto* formatted = g_date_time_format(time, "%c");
            add("Modified", formatted);
            g_free(formatted);
            g_date_time_unref(time);
        }
    }
    gtk_widget_show_all(dialog);
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    g_object_unref(info);
}
}

void fileCommand(GtkWindow* parent, GFile* file, std::string_view command)
{
    if (!file)
        return;
    if (command == "file-properties")
    {
        properties(parent, file);
        return;
    }
    gchar* text = nullptr;
    if (command == "copy-name")
    {
        auto* name = g_file_get_basename(file);
        if (name)
            text = g_filename_display_name(name);
        g_free(name);
    }
    else if (command == "copy-dir")
    {
        auto* directory = g_file_get_parent(file);
        if (directory)
        {
            text = pathText(directory);
            g_object_unref(directory);
        }
    }
    else if (command == "copy-path")
        text = pathText(file);
    if (text)
    {
        auto* clipboard = gtk_widget_get_clipboard(GTK_WIDGET(parent), GDK_SELECTION_CLIPBOARD);
        gtk_clipboard_set_text(clipboard, text, -1);
        g_free(text);
    }
}
