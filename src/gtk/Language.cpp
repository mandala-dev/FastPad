#include "Language.h"
#include "../SyntaxPalette.h"
#include "../EditorHistory.h"
#include "ILexer.h"
#include "Lexilla.h"
#include "Scintilla.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <sstream>
#include <fstream>
#include <map>
#include <set>
#include <glib.h>

extern Lexilla::LexerModule lmAhk, lmLog, lmSnippets;

namespace
{
struct CommentEntry { std::string_view language; CommentStyle style; };
struct Mapping { std::string_view key; const char* value; };
struct Property { std::string_view lexer; const char* key; const char* value; };
struct ColorPair { int original, dark; };
struct Style { std::string_view owner; int index, fore, back, flags; const char *name, *font; int size, filled; };
struct IndexedValue { std::string_view owner; int index; const char* value; };
#include "LanguageData.inc"

template<size_t N>
const char* lookup(const Mapping (&table)[N], std::string_view key)
{
    for (const auto& entry : table)
        if (entry.key == key)
            return entry.value;
    return "";
}

int integer(std::string_view text, int base, int fallback)
{
    int result = 0;
    auto parsed = std::from_chars(text.data(), text.data() + text.size(), result, base);
    return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size() ? result : fallback;
}

int configuredColor(std::string_view value, int fallback)
{
    if (value.size() != 6) return fallback;
    int rgb = integer(value, 16, -1);
    return rgb < 0 ? fallback : ((rgb >> 16) | (rgb & 0xff00) | ((rgb & 0xff) << 16));
}

int darkColor(int color)
{
    for (const auto& pair : darkSubstitutions)
        if (pair.original == color) return pair.dark;
    const int r = color & 255, g = (color >> 8) & 255, b = color >> 16;
    double light = (std::min({r, g, b}) + std::max({r, g, b})) / 510.0;
    double target = std::clamp(1.0 - light, 0.05, 0.90);
    double range = std::min(light, 1.0 - light);
    double scale = range ? std::min(target, 1.0 - target) / range : 0;
    auto convert = [&](int v) { return std::clamp(static_cast<int>(std::lround(255 * target + (v - 255 * light) * scale)), 0, 255); };
    return convert(r) | (convert(g) << 8) | (convert(b) << 16);
}

int darkForeground(int foreground, int background, int flags)
{
    if (background == 0xffffff)
        switch (foreground)
        {
            case 0xff0000: return (flags & 1) ? 0xffaae2 : 0xffc99f;
            case 0xb00000: return 0xe5dc69;
            case 0x808080: return 0xbfe691;
            case 0x0080ff: return 0x77cbff;
            case 0x008000: return 0x9eab8d;
        }
    return darkColor(foreground);
}


}

void registerCustomLexers()
{
    static const bool registered = [] {
        for (auto* lexer : {&lmAhk, &lmLog, &lmSnippets})
            AddStaticLexerModule(lexer);
        return true;
    }();
    (void)registered;
}

std::string_view languageForFile(std::string_view filename)
{
    std::string lower(filename);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](char c) { return g_ascii_tolower(c); });
    std::string_view language = lookup(filenames, lower);
    auto dot = lower.find_last_of('.');
    if (language.empty() && dot != lower.npos)
        language = lookup(extensions, std::string_view(lower).substr(dot + 1));
    return language;
}

static const char* syntaxSection(std::string_view language)
{
    return lookup(lexerSections, lookup(lexers, language));
}

std::string syntaxSectionHeader(std::string_view language)
{
    auto section = syntaxSection(language);
    return "[" + std::string(section) + "]\nLexer=" + lookup(lexerIds, section) + "\nLexerName=" + lookup(lexers, language) + "\n";
}

std::map<int, SyntaxStyle> defaultSyntaxStyles(std::string_view language)
{
    auto lexer = lookup(lexers, language);
    std::map<int, SyntaxStyle> result;
    for (const auto& style : styles)
        if (style.owner == lexer)
            result[style.index] = {style.name, style.font, style.fore, style.back, style.flags, style.size, style.filled != 0};
    return result;
}

std::map<int, SyntaxStyle> userSyntaxStyles(std::string_view language)
{
    std::ifstream input(std::string(g_get_user_config_dir()) + "/revpad/userconfig");
    std::map<int, SyntaxStyle> result;
    if (!input) return result;
    auto defaults = defaultSyntaxStyles(language);
    std::string section = "[" + std::string(syntaxSection(language)) + "]";
    bool active = false;
    for (std::string line; std::getline(input, line);)
    {
        if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
        if (line.ends_with('\r')) line.pop_back();
        if (line.starts_with('[')) active = !g_ascii_strcasecmp(line.c_str(), section.c_str());
        if (!active || g_ascii_strncasecmp(line.c_str(), "Style", 5)) continue;
        size_t equals = line.find('=');
        if (equals == line.npos) continue;
        int index = integer(std::string_view(line).substr(5, equals - 5), 10, -1);
        auto it = defaults.find(index);
        if (it == defaults.end()) continue;
        auto style = it->second;
        auto** parts = g_strsplit(line.c_str() + equals + 1, ";", -1);
        auto count = g_strv_length(parts);
        if (count > 0 && *parts[0]) style.name = parts[0];
        if (count > 1) style.fore = configuredColor(parts[1], style.fore);
        if (count > 2) style.back = configuredColor(parts[2], style.back);
        if (count > 3) style.font = parts[3];
        if (count > 4) style.flags = integer(parts[4], 10, 0);
        if (count > 5) style.size = integer(parts[5], 10, 0);
        if (count > 6) style.back = configuredColor(parts[6], style.back);
        if (count > 7) style.filled = *parts[7] != 0;
        g_strfreev(parts);
        result[index] = std::move(style);
    }
    return result;
}

