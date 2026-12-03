#pragma once

#include <string_view>

namespace Scintilla { class ScintillaCall; }

struct CommentStyle { const char *line = "", *begin = "", *end = ""; int atStart = 0; };

CommentStyle configureLanguage(Scintilla::ScintillaCall& editor, std::string_view language, bool dark = true);

#include <vector>
#include <string>

struct Snippet { std::string_view name, text; };
std::string_view languageForFile(std::string_view filename);
void registerCustomLexers();
std::vector<std::string_view> availableLanguages();
std::vector<std::string> languageWords(std::string_view language);
std::vector<Snippet> languageSnippets(std::string_view language);

const char* functionPattern(std::string_view language);
