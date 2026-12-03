#pragma once
#include <array>
#include <cstdint>
#include <string>
#include "ScintillaTypes.h"
#include "ScintillaCall.h"

using MarkPatterns = std::array<std::string, 4>;

class TextMarks
{
public:
    void configure(Scintilla::ScintillaCall& editor);
    void invalidate() { first = -1; }
    void paint(Scintilla::ScintillaCall& editor, const MarkPatterns& patterns);
private:
    Scintilla::Position first = -1, last = -1;
    Scintilla::Position selectionStart = -1, selectionEnd = -1;
    bool highlightedSelection = false;
    MarkPatterns painted;
};
