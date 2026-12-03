#include "RegexCapture.h"
#include "../EditorHistory.h"
#include "Preferences.h"
#include "Appearance.h"
#include "Scintilla.h"
#include "ScintillaWidget.h"
#include <charconv>
#include <algorithm>
#include <string>

namespace
{
constexpr int firstIndicator = 18;
constexpr int colors[] = {0xd39872, 0x79b9db, 0x9ac885, 0xc499d9, 0x79d4cc,
                          0xa2a2eb, 0xd9bf78, 0xb6b6b6, 0xabc8e8, 0xc5c188};

std::string unescape(std::string_view value)
{
    std::string result;
    for (size_t i = 0; i < value.size(); ++i)
    {
        if (value[i] != '\\' || i + 1 == value.size())
        {
            result += value[i];
            continue;
        }
        char code = value[++i];
        switch (code)
        {
        case 'n': result += '\n'; break;
        case 'r': result += '\r'; break;
        case 't': result += '\t'; break;
        case '0': result += '\0'; break;
        case '\\': result += '\\'; break;
        default:
            int base = code == 'b' ? 2 : code == 'o' ? 8 : code == 'd' ? 10 : 16;
            size_t digits = code == 'b' ? 8 : code == 'o' || code == 'd' ? 3 : code == 'x' ? 2 : code == 'u' ? 4 : 0;
            if (digits && value.size() - i - 1 >= digits)
            {
                auto* first = value.data() + i + 1;
                unsigned byte = 0;
                auto parsed = std::from_chars(first, first + digits, byte, base);
                if (parsed.ec == std::errc{} && parsed.ptr == first + digits)
                {
                    result += static_cast<char>(byte);
                    i += digits;
                    break;
                }
            }
            result += '\\';
            result += code;
        }
    }
    return result;
}

struct Capture
{
    Scintilla::ScintillaCall& editor;
    GtkWidget *query, *format, *ignoreCase, *dotAll, *addLine, *status;
    Scintilla::ScintillaCall output;

    void clear()
    {
        auto previous = editor.IndicatorCurrent();
        for (size_t i = 0; i < std::size(colors); ++i)
        {
            editor.SetIndicatorCurrent(firstIndicator + i);
            editor.IndicatorClearRange(0, editor.Length());
        }
        editor.SetIndicatorCurrent(previous);
    }

    void run()
    {
        auto entry = [](GtkWidget* combo) { return gtk_entry_get_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(combo)))); };
        std::string pattern = entry(query), replacement = entry(format);
        output.SetReadOnly(false);
        output.ClearAll();
        output.SetReadOnly(true);
        clear();
        gtk_label_set_text(GTK_LABEL(status), "");
        if (pattern.empty()) return;
        if (editor.Length() > G_MAXINT)
        {
            gtk_label_set_text(GTK_LABEL(status), "The document is too large for GTK regular expression matching.");
            return;
        }
        auto& prefs = Preferences::get();
        prefs.rememberHistory("regex-capture", "patterns", pattern);
        if (!replacement.empty()) prefs.rememberHistory("regex-capture", "formats", replacement);
        else replacement = "$&";
        for (auto [combo, key] : {std::pair{query, "patterns"}, std::pair{format, "formats"}})
        {
            std::string value = entry(combo);
            gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combo));
            for (const auto& item : prefs.history("regex-capture", key))
                gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), item.c_str());
            gtk_entry_set_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(combo))), value.c_str());
        }
        replacement = unescape(replacement);
        auto checked = [](GtkWidget* button) { return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(button)); };
        auto flags = static_cast<GRegexCompileFlags>((checked(ignoreCase) ? G_REGEX_CASELESS : 0) |
                                                     (checked(dotAll) ? G_REGEX_DOTALL : 0));
        GError* error = nullptr;
        auto* regex = g_regex_new(pattern.c_str(), flags, G_REGEX_MATCH_NOTEMPTY, &error);
        std::string document = editor.StringOfRange({0, editor.Length()}), result;
        GMatchInfo* match = nullptr;
        if (regex) g_regex_match_full(regex, document.data(), document.size(), 0, G_REGEX_MATCH_NOTEMPTY, &match, &error);
        output.SetReadOnly(false);
        int count = 0, previousEnd = 0;
        auto previous = editor.IndicatorCurrent();
        while (match && !error && g_match_info_matches(match))
        {
            int begin, end;
            g_match_info_fetch_pos(match, 0, &begin, &end);
            for (size_t pos = 0; pos < replacement.size(); ++pos)
            {
                char c = replacement[pos];
                char next = pos + 1 < replacement.size() ? replacement[pos + 1] : 0;
                if (c == '$' && (next == '&' || g_ascii_isdigit(next)))
                {
                    ++pos;
                    int group = next == '&' ? 0 : next - '0';
                    if (next != '&' && pos + 1 < replacement.size() && g_ascii_isdigit(replacement[pos + 1]))
                        group = group * 10 + replacement[++pos] - '0';
                    int start, stop;
                    if (g_match_info_fetch_pos(match, group, &start, &stop) && start >= 0)
                        result.append(document, start, stop - start);
                }
                else if (c == '$' && (next == '$' || next == 0x60 || next == '\''))
                {
                    if (next == '$') result += '$';
                    else if (next == 0x60) result.append(document, previousEnd, begin - previousEnd);
                    else result.append(document, end);
                    ++pos;
                }
                else result += c;
            }
            if (checked(addLine))
                result += editor.EOLMode() == Scintilla::EndOfLine::CrLf ? "\r\n" :
                          editor.EOLMode() == Scintilla::EndOfLine::Cr ? "\r" : "\n";
            for (int i = 0; i < std::min<int>(std::size(colors), g_match_info_get_match_count(match)); ++i)
            {
                int start, stop;
                if (!g_match_info_fetch_pos(match, i, &start, &stop) || start < 0 || start == stop) continue;
                editor.SetIndicatorCurrent(firstIndicator + i);
                editor.IndicSetStyle(firstIndicator + i, Scintilla::IndicatorStyle::Box);
                editor.IndicSetFore(firstIndicator + i, colors[i]);
                editor.IndicatorFillRange(start, stop - start);
            }
            if (result.size() >= 5 * 1024 * 1024)
            {
                output.AppendText(result.size(), result.data());
                result.clear();
            }
            previousEnd = end;
            ++count;
            g_match_info_next(match, &error);
        }
        editor.SetIndicatorCurrent(previous);
        output.AppendText(result.size(), result.data());
        output.SetReadOnly(true);
        output.GotoPos(0);
        auto message = std::to_string(count) + (count == 1 ? " match" : " matches");
        gtk_label_set_text(GTK_LABEL(status), error ? error->message : message.c_str());
        g_clear_error(&error);
        if (match) g_match_info_free(match);
        if (regex) g_regex_unref(regex);
    }
};
}

