#include "Whitespace.h"
#include "../EditorHistory.h"
#include "SciLexer.h"
#include <algorithm>

namespace
{
void trim(Scintilla::ScintillaCall& editor)
{
    auto start = editor.SelectionEmpty() ? 0 : editor.SelectionStart();
    auto limit = editor.SelectionEmpty() ? editor.Length() : editor.SelectionEnd();
    auto first = editor.LineFromPosition(start);
    for (auto line = editor.LineFromPosition(limit); line >= first; --line)
    {
        auto end = editor.LineEndPosition(line);
        auto begin = end;
        auto lower = std::max(start, editor.PositionFromLine(line));
        while (begin > lower && (editor.CharAt(begin - 1) == ' ' || editor.CharAt(begin - 1) == '\t'))
            --begin;
        auto selectedEnd = std::min(end, limit);
        if (selectedEnd > begin)
            editor.DeleteRange(begin, selectedEnd - begin);
    }
}

void convert(Scintilla::ScintillaCall& editor, bool toSpaces)
{
    auto width = std::max(1, editor.TabWidth());
    auto lexer = editor.Lexer();
    bool preserveQuoted = lexer != SCLEX_XML && lexer != SCLEX_HTML;
    bool escaped = false;
    char quote = 0;
    Scintilla::Position column = 0;
    for (Scintilla::Position pos = 0; pos < editor.Length();)
    {
        auto ch = editor.CharAt(pos);
        if (ch == '\r' || ch == '\n')
        {
            escaped = false;
            if (quote == '\'')
                quote = 0;
        }
        else if (escaped)
            escaped = false;
        else if (preserveQuoted && ch == '\\')
            escaped = true;
        else if (preserveQuoted && (ch == '"' || ch == '\''))
        {
            if (quote == ch)
                quote = 0;
            else if (!quote)
                quote = ch;
        }
        else if (!quote && (ch == ' ' || ch == '\t'))
        {
            auto end = pos;
            auto col = column;
            while (end < editor.Length())
            {
                auto space = editor.CharAt(end);
                if (space != ' ' && space != '\t')
                    break;
                column += space == '\t' ? width - column % width : 1;
                ++end;
            }
            auto endColumn = column;
            std::string replacement;
            while (col < endColumn)
            {
                auto advance = width - col % width;
                if (!toSpaces && advance > 1 && col + advance <= endColumn)
                {
                    replacement += '\t';
                    col += advance;
                }
                else
                {
                    auto spaces = std::min(advance, endColumn - col);
                    replacement.append(spaces, ' ');
                    col += spaces;
                }
            }
            if (editor.StringOfRange({pos, end}) != replacement)
            {
                editor.SetTargetRange(pos, end);
                editor.ReplaceTarget(replacement);
            }
            pos += replacement.size();
            continue;
        }
        if (ch == '\r' || ch == '\n')
            column = 0;
        else
            column += ch == '\t' ? width - column % width : 1;
        pos = editor.PositionAfter(pos);
    }
}
}

void editWhitespace(Scintilla::ScintillaCall& editor, std::string_view command)
{
    if (editor.ReadOnly())
        return;
    editor.BeginUndoAction();
    if (command == "trim")
        trim(editor);
    else
        convert(editor, command == "tabs-to-spaces");
    editor.EndUndoAction();
}
