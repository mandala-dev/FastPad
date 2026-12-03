#include "TextFormat.h"
#include "../EditorHistory.h"
#include <editorconfig/editorconfig.h>
#include <charconv>

namespace
{
struct Format { Encoding encoding; std::string_view bom; const char* charset; };
// Test UTF-32 before UTF-16 because the LE signatures share a prefix.
constexpr Format formats[] = {
    {Encoding::Utf32LE, {"\xFF\xFE\0\0", 4}, "UTF-32LE"},
    {Encoding::Utf32BE, {"\0\0\xFE\xFF", 4}, "UTF-32BE"},
    {Encoding::Utf16LE, "\xFF\xFE", "UTF-16LE"},
    {Encoding::Utf16BE, "\xFE\xFF", "UTF-16BE"},
    {Encoding::Utf8Bom, "\xEF\xBB\xBF", "UTF-8"},
    {Encoding::Utf8, "", "UTF-8"},
    {Encoding::Windows1252, "", "WINDOWS-1252"},
    {Encoding::Latin1, "", "ISO-8859-1"},
    {Encoding::Utf16LEPlain, "", "UTF-16LE"},
    {Encoding::Utf16BEPlain, "", "UTF-16BE"},
};

bool convert(std::string& bytes, size_t skip, const char* from, const char* to, GError** error)
{
    gsize consumed = 0, written = 0;
    auto* converted = g_convert(bytes.data() + skip, bytes.size() - skip, to, from, &consumed, &written, error);
    if (!converted)
        return false;
    if (consumed != bytes.size() - skip)
    {
        g_free(converted);
        g_set_error_literal(error, G_CONVERT_ERROR, G_CONVERT_ERROR_PARTIAL_INPUT, "Incomplete character at end of file.");
        return false;
    }
    bytes.assign(converted, written);
    g_free(converted);
    return true;
}
}

const char* encodingName(Encoding encoding)
{
    if (encoding == Encoding::Utf16LEPlain) return "UTF-16LE (no BOM)";
    if (encoding == Encoding::Utf16BEPlain) return "UTF-16BE (no BOM)";
    if (encoding == Encoding::Utf8Bom)
        return "UTF-8 BOM";
    for (auto format : formats)
        if (encoding == format.encoding)
            return format.charset;
    return "UTF-8";
}

bool decodeFile(std::string& bytes, Encoding& encoding, GError** error, std::optional<Encoding> hint)
{
    for (auto format : formats)
    {
        if (format.bom.empty() || !bytes.starts_with(format.bom))
            continue;
        encoding = format.encoding;
        if (encoding == Encoding::Utf8 || encoding == Encoding::Utf8Bom)
        {
            bytes.erase(0, format.bom.size());
            return true;
        }
        return convert(bytes, format.bom.size(), format.charset, "UTF-8", error);
    }
    encoding = Encoding::Utf8;
    for (auto format : formats)
        if (hint == format.encoding && format.bom.empty() && format.encoding != Encoding::Utf8)
        {
            encoding = format.encoding;
            return convert(bytes, 0, format.charset, "UTF-8", error);
        }
    return true;
}

bool encodeFile(std::string& text, Encoding encoding, GError** error)
{
    for (auto format : formats)
    {
        if (format.encoding != encoding)
            continue;
        if (encoding != Encoding::Utf8 && encoding != Encoding::Utf8Bom &&
            !convert(text, 0, "UTF-8", format.charset, error))
            return false;
        text.insert(0, format.bom);
        return true;
    }
    return false;
}

Scintilla::EndOfLine detectEndOfLine(std::string_view text)
{
    auto pos = text.find_first_of("\r\n");
    if (pos == text.npos || text[pos] == '\n')
        return Scintilla::EndOfLine::Lf;
    return text.substr(pos).starts_with("\r\n") ? Scintilla::EndOfLine::CrLf : Scintilla::EndOfLine::Cr;
}

