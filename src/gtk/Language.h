#pragma once

#include <string_view>

namespace Scintilla { class ScintillaCall; }

struct CommentStyle { const char *line = "", *begin = "", *end = ""; int atStart = 0; };

CommentStyle configureLanguage(Scintilla::ScintillaCall& editor, std::string_view language, bool dark = true);

#include <map>
#include <vector>
#include <string>

struct SyntaxStyle { std::string name, font; int fore, back, flags, size; bool filled; };
std::string syntaxSectionHeader(std::string_view language);
std::map<int, SyntaxStyle> defaultSyntaxStyles(std::string_view language);
std::map<int, SyntaxStyle> userSyntaxStyles(std::string_view language);

struct Snippet { std::string name, text; };
std::string_view languageForFile(std::string_view filename);
void registerCustomLexers();
std::vector<std::string_view> availableLanguages();
std::vector<std::string> languageWords(std::string_view language);
std::vector<Snippet> languageSnippets(std::string_view language);

const char* functionPattern(std::string_view language);
