#include "Language.h"
#include "../SyntaxPalette.h"
#include "../EditorHistory.h"
#include "ILexer.h"
#include "Lexilla.h"
#include "Scintilla.h"

#include <algorithm>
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
struct Style { std::string_view owner; int index, fore, back, darkFore, darkBack, flags; };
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
    for (const auto& style : styles)
        if (style.owner == lexer)
        {
            auto fore = dark ? style.darkFore : style.fore;
            auto back = dark ? style.darkBack : style.back;
            if (cppDark)
            {
                fore = SyntaxPalette::cppForeground(style.index, fore);
                back = 0x141312;
            }
            editor.StyleSetFore(style.index, fore);
            editor.StyleSetBack(style.index, back);
            editor.StyleSetBold(style.index, !cppDark && (style.flags & 1));
            editor.StyleSetItalic(style.index, !cppDark && (style.flags & 2));
            editor.StyleSetUnderline(style.index, !cppDark && (style.flags & 4));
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