CommentStyle configureLanguage(Scintilla::ScintillaCall& editor, std::string_view language, bool dark)
{
    const char* lexer = lookup(lexers, language);
    editor.SetILexer(*lexer ? CreateLexer(lexer) : nullptr);
    editor.ClearDocumentStyle();
    editor.SetProperty("fold", "1");
    for (const auto& property : properties)
        if (property.lexer == lexer)
            editor.SetProperty(property.key, property.value);
    for (const auto& keyword : keywords)
        if (keyword.owner == language)
            editor.SetKeyWords(keyword.index, keyword.value);
    bool cppDark = dark && language == "C/C++" && std::string_view(lexer) == "cpp";
    auto overrides = userSyntaxStyles(language);
    for (const auto& style : styles)
        if (style.owner == lexer)
        {
            int fore = style.fore, back = style.back;
            int flags = style.flags, size = style.size;
            std::string font = style.font;
            bool filled = style.filled;
            if (auto it = overrides.find(style.index); it != overrides.end())
            {
                const auto& custom = it->second;
                fore = custom.fore;
                back = custom.back;
                flags = custom.flags;
                font = custom.font;
                size = custom.size;
                filled = custom.filled;
            }
            if (dark)
            {
                fore = darkForeground(fore, back, flags);
                back = darkColor(back);
            }
            if (cppDark)
            {
                fore = SyntaxPalette::cppForeground(style.index, fore);
                back = 0x141312;
            }
            editor.StyleSetFore(style.index, fore);
            editor.StyleSetBack(style.index, back);
            if (style.index == 0)
            {
                editor.StyleSetFore(STYLE_DEFAULT, fore);
                editor.StyleSetBack(STYLE_DEFAULT, back);
                if (cppDark) editor.StyleSetBack(STYLE_LINENUMBER, back);
            }
            if (!font.empty()) editor.StyleSetFont(style.index, font.c_str());
            if (size > 0) editor.StyleSetSize(style.index, size);
            editor.StyleSetBold(style.index, !cppDark && (flags & 1));
            editor.StyleSetItalic(style.index, !cppDark && (flags & 2));
            editor.StyleSetUnderline(style.index, !cppDark && (flags & 4));
            editor.StyleSetEOLFilled(style.index, filled);
        }
    if (!*lexer)
        editor.StyleSetFore(0, dark ? 0xD9D1C9 : 0);
    editor.Colourise(0, -1);
    for (const auto& entry : commentStyles)
        if (entry.language == language)
            return entry.style;
    return {};
}

std::vector<std::string_view> availableLanguages()
{
    std::set<std::string> installed;
    for (int i = 0; i < GetLexerCount(); ++i)
    {
        char name[128]{};
        GetLexerName(i, name, sizeof(name));
        installed.insert(name);
    }
    std::set<std::string_view> names;
    for (auto entry : lexers)
        if (!entry.key.empty() && installed.contains(entry.value))
            names.insert(entry.key);
    return {names.begin(), names.end()};
}

std::vector<std::string> languageWords(std::string_view language)
{
    std::vector<std::string> result;
    for (const auto& entry : keywords)
        if (entry.owner == language)
        {
            std::istringstream input(entry.value);
            std::string word;
            while (input >> word)
                result.push_back(std::move(word));
        }
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

std::vector<Snippet> languageSnippets(std::string_view language)
{
    std::map<std::string, std::string> entries;
    for (const auto& entry : snippets)
        if (entry.lexer == language)
            entries[entry.key] = entry.value;

    std::ifstream input(std::string(g_get_user_config_dir()) + "/revpad/autocomplete.ini");
    bool active = false;
    for (std::string line; std::getline(input, line);)
    {
        std::string_view row(line);
        if (row.starts_with("\xef\xbb\xbf")) row.remove_prefix(3);
        if (row.ends_with('\r')) row.remove_suffix(1);
        auto first = row.find_first_not_of(" \t");
        if (first == row.npos) continue;
        row.remove_prefix(first);
        if (row.starts_with('['))
        {
            auto end = row.find(']');
            active = end != row.npos && end - 1 == language.size() &&
                     !g_ascii_strncasecmp(row.data() + 1, language.data(), language.size());
            continue;
        }
        if (!active || g_ascii_strncasecmp(row.data(), "snippet_", 8) != 0)
            continue;
        auto separator = row.find('=');
        if (separator == row.npos) continue;
        auto key = row.substr(8, separator - 8);
        key = key.substr(0, key.find_last_not_of(" \t") + 1);
        if (key.empty()) continue;
        auto value = row.substr(separator + 1);
        if (!g_utf8_validate(key.data(), key.size(), nullptr) || !g_utf8_validate(value.data(), value.size(), nullptr)) continue;
        if (value.empty()) entries.erase(std::string(key));
        else entries[std::string(key)] = value;
    }
    std::vector<Snippet> result;
    for (const auto& [key, value] : entries)
        result.push_back({key, value});
    return result;
}

const char* functionPattern(std::string_view language)
{
    return lookup(functions, language);
}
