#pragma once

#include "EditorHistory.h"
#include <vector>

inline void toggleLineComments(Scintilla::ScintillaCall& sci, const std::string& prefix,
                               const std::string& suffix, bool atStart, bool spaceAfter)
{
    if (prefix.empty())
        return;
    const auto start = sci.SelectionStart();
    const auto end = sci.SelectionEnd();
    const auto first = sci.LineFromPosition(start);
    auto last = sci.LineFromPosition(end);
    if (end > start && end == sci.PositionFromLine(last))
        --last;

    const auto matches = [&](Scintilla::Position pos, const std::string& marker) {
        for (char c : marker)
            if (static_cast<char>(sci.CharAt(pos++)) != c)
                return false;
        return true;
    };
    struct LineEdit { Scintilla::Position start, end; };
    std::vector<LineEdit> lines;
    bool remove = true;
    const auto prefixLength = static_cast<Scintilla::Position>(prefix.size());
    const auto suffixLength = static_cast<Scintilla::Position>(suffix.size());
    for (auto line = first; line <= last; ++line)
    {
        const auto indent = sci.LineIndentPosition(line);
        const auto lineEnd = sci.LineEndPosition(line);
        if (indent == lineEnd && first != last)
            continue;
        const auto pos = atStart ? sci.PositionFromLine(line) : indent;
        lines.push_back({pos, lineEnd});
        remove = remove && lineEnd - pos >= prefixLength + suffixLength &&
                 matches(pos, prefix) && matches(lineEnd - suffixLength, suffix);
    }
    const std::string opening = spaceAfter ? prefix + " " : prefix;
    sci.BeginUndoAction();
    for (auto it = lines.rbegin(); it != lines.rend(); ++it)
    {
        if (remove)
        {
            if (suffixLength)
                sci.DeleteRange(it->end - suffixLength, suffixLength);
            auto length = prefixLength;
            if (spaceAfter && it->start + length < it->end && sci.CharAt(it->start + length) == ' ')
                ++length;
            sci.DeleteRange(it->start, length);
        }
        else
        {
            if (suffixLength)
                sci.InsertText(it->end, suffix.c_str());
            sci.InsertText(it->start, opening.c_str());
        }
    }
    sci.EndUndoAction();
}
