#include "SnippetConfig.h"
#include "Language.h"

#include <algorithm>
#include <string>

namespace
{
std::string convertBody(std::string_view text, bool encode)
{
    std::string result;
    for (size_t i = 0; i < text.size(); ++i)
    {
        if (encode && text[i] == '\n') result += "\\n";
        else if (encode && text[i] == '\t') result += "\\t";
        else if (!encode && (text.substr(i).starts_with("\\n") || text.substr(i).starts_with("\\t")))
            result += text[++i] == 'n' ? '\n' : '\t';
        else result += text[i];
    }
    return result;
}

bool updateSnippet(const std::string& language, const std::string& name, const std::string& value, bool remove, GError** error)
{
    const auto directory = std::string(g_get_user_config_dir()) + "/revpad";
    g_mkdir_with_parents(directory.c_str(), 0700);
    auto* file = g_file_new_for_path((directory + "/autocomplete.ini").c_str());
    char* contents = nullptr;
    char* etag = nullptr;
    gsize length = 0;
    bool exists = g_file_load_contents(file, nullptr, &contents, &length, &etag, error);
    if (!exists && !g_error_matches(*error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
    {
        g_object_unref(file);
        return false;
    }
    g_clear_error(error);
    std::string data(contents ? contents : "", length);
    g_free(contents);
    auto newline = data.find("\r\n") == data.npos ? "\n" : "\r\n";
    std::string_view bytes(data);
    bool active = false;
    std::string key = "snippet_" + name;
    size_t insert = data.npos, replace = data.npos, replaceEnd = 0;
    for (size_t pos = bytes.starts_with("\xef\xbb\xbf") ? 3 : 0; pos < data.size();)
    {
        auto end = bytes.find('\n', pos);
        size_t next = end == bytes.npos ? data.size() : end + 1;
        auto row = bytes.substr(pos, next - pos);
        row = row.substr(0, row.find_last_not_of("\r\n \t") + 1);
        auto first = row.find_first_not_of(" \t");
        if (first != row.npos) row.remove_prefix(first);
        if (row.starts_with('['))
        {
            auto endBracket = row.find(']');
            active = endBracket != row.npos && endBracket - 1 == language.size() &&
                     !g_ascii_strncasecmp(row.data() + 1, language.data(), language.size());
        }
        else if (active)
        {
            auto equals = row.find('=');
            auto label = row.substr(0, equals);
            label = label.substr(0, label.find_last_not_of(" \t") + 1);
            if (equals != row.npos && label.size() == key.size() &&
                !g_ascii_strncasecmp(label.data(), "snippet_", 8) && label.substr(8) == name)
            {
                replace = pos;
                replaceEnd = next;
            }
        }
        if (active) insert = next;
        pos = next;
    }
    std::string setting = key + "=" + value + newline;
    if (replace != data.npos)
        data.replace(replace, replaceEnd - replace, remove ? "" : setting);
    else
    {
        std::string addition;
        if (insert == data.npos)
        {
            insert = data.size();
            addition = "[" + language + "]" + newline;
        }
        if (insert && data[insert - 1] != '\n') addition.insert(0, newline);
        data.insert(insert, addition + setting);
    }
    bool ok;
    if (exists)
        ok = g_file_replace_contents(file, data.data(), data.size(), etag, FALSE, G_FILE_CREATE_PRIVATE, nullptr, nullptr, error);
    else
    {
        auto* stream = g_file_create(file, G_FILE_CREATE_PRIVATE, nullptr, error);
        ok = stream && g_output_stream_write_all(G_OUTPUT_STREAM(stream), data.data(), data.size(), nullptr, nullptr, error)
                    && g_output_stream_close(G_OUTPUT_STREAM(stream), nullptr, error);
        g_clear_object(&stream);
    }
    g_free(etag);
    g_object_unref(file);
    return ok;
}

struct Controls
{
    GtkComboBoxText* languages;
    GtkComboBoxText* names;
    GtkEntry* name;
    GtkTextBuffer* body;
    std::vector<Snippet> snippets;

    std::string language() const
    {
        auto* value = gtk_combo_box_text_get_active_text(languages);
        std::string result = value ? value : "";
        g_free(value);
        return result;
    }

    void select()
    {
        int index = gtk_combo_box_get_active(GTK_COMBO_BOX(names));
        bool valid = index >= 0 && static_cast<size_t>(index) < snippets.size();
        gtk_entry_set_text(name, valid ? snippets[index].name.c_str() : "");
        auto text = valid ? convertBody(snippets[index].text, false) : "";
        gtk_text_buffer_set_text(body, text.c_str(), text.size());
    }

    void refresh(std::string_view selected = {})
    {
        gtk_combo_box_text_remove_all(names);
        snippets = languageSnippets(language());
        int index = -1;
        for (size_t i = 0; i < snippets.size(); ++i)
        {
            gtk_combo_box_text_append_text(names, snippets[i].name.c_str());
            if (snippets[i].name == selected) index = i;
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(names), index);
        select();
    }
};
}

bool configureSnippets(GtkWindow* parent, std::string_view currentLanguage)
{
    auto* dialog = gtk_dialog_new_with_buttons("Code Snippets", parent, GTK_DIALOG_MODAL, "_Delete", 1, "_Save", 2, "_Close", GTK_RESPONSE_CLOSE, nullptr);
    auto* box = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    gtk_box_set_spacing(GTK_BOX(box), 6);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    auto* text = gtk_text_view_new();
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(text), TRUE);
    Controls form{GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new()), GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new()),
                  GTK_ENTRY(gtk_entry_new()), gtk_text_view_get_buffer(GTK_TEXT_VIEW(text)), {}};
    auto field = [&](const char* title, GtkWidget* widget) {
        auto* label = gtk_label_new_with_mnemonic(title);
        gtk_widget_set_halign(label, GTK_ALIGN_START);
        gtk_label_set_mnemonic_widget(GTK_LABEL(label), widget);
        gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), widget, FALSE, FALSE, 0);
    };
    field("_Language", GTK_WIDGET(form.languages));
    field("Existing _snippet", GTK_WIDGET(form.names));
    field("_Name", GTK_WIDGET(form.name));
    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), text);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 560, 420);
    auto languages = availableLanguages();
    for (auto item : languages) gtk_combo_box_text_append_text(form.languages, std::string(item).c_str());
    auto found = std::find(languages.begin(), languages.end(), currentLanguage);
    gtk_combo_box_set_active(GTK_COMBO_BOX(form.languages), found == languages.end() ? 0 : found - languages.begin());
    g_signal_connect(form.languages, "changed", G_CALLBACK(+[](GtkComboBox*, gpointer data) { static_cast<Controls*>(data)->refresh(); }), &form);
    g_signal_connect(form.names, "changed", G_CALLBACK(+[](GtkComboBox*, gpointer data) { static_cast<Controls*>(data)->select(); }), &form);
    form.refresh();
    gtk_widget_show_all(dialog);
    bool changed = false;
    for (;;)
    {
        int response = gtk_dialog_run(GTK_DIALOG(dialog));
        if (response != 1 && response != 2) break;
        std::string name = gtk_entry_get_text(form.name);
        int selected = gtk_combo_box_get_active(GTK_COMBO_BOX(form.names));
        bool remove = response == 1;
        GError* error = nullptr;
        if (remove && selected >= 0) name = form.snippets[selected].name;
        if (name.empty() || name.find_first_of("=\r\n") != name.npos || name.back() == ' ' || name.back() == '\t' || (remove && selected < 0))
            g_set_error_literal(&error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT, remove ? "Select a snippet to delete." : "Enter a snippet name without an equals sign or trailing whitespace.");
        else
        {
            GtkTextIter start, end;
            gtk_text_buffer_get_bounds(form.body, &start, &end);
            auto* contents = gtk_text_buffer_get_text(form.body, &start, &end, FALSE);
            if (updateSnippet(form.language(), name, remove ? "" : convertBody(contents, true), remove, &error))
            {
                changed = true;
                form.refresh(remove ? "" : name);
            }
            g_free(contents);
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
