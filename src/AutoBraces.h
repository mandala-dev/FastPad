#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include "../ext/scintilla/include/ScintillaTypes.h"
#include "../ext/scintilla/include/ScintillaCall.h"
#include "../ext/lexilla/include/SciLexer.h"

inline bool InsertAutoBrace(Scintilla::ScintillaCall& editor, char opening)
{
    char closing;
    switch (opening)
    {
        case '(': closing = ')'; break;
        case '[': closing = ']'; break;
        case '{': closing = '}'; break;
        default: return false;
    }
    if (editor.ReadOnly() || editor.Selections() != 1)
        return false;
    switch (editor.Lexer())
    {
        case SCLEX_CONTAINER:
        case SCLEX_NULL:
        case SCLEX_PROPERTIES:
        case SCLEX_ERRORLIST:
        case SCLEX_MARKDOWN:
        case SCLEX_TXT2TAGS:
            return false;
    }

    char left[]{opening, 0}, right[]{closing, 0};
    if (editor.SelectionEmpty())
    {
        if (opening != '{')
            return false;
        editor.BeginUndoAction();
        editor.AddText(1, left);
        editor.AddText(1, right);
        editor.CharLeft();
        editor.EndUndoAction();
        return true;
    }

    auto start = editor.SelectionStart();
    auto end = editor.SelectionEnd();
    auto first = editor.LineFromPosition(start);
    auto last = editor.LineFromPosition(end);
    if (editor.PositionFromLine(last) == end)
        end = editor.LineEndPosition(--last);

    editor.BeginUndoAction();
    if (opening != '{' || start != editor.PositionFromLine(first) || end != editor.LineEndPosition(last))
    {
        editor.SetEmptySelection(start);
        editor.InsertText(start, left);
        editor.InsertText(end + 1, right);
        editor.SetEmptySelection(start + 1);
    }
    else
    {
        auto indent = editor.LineIndentation(first > 0 ? first - 1 : first);
        auto firstIndent = editor.LineIndentation(first);
        if (!indent)
            indent = firstIndent;
        editor.SetEmptySelection(end);
        editor.NewLine();
        editor.InsertText(-1, right);
        editor.SetLineIndentation(last + 1, indent);
        editor.SetEmptySelection(start);
        editor.InsertText(start, left);
        editor.SetEmptySelection(start + 1);
        editor.NewLine();
        editor.SetLineIndentation(first, indent);
        if (indent == firstIndent)
            for (auto line = first + 1; line <= last + 1; ++line)
                editor.SetLineIndentation(line, editor.LineIndentation(line) + editor.TabWidth());
    }
    editor.EndUndoAction();
    return true;
}
