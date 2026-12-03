#pragma once

#include <string>
namespace Scintilla { class ScintillaCall; }

std::string sessionUndoHistory(Scintilla::ScintillaCall& editor);
bool restoreSessionUndo(Scintilla::ScintillaCall& editor, const std::string& history);
