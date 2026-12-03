#pragma once

#include "EditorHistory.h"

namespace LineCommands
{
inline void editAtLineEnds(Scintilla::ScintillaCall& editor)
{
    if (editor.SelectionEmpty())
        return;
    auto first = editor.LineFromPosition(editor.SelectionStart());
    auto last = editor.LineFromPosition(editor.SelectionEnd());
    auto position = editor.LineEndPosition(first);
    editor.SetSelection(position, position);
    for (auto line = first + 1; line <= last; ++line)
    {
        position = editor.LineEndPosition(line);
        editor.AddSelection(position, position);
    }
}

inline void removeEmptyLines(Scintilla::ScintillaCall& editor)
{
    auto first = editor.LineFromPosition(editor.SelectionStart());
    auto end = editor.LineFromPosition(editor.SelectionEnd());
    if (first == end)
    {
        first = 0;
        end = editor.LineCount();
    }
    editor.BeginUndoAction();
    for (auto line = end; line > first;)
    {
        --line;
        if (editor.LineIndentPosition(line) != editor.LineEndPosition(line))
            continue;
        auto start = editor.PositionFromLine(line);
        auto after = line + 1 < editor.LineCount() ? editor.PositionFromLine(line + 1) : editor.Length();
        if (after > start)
            editor.DeleteRange(start, after - start);
    }
    editor.EndUndoAction();
}
}