void showRegexCapture(GtkWidget* widget, Scintilla::ScintillaCall& editor)
{
    auto* existing = static_cast<GtkWidget*>(g_object_get_data(G_OBJECT(widget), "regex-capture"));
    if (existing)
    {
        gtk_window_present(GTK_WINDOW(existing));
        return;
    }
    auto* dialog = gtk_dialog_new_with_buttons("Capture Regex", GTK_WINDOW(gtk_widget_get_toplevel(widget)),
        GTK_DIALOG_DESTROY_WITH_PARENT, "_Close", GTK_RESPONSE_CLOSE, "_Capture", GTK_RESPONSE_APPLY, nullptr);
    auto* state = new Capture{editor};
    g_object_set_data_full(G_OBJECT(dialog), "capture", state, +[](gpointer data) { delete static_cast<Capture*>(data); });
    g_object_set_data(G_OBJECT(widget), "regex-capture", dialog);
    g_signal_connect_object(widget, "destroy", G_CALLBACK(gtk_widget_destroy), dialog, G_CONNECT_SWAPPED);
    g_signal_connect_object(dialog, "destroy", G_CALLBACK(+[](GtkWidget*, GtkWidget* widget) {
        g_object_set_data(G_OBJECT(widget), "regex-capture", nullptr);
    }), widget, GConnectFlags(0));
    auto* box = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    gtk_box_set_spacing(GTK_BOX(box), 5);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    auto input = [&](const char* title, const char* key) {
        auto* row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_container_add(GTK_CONTAINER(row), gtk_label_new(title));
        auto* combo = gtk_combo_box_text_new_with_entry();
        for (const auto& item : Preferences::get().history("regex-capture", key))
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), item.c_str());
        gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 0);
        gtk_widget_set_name(gtk_bin_get_child(GTK_BIN(combo)), key);
        atk_object_set_name(gtk_widget_get_accessible(gtk_bin_get_child(GTK_BIN(combo))), title);
        gtk_entry_set_activates_default(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(combo))), TRUE);
        gtk_box_pack_start(GTK_BOX(row), combo, TRUE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(box), row);
        return combo;
    };
    state->query = input("Regular expression", "patterns");
    state->format = input("Capture format", "formats");
    auto* options = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    auto option = [&](const char* title) {
        auto* check = gtk_check_button_new_with_label(title);
        gtk_container_add(GTK_CONTAINER(options), check);
        return check;
    };
    state->ignoreCase = option("Ignore case");
    state->dotAll = option("Dot matches newline");
    state->addLine = option("Add newline");
    gtk_container_add(GTK_CONTAINER(box), options);
    auto* output = scintilla_object_new();
    auto* sci = SCINTILLA_OBJECT(output);
    state->output.SetFnPtr(reinterpret_cast<Scintilla::FunctionDirect>(
        scintilla_object_send_message(sci, SCI_GETDIRECTSTATUSFUNCTION, 0, 0)),
        scintilla_object_send_message(sci, SCI_GETDIRECTPOINTER, 0, 0));
    state->output.SetCodePage(SC_CP_UTF8);
    applyEditorTheme(output, state->output);
    state->output.SetMarginTypeN(0, Scintilla::MarginType::Number);
    state->output.SetMarginWidthN(0, state->output.TextWidth(33, "99999 "));
    state->output.SetUndoCollection(false);
    state->output.SetReadOnly(true);
    gtk_box_pack_start(GTK_BOX(box), output, TRUE, TRUE, 0);
    state->status = gtk_label_new("");
    gtk_container_add(GTK_CONTAINER(box), state->status);
    g_signal_connect(dialog, "response", G_CALLBACK(+[](GtkDialog* dialog, gint response, gpointer data) {
        auto& state = *static_cast<Capture*>(data);
        if (response == GTK_RESPONSE_APPLY) state.run();
        else { state.clear(); gtk_widget_destroy(GTK_WIDGET(dialog)); }
    }), state);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_APPLY);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 560, 360);
    gtk_widget_show_all(dialog);
    gtk_widget_grab_focus(gtk_bin_get_child(GTK_BIN(state->query)));
}