FileRules fileRules(GFile* file)
{
    FileRules rules;
    if (!file)
        return rules;
    auto* path = g_file_get_path(file);
    auto handle = editorconfig_handle_init();
    if (path && handle && editorconfig_parse(path, handle) == 0)
    {
        for (int i = 0; i < editorconfig_handle_get_name_value_count(handle); ++i)
        {
            const char *name, *raw;
            editorconfig_handle_get_name_value(handle, i, &name, &raw);
            std::string_view key(name), value(raw);
            int number = 0;
            auto parsed = std::from_chars(value.begin(), value.end(), number);
            bool width = parsed.ec == std::errc{} && parsed.ptr == value.end() && number > 0;
            if (key == "indent_style" && (value == "tab" || value == "space"))
                rules.useTabs = value == "tab";
            else if (key == "indent_size" && width)
                rules.indent = number;
            else if (key == "tab_width" && width)
                rules.tabWidth = number;
            else if (key == "trim_trailing_whitespace") rules.trim = value == "true";
            else if (key == "insert_final_newline") rules.finalNewline = value == "true";
            else if (key == "charset")
            {
                if (value == "utf-8") rules.encoding = Encoding::Utf8;
                if (value == "utf-8-bom") rules.encoding = Encoding::Utf8Bom;
                if (value == "utf-16le") rules.encoding = Encoding::Utf16LEPlain;
                if (value == "utf-16be") rules.encoding = Encoding::Utf16BEPlain;
                if (value == "latin1") rules.encoding = Encoding::Latin1;
            }
            else if (key == "end_of_line")
            {
                if (value == "lf") rules.eol = Scintilla::EndOfLine::Lf;
                if (value == "crlf") rules.eol = Scintilla::EndOfLine::CrLf;
                if (value == "cr") rules.eol = Scintilla::EndOfLine::Cr;
            }
        }
    }
    if (handle)
        editorconfig_handle_destroy(handle);
    g_free(path);
    return rules;
}

void applyIndentSettings(Scintilla::ScintillaCall& editor, const FileRules& rules)
{
    editor.SetTabWidth(rules.tabWidth);
    editor.SetIndent(rules.indent);
    editor.SetUseTabs(rules.useTabs);
    if (rules.eol)
        editor.SetEOLMode(*rules.eol);
}

SaveEdits prepareSave(std::string& text, const FileRules& rules, Scintilla::EndOfLine eol)
{
    SaveEdits edits;
    if (rules.trim)
    {
        size_t output = 0;
        for (size_t start = 0; start < text.size();)
        {
            auto end = text.find_first_of("\r\n", start);
            if (end == text.npos) end = text.size();
            auto trimmed = end;
            while (trimmed > start && (text[trimmed - 1] == ' ' || text[trimmed - 1] == '\t')) --trimmed;
            if (trimmed < end)
                edits.spaces.emplace_back(trimmed, end - trimmed);
            auto count = trimmed - start;
            if (output != start && count)
                std::char_traits<char>::move(text.data() + output, text.data() + start, count);
            output += count;
            while (end < text.size() && (text[end] == '\r' || text[end] == '\n'))
                text[output++] = text[end++];
            start = end;
        }
        text.resize(output);
    }
    if (rules.finalNewline && (text.empty() || (text.back() != '\r' && text.back() != '\n')))
    {
        edits.newline = eol == Scintilla::EndOfLine::CrLf ? "\r\n" : eol == Scintilla::EndOfLine::Cr ? "\r" : "\n";
        text += edits.newline;
    }
    return edits;
}

void SaveEdits::apply(Scintilla::ScintillaCall& editor) const
{
    if (spaces.empty() && newline.empty())
        return;
    editor.BeginUndoAction();
    for (auto it = spaces.rbegin(); it != spaces.rend(); ++it)
        editor.DeleteRange(it->first, it->second);
    if (!newline.empty())
        editor.AppendText(newline.size(), newline.data());
    editor.EndUndoAction();
}

bool loadText(GFile* file, std::string& text, Encoding& encoding, gchar** etag, GError** error, std::string* digest, std::optional<Encoding> hint)
{
    gchar* contents = nullptr;
    gsize length = 0;
    if (!g_file_load_contents(file, nullptr, &contents, &length, etag, error))
        return false;
    text.assign(contents, length);
    if (digest)
        *digest = contentDigest(text);
    g_free(contents);
    return decodeFile(text, encoding, error, hint ? hint : fileRules(file).encoding);
}

std::string contentDigest(std::string_view bytes)
{
    auto* checksum = g_compute_checksum_for_data(G_CHECKSUM_SHA256,
        reinterpret_cast<const guchar*>(bytes.data()), bytes.size());
    std::string result(checksum);
    g_free(checksum);
    return result;
}
