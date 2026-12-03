#include "StyleConfig.h"
#include "Language.h"

#include <algorithm>
#include <cmath>

namespace
{
std::string hexColor(int color)
{
    char buffer[7];
    g_snprintf(buffer, sizeof(buffer), "%02X%02X%02X", color & 255, (color >> 8) & 255, (color >> 16) & 255);
    return buffer;
}

std::string updateSetting(const std::string& data, const std::string& header, const std::string& key, const std::string& value)
{
    auto section = header.substr(0, header.find('\n'));
    const char* newline = data.find("\r\n") == data.npos ? "\n" : "\r\n";
    std::string output;
    size_t pos = 0;
    if (data.starts_with("\xef\xbb\xbf")) { output = data.substr(0, 3); pos = 3; }
    bool active = false;
    size_t insertion = data.npos;
    while (pos < data.size())
    {
        auto end = data.find('\n', pos);
        end = end == data.npos ? data.size() : end + 1;
        auto raw = std::string_view(data).substr(pos, end - pos);
        auto row = raw.substr(0, raw.find_last_not_of("\r\n") + 1);
        if (row.starts_with('['))
            active = row.size() == section.size() && !g_ascii_strncasecmp(row.data(), section.c_str(), section.size());
        if (!active || row.size() < key.size() || g_ascii_strncasecmp(row.data(), key.c_str(), key.size()))
            output.append(raw);
        if (active) insertion = output.size();
        pos = end;
    }
    if (!value.empty())
    {
        std::string record;
        if (insertion == data.npos)
        {
            insertion = output.size();
            for (char c : header)
                if (c == '\n') record += newline; else record += c;
        }
        if (insertion && output[insertion - 1] != '\n') record.insert(0, newline);
        record += key + value;
        output.insert(insertion, record + newline);
    }
    return output;
}

bool storeStyle(const std::string& language, int index, const SyntaxStyle* style,
                const LanguageMenuSettings& original, const LanguageMenuSettings& edited, GError** error)
{
    const auto directory = std::string(g_get_user_config_dir()) + "/revpad";
    g_mkdir_with_parents(directory.c_str(), 0700);
    auto* file = g_file_new_for_path((directory + "/userconfig").c_str());
    char* bytes = nullptr;
    char* etag = nullptr;
    gsize length = 0;
    bool exists = g_file_load_contents(file, nullptr, &bytes, &length, &etag, error);
    if (!exists && !g_error_matches(*error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
    {
        g_object_unref(file);
        return false;
    }
    g_clear_error(error);
    std::string data(bytes ? bytes : "", length);
    g_free(bytes);
    std::string value;
    if (style)
    {
        value = style->name + ";" + hexColor(style->fore) + ";" + hexColor(style->back) + ";" + style->font +
                ";" + std::to_string(style->flags) + ";" + (style->size ? std::to_string(style->size) : "");
        if (style->filled) value += ";;1";
    }
    auto output = updateSetting(data, syntaxSectionHeader(language), "Style" + std::to_string(index) + "=", value);
    if (style && original.extensions != edited.extensions)
        output = updateSetting(output, "[language]\n", language + "=", edited.extensions);
    if (style && original.hidden != edited.hidden)
        output = updateSetting(output, "[hiddenLangs]\n", language + "=", edited.hidden ? "hidden" : "");
    bool ok = true;
    if (output != data && exists)
        ok = g_file_replace_contents(file, output.data(), output.size(), etag, FALSE, G_FILE_CREATE_PRIVATE, nullptr, nullptr, error);
    else if (output != data)
    {
        auto* stream = g_file_create(file, G_FILE_CREATE_PRIVATE, nullptr, error);
        ok = stream && g_output_stream_write_all(G_OUTPUT_STREAM(stream), output.data(), output.size(), nullptr, nullptr, error) &&
             g_output_stream_close(G_OUTPUT_STREAM(stream), nullptr, error);
        g_clear_object(&stream);
    }
    g_free(etag);
    g_object_unref(file);
    return ok;
}

struct Controls
{
    GtkComboBoxText *languages, *styles;
    GtkColorButton *fore, *back;
    GtkEntry* font;
    GtkSpinButton* size;
    GtkToggleButton *bold, *italic, *underline;
    GtkEntry* extensions;
    GtkToggleButton* hidden;
    LanguageMenuSettings original;
    std::map<int, SyntaxStyle> entries;

    std::string language() const
    {
        const auto* id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(languages));
        return id ? id : "";
    }

    int index() const
    {
        auto* id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(styles));
        return id ? std::atoi(id) : -1;
    }

    void select()
    {
        auto it = entries.find(index());
        if (it == entries.end()) return;
        const auto& style = it->second;
        auto set = [](GtkColorButton* button, int color) {
            GdkRGBA rgba{(color & 255) / 255., ((color >> 8) & 255) / 255., (color >> 16) / 255., 1};
            gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(button), &rgba);
        };
        set(fore, style.fore);
        set(back, style.back);
        gtk_entry_set_text(font, style.font.c_str());
        gtk_spin_button_set_value(size, style.size);
        gtk_toggle_button_set_active(bold, style.flags & 1);
        gtk_toggle_button_set_active(italic, (style.flags & 2) != 0);
        gtk_toggle_button_set_active(underline, (style.flags & 4) != 0);
    }

