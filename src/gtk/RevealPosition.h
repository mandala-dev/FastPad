#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include "ScintillaTypes.h"
#include "ScintillaCall.h"

inline void revealSelection(Scintilla::ScintillaCall& editor, Scintilla::Position anchor, Scintilla::Position caret)
{
    anchor = std::clamp<Scintilla::Position>(anchor, 0, editor.Length());
    caret = std::clamp<Scintilla::Position>(caret, 0, editor.Length());
    const auto anchorLine = editor.LineFromPosition(anchor);
    const auto line = editor.LineFromPosition(caret);
    if (!editor.LineVisible(anchorLine))
        editor.EnsureVisible(anchorLine);
    if (!editor.LineVisible(line))
        editor.EnsureVisible(line);
    const auto displayLine = editor.VisibleFromDocLine(line);
    const auto first = editor.FirstVisibleLine();
    const bool outside = displayLine < first || displayLine >= first + editor.LinesOnScreen();
    editor.SetSel(anchor, caret);
    if (outside)
        editor.VerticalCentreCaret();
    editor.ScrollCaret();
}

inline void revealPosition(Scintilla::ScintillaCall& editor, Scintilla::Position position)
{
    revealSelection(editor, position, position);
}
