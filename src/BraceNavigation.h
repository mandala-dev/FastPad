#pragma once
#include <string>
#include <string_view>
#include <cstdint>
#include "../ext/scintilla/include/ScintillaTypes.h"
#include "../ext/scintilla/include/ScintillaCall.h"

namespace BraceNavigation
{
inline Scintilla::Position AtCaret(Scintilla::ScintillaCall& editor)
{
    constexpr std::string_view braces = "[](){}";
    auto caret = editor.CurrentPos();
    if (caret > 0 && braces.find(static_cast<char>(editor.CharAt(caret - 1))) != braces.npos)
        return caret - 1;
    if (caret < editor.Length() && braces.find(static_cast<char>(editor.CharAt(caret))) != braces.npos)
        return caret;
    return -1;
}

inline void GoTo(Scintilla::ScintillaCall& editor, bool select)
{
    auto brace = AtCaret(editor);
    if (brace < 0)
        return;
    auto match = editor.BraceMatch(brace, 0);
    if (match < 0)
        return;
    if (select)
    {
        if (match > brace)
            ++match;
        else
            ++brace;
    }
    else if (match == brace + 1 && editor.CurrentPos() > 0 && editor.CharAt(editor.CurrentPos() - 1))
        --match;
    editor.SetSel(select ? brace : match, match);
}
}
