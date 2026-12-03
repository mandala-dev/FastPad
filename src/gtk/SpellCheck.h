#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include "ScintillaTypes.h"
#include "ScintillaCall.h"

inline constexpr int spellingIndicator = 15;

std::vector<std::string> spellingLanguages();
std::string spellingLanguage();
bool setSpellingLanguage(const std::string& language);
void checkVisibleSpelling(Scintilla::ScintillaCall& editor, bool enabled, bool includeUppercase, bool commentsOnly);

std::vector<std::string> spellingSuggestions(const std::string& word);
bool acceptSpelling(const std::string& word, bool permanent);
