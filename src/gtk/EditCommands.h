#pragma once
#include <cstdint>
#include "ScintillaTypes.h"
#include <string_view>
#include <vector>

namespace Scintilla { class ScintillaCall; }
struct CommentStyle;
void editCommand(Scintilla::ScintillaCall& editor, std::string_view command, const CommentStyle& comment);
inline constexpr int bookmarkMargin = 3;
void toggleBookmark(Scintilla::ScintillaCall& editor, Scintilla::Line line);
bool hasBookmarks(Scintilla::ScintillaCall& editor);
void clickFoldingMargin(Scintilla::ScintillaCall& editor, Scintilla::Line line, int modifiers);
void applyFoldingMargin(Scintilla::ScintillaCall& editor);
void configureEditing(Scintilla::ScintillaCall& editor);
void indentNewLine(Scintilla::ScintillaCall& editor, int character);
std::vector<int> bookmarkLines(Scintilla::ScintillaCall& editor);
void restoreBookmarks(Scintilla::ScintillaCall& editor, const std::vector<int>& lines);
void highlightBrace(Scintilla::ScintillaCall& editor);
