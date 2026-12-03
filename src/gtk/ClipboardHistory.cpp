#include "ClipboardHistory.h"
#include "../EditorHistory.h"
#include <algorithm>
#include <vector>

#ifdef __APPLE__
long macClipboardChangeCount();
#endif

struct ClipboardHistory::Entries
{
    std::vector<std::string> values;
    unsigned long generation{};
};

ClipboardHistory::ClipboardHistory(GtkClipboard* clipboard)
    : entries(std::make_shared<Entries>()), clipboard(clipboard)
{
#ifdef __APPLE__
    changeCount = macClipboardChangeCount();
    listener = g_timeout_add(100, +[](gpointer data) -> gboolean {
        auto* self = static_cast<ClipboardHistory*>(data);
        auto count = macClipboardChangeCount();
        if (count != self->changeCount)
        {
            self->changeCount = count;
            self->read();
        }
        return G_SOURCE_CONTINUE;
    }, this);
#else
    listener = g_signal_connect_swapped(clipboard, "owner-change", G_CALLBACK(+[](ClipboardHistory* self) {
        self->read();
    }), this);
#endif
    read();
}

ClipboardHistory::~ClipboardHistory()
{
#ifdef __APPLE__
    g_source_remove(listener);
#else
    g_signal_handler_disconnect(clipboard, listener);
#endif
}

void ClipboardHistory::read()
{
    struct Pending { std::weak_ptr<Entries> entries; unsigned long generation; };
    auto* pending = new Pending{entries, ++entries->generation};
    gtk_clipboard_request_text(clipboard, +[](GtkClipboard*, const gchar* text, gpointer data) {
        std::unique_ptr<Pending> pending(static_cast<Pending*>(data));
        auto entries = pending->entries.lock();
        if (!entries || entries->generation != pending->generation || !text || !*text)
            return;
        std::string value(text);
        if (value.find_first_not_of(" \t\r\n") == value.npos)
            return;
        std::erase(entries->values, value);
        entries->values.insert(entries->values.begin(), std::move(value));
        if (entries->values.size() > 20)
            entries->values.pop_back();
    }, pending);
}

void ClipboardHistory::paste(GtkWindow* parent, Scintilla::ScintillaCall& editor)
{
    if (editor.ReadOnly())
        return;
    // Keep rows stable while GTK dispatches clipboard notifications in the dialog.
    const auto values = entries->values;
    auto* dialog = gtk_dialog_new_with_buttons("Clipboard History", parent, GTK_DIALOG_MODAL,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Paste", GTK_RESPONSE_ACCEPT, nullptr);
    auto* list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_SINGLE);
    for (const auto& value : values)
    {
        const auto* end = g_utf8_offset_to_pointer(value.c_str(), std::min<glong>(80, g_utf8_strlen(value.c_str(), -1)));
        std::string preview(value.data(), static_cast<size_t>(end - value.data()));
        for (auto& ch : preview)
            if (ch == '\r' || ch == '\n' || ch == '\t')
                ch = ' ';
        auto* label = gtk_label_new(preview.c_str());
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
        gtk_widget_set_margin_start(label, 6);
        gtk_container_add(GTK_CONTAINER(list), label);
    }
    auto* placeholder = gtk_label_new("No copied text yet.");
    gtk_widget_show(placeholder);
    gtk_list_box_set_placeholder(GTK_LIST_BOX(list), placeholder);
    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_container_add(GTK_CONTAINER(scroll), list);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), scroll, TRUE, TRUE, 0);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 440, 290);
    gtk_dialog_set_response_sensitive(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT, !values.empty());
    g_signal_connect(list, "row-activated", G_CALLBACK(+[](GtkListBox*, GtkListBoxRow*, gpointer dialog) {
        gtk_dialog_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
    }), dialog);
    gtk_widget_show_all(dialog);
    gtk_list_box_select_row(GTK_LIST_BOX(list), gtk_list_box_get_row_at_index(GTK_LIST_BOX(list), 0));
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT)
        if (auto* row = gtk_list_box_get_selected_row(GTK_LIST_BOX(list)))
        {
            const auto& text = values[gtk_list_box_row_get_index(row)];
            gtk_clipboard_set_text(clipboard, text.data(), text.size());
            editor.Paste();
        }
    gtk_widget_destroy(dialog);
}
