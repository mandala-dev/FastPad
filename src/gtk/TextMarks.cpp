#include "TextMarks.h"
#include "ScintillaStructures.h"
#include <algorithm>

namespace
{
constexpr int baseIndicator = 9;
constexpr int selectionIndicator = 13;
constexpr std::array colors{0x8080b4, 0x80b480, 0xb48080, 0x80b4b4};
}

void TextMarks::configure(Scintilla::ScintillaCall& editor)
{
    editor.IndicSetStyle(selectionIndicator, Scintilla::IndicatorStyle::RoundBox);
    editor.IndicSetFore(selectionIndicator, 0x60B050);
    editor.IndicSetUnder(selectionIndicator, true);
    editor.IndicSetAlpha(selectionIndicator, static_cast<Scintilla::Alpha>(75));
    for (int i = 0; i < 4; ++i)
    {
        editor.IndicSetStyle(baseIndicator + i, Scintilla::IndicatorStyle::RoundBox);
        editor.IndicSetFore(baseIndicator + i, colors[i]);
        editor.IndicSetUnder(baseIndicator + i, true);
        editor.IndicSetAlpha(baseIndicator + i, static_cast<Scintilla::Alpha>(110));
    }
}

void TextMarks::paint(Scintilla::ScintillaCall& editor, const MarkPatterns& patterns)
{
    const auto start = editor.SelectionStart(), finish = editor.SelectionEnd();
    const bool singleLine = editor.Selections() == 1 && start != finish &&
        editor.LineFromPosition(start) == editor.LineFromPosition(finish);
    if (!singleLine && !highlightedSelection && painted == MarkPatterns{} && patterns == MarkPatterns{})
        return;
    auto top = editor.FirstVisibleLine();
    auto begin = editor.PositionFromLine(editor.DocLineFromVisible(top));
    auto bottom = editor.DocLineFromVisible(top + editor.LinesOnScreen() + 1);
    auto end = bottom < 0 || bottom >= editor.LineCount() ? editor.Length() : editor.LineEndPosition(bottom);
    if (first == begin && last == end && patterns == painted && start == selectionStart &&
        finish == selectionEnd && singleLine == highlightedSelection)
        return;
    first = begin;
    last = end;
    const auto previous = editor.IndicatorCurrent();
    if (singleLine || highlightedSelection)
    {
        editor.SetIndicatorCurrent(selectionIndicator);
        editor.IndicatorClearRange(0, editor.Length());
        if (singleLine)
        {
            auto text = editor.StringOfRange({start, finish});
            if (text.find_first_not_of(" \t") != text.npos && text.find('\0') == text.npos)
            {
                Scintilla::TextToFindFull search{{begin, end}, text.c_str(), {}};
                while (editor.FindTextFull(Scintilla::FindOption::MatchCase, &search) >= 0)
                {
                    if (search.chrgText.cpMin != start)
                        editor.IndicatorFillRange(search.chrgText.cpMin, search.chrgText.cpMax - search.chrgText.cpMin);
                    search.chrg.cpMin = editor.PositionAfter(search.chrgText.cpMin);
                }
            }
        }
    }
    selectionStart = start;
    selectionEnd = finish;
    highlightedSelection = singleLine;
    for (int i = 0; i < 4; ++i)
    {
        const auto& pattern = patterns[i];
        if (pattern.empty() && painted[i].empty())
            continue;
        editor.SetIndicatorCurrent(baseIndicator + i);
        if (painted[i] != pattern)
            editor.IndicatorClearRange(0, editor.Length());
        else
            editor.IndicatorClearRange(begin, end - begin);
        if (pattern.empty() || pattern.find('\0') != pattern.npos)
            continue;
        // Include neighboring lines for a match crossing the visible boundary.
        auto lines = std::count_if(pattern.begin(), pattern.end(), [](char c) { return c == '\n' || c == '\r'; });
        auto startLine = std::max<Scintilla::Line>(0, editor.LineFromPosition(begin) - lines);
        auto endLine = std::min<Scintilla::Line>(editor.LineCount() - 1, editor.LineFromPosition(end) + lines);
        Scintilla::TextToFindFull search{{editor.PositionFromLine(startLine), editor.LineEndPosition(endLine)}, pattern.c_str(), {}};
        while (editor.FindTextFull(Scintilla::FindOption::None, &search) >= 0)
        {
            editor.IndicatorFillRange(search.chrgText.cpMin, search.chrgText.cpMax - search.chrgText.cpMin);
            search.chrg.cpMin = search.chrgText.cpMax;
        }
    }
    editor.SetIndicatorCurrent(previous);
    painted = patterns;
}