    void populate(int selected = -1)
    {
        gtk_combo_box_text_remove_all(styles);
        original = languageMenuSettings(language());
        gtk_entry_set_text(extensions, original.extensions.c_str());
        gtk_toggle_button_set_active(hidden, original.hidden);
        entries = defaultSyntaxStyles(language());
        for (auto& [id, style] : userSyntaxStyles(language())) entries[id] = std::move(style);
        for (const auto& [id, style] : entries)
            gtk_combo_box_text_append(styles, std::to_string(id).c_str(), style.name.c_str());
        if (!gtk_combo_box_set_active_id(GTK_COMBO_BOX(styles), std::to_string(selected).c_str()))
            gtk_combo_box_set_active(GTK_COMBO_BOX(styles), 0);
    }

    SyntaxStyle edited() const
    {
        auto color = [](GtkColorButton* button) {
            GdkRGBA rgba;
            gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(button), &rgba);
            return int(std::lround(255 * rgba.red)) | (int(std::lround(255 * rgba.green)) << 8) |
                   (int(std::lround(255 * rgba.blue)) << 16);
        };
        auto style = entries.at(index());
        style.fore = color(fore);
        style.back = color(back);
        style.font = gtk_entry_get_text(font);
        gtk_spin_button_update(size);
        style.size = gtk_spin_button_get_value_as_int(size);
        style.flags = gtk_toggle_button_get_active(bold) | (gtk_toggle_button_get_active(italic) << 1) |
                      (gtk_toggle_button_get_active(underline) << 2);
        return style;
    }
};
}

