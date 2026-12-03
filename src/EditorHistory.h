#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include "../ext/scintilla/include/ScintillaTypes.h"
#include "../ext/scintilla/include/ScintillaCall.h"

namespace EditorHistory
{
enum class Command { Undo, Redo };

inline bool Available(Scintilla::ScintillaCall& editor, Command command)
{
    return command == Command::Undo ? editor.CanUndo() : editor.CanRedo();
}

inline void Execute(Scintilla::ScintillaCall& editor, Command command)
{
    if (command == Command::Undo)
        editor.Undo();
    else
        editor.Redo();
}
}
