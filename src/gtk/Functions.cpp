#include "Functions.h"
#include "RevealPosition.h"
#include "../EditorHistory.h"

namespace
{
void populate(GtkListStore* store, Scintilla::ScintillaCall& editor, GRegex* regex, GError** error)
{
    std::string source(static_cast<const char*>(editor.CharacterPointer()), editor.Length());
    if (!g_utf8_validate(source.data(), source.size(), nullptr))
    {
        g_set_error_literal(error, G_CONVERT_ERROR, G_CONVERT_ERROR_ILLEGAL_SEQUENCE,
            "The function list requires a document containing valid UTF-8 text.");
        return;
    }
    GMatchInfo* match = nullptr;
    g_regex_match_full(regex, source.data(), source.size(), 0, G_REGEX_MATCH_DEFAULT, &match, error);
    while (match && g_match_info_matches(match))
    {
        int start, end;
        g_match_info_fetch_pos(match, 0, &start, &end);
        while (start < end && g_ascii_isspace(source[start]))
            ++start;
        std::string signature;
        for (auto i = start; i < end; ++i)
        {
            if (g_ascii_isspace(source[i]))
            {
                if (!signature.empty() && signature.back() != ' ')
                    signature += ' ';
            }
            else
                signature += source[i];
        }
        while (!signature.empty() && (signature.back() == ' ' || signature.back() == '{'))
            signature.pop_back();
        if (!signature.empty())
            gtk_list_store_insert_with_values(store, nullptr, -1, 0, signature.c_str(),
                1, static_cast<int>(editor.LineFromPosition(start) + 1), 2, start, -1);
        if (!g_match_info_next(match, error))
            break;
    }
    g_match_info_free(match);
}
}

void showFunctions(GtkWindow* parent, Scintilla::ScintillaCall& editor, const char* pattern)
{
    auto* store = gtk_list_store_new(3, G_TYPE_STRING, G_TYPE_INT, G_TYPE_INT);
    GError* error = nullptr;
    if (*pattern)
    {
        auto flags = static_cast<GRegexCompileFlags>(G_REGEX_CASELESS | G_REGEX_MULTILINE | G_REGEX_NEWLINE_ANYCRLF);
        auto* regex = g_regex_new(pattern, flags, G_REGEX_MATCH_DEFAULT, &error);
        if (regex)
        {
            populate(store, editor, regex, &error);
            g_regex_unref(regex);
        }
    }
    GtkTreeIter first;
    if (!gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &first))
    {
        auto* dialog = gtk_message_dialog_new(parent, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_CLOSE,
            "%s", error ? error->message : *pattern ? "No functions found in this document." :
            "This language has no function list definition.");
        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
    }
    else
    {
        auto* dialog = gtk_dialog_new_with_buttons("Functions", parent, GTK_DIALOG_MODAL,
            "_Cancel", GTK_RESPONSE_CANCEL, "_Go to Function", GTK_RESPONSE_ACCEPT, nullptr);
        auto* tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
        gtk_tree_view_set_search_column(GTK_TREE_VIEW(tree), 0);
        const char* titles[] = {"Function", "Line"};
        for (int i = 0; i < 2; ++i)
        {
            auto* renderer = gtk_cell_renderer_text_new();
            gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(tree), i, titles[i], renderer, "text", i, nullptr);
            gtk_tree_view_column_set_sort_column_id(gtk_tree_view_get_column(GTK_TREE_VIEW(tree), i), i);
        }
        auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
        gtk_container_add(GTK_CONTAINER(scroll), tree);
        gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), scroll, TRUE, TRUE, 0);
        gtk_window_set_default_size(GTK_WINDOW(dialog), 620, 360);
        g_signal_connect_swapped(tree, "row-activated", G_CALLBACK(+[](GtkDialog* dialog) {
            gtk_dialog_response(dialog, GTK_RESPONSE_ACCEPT);
        }), dialog);
        gtk_widget_show_all(dialog);
        auto* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
        gtk_tree_selection_select_iter(selection, &first);
        GtkTreeIter selected;
        if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT &&
            gtk_tree_selection_get_selected(selection, nullptr, &selected))
        {
            int position;
            gtk_tree_model_get(GTK_TREE_MODEL(store), &selected, 2, &position, -1);
            revealPosition(editor, position);
        }
        gtk_widget_destroy(dialog);
    }
    g_clear_error(&error);
    g_object_unref(store);
}