bool configureSyntaxStyles(GtkWindow* parent, std::string_view currentLanguage)
{
    auto* dialog = gtk_dialog_new_with_buttons("Configure Styles", parent, GTK_DIALOG_MODAL, "_Reset Style", 1, "_Save Changes", 2, "_Close", GTK_RESPONSE_CLOSE, nullptr);
    auto* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), grid);
    int row = 0;
    auto field = [&](const char* title, GtkWidget* widget) {
        auto* label = gtk_label_new_with_mnemonic(title);
        gtk_label_set_mnemonic_widget(GTK_LABEL(label), widget);
        gtk_widget_set_halign(label, GTK_ALIGN_START);
        gtk_grid_attach(GTK_GRID(grid), label, 0, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), widget, 1, row++, 1, 1);
        return widget;
    };
    Controls form{GTK_COMBO_BOX_TEXT(field("_Language", gtk_combo_box_text_new())), GTK_COMBO_BOX_TEXT(field("_Style", gtk_combo_box_text_new())),
                  GTK_COLOR_BUTTON(field("_Foreground", gtk_color_button_new())), GTK_COLOR_BUTTON(field("_Background", gtk_color_button_new())),
                  GTK_ENTRY(field("Font famil_y", gtk_entry_new())), GTK_SPIN_BUTTON(field("Si_ze (0 inherits)", gtk_spin_button_new_with_range(0, 200, 1))),
                  GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Bold")), GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Italic")),
                  GTK_TOGGLE_BUTTON(gtk_check_button_new_with_label("Underline")),
                  GTK_ENTRY(field("Additional _extensions", gtk_entry_new())),
                  GTK_TOGGLE_BUTTON(field("Hide in syntax _menu", gtk_check_button_new())), {}, {}};
    gtk_widget_set_name(GTK_WIDGET(form.extensions), "style-extensions");
    gtk_widget_set_name(GTK_WIDGET(form.hidden), "style-hidden");
    gtk_entry_set_placeholder_text(form.extensions, "Separate extensions with semicolons");
    gtk_widget_set_name(GTK_WIDGET(form.styles), "syntax-style");
    gtk_widget_set_name(GTK_WIDGET(form.font), "style-font");
    gtk_entry_set_placeholder_text(form.font, "Inherit editor font");
    auto* flags = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    for (auto* toggle : {form.bold, form.italic, form.underline}) gtk_container_add(GTK_CONTAINER(flags), GTK_WIDGET(toggle));
    gtk_grid_attach(GTK_GRID(grid), flags, 0, row, 2, 1);
    for (auto language : availableLanguages())
        if (!defaultSyntaxStyles(language).empty() || !userSyntaxStyles(language).empty())
            gtk_combo_box_text_append(form.languages, std::string(language).c_str(), std::string(language).c_str());
    g_signal_connect(form.languages, "changed", G_CALLBACK(+[](GtkComboBox*, gpointer data) { static_cast<Controls*>(data)->populate(); }), &form);
    g_signal_connect(form.styles, "changed", G_CALLBACK(+[](GtkComboBox*, gpointer data) { static_cast<Controls*>(data)->select(); }), &form);
    if (!gtk_combo_box_set_active_id(GTK_COMBO_BOX(form.languages), std::string(currentLanguage).c_str()))
        gtk_combo_box_set_active(GTK_COMBO_BOX(form.languages), 0);
    gtk_widget_show_all(dialog);
    bool changed = false;
    for (;;)
    {
        int response = gtk_dialog_run(GTK_DIALOG(dialog));
        if (response != 1 && response != 2) break;
        int index = form.index();
        if (index < 0) continue;
        auto style = form.edited();
        LanguageMenuSettings edited{gtk_entry_get_text(form.extensions), gtk_toggle_button_get_active(form.hidden) != FALSE};
        if (edited.extensions != form.original.extensions)
        {
            auto** parts = g_strsplit_set(edited.extensions.c_str(), ";, ", -1);
            edited.extensions.clear();
            for (auto** part = parts; *part; ++part)
            {
                if (!**part) continue;
                if (!edited.extensions.empty()) edited.extensions += ';';
                edited.extensions += *part;
            }
            g_strfreev(parts);
        }
        GError* error = nullptr;
        if (response == 2 && style.font.find_first_of(";\r\n") != style.font.npos)
            g_set_error_literal(&error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, "Font names cannot contain semicolons or line breaks.");
        else if (storeStyle(form.language(), index, response == 1 ? nullptr : &style, form.original, edited, &error))
        {
            changed = true;
            form.populate(index);
        }
        if (error)
        {
            auto* message = gtk_message_dialog_new(GTK_WINDOW(dialog), GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", error->message);
            gtk_dialog_run(GTK_DIALOG(message));
            gtk_widget_destroy(message);
            g_error_free(error);
        }
    }
    gtk_widget_destroy(dialog);
    return changed;
}
