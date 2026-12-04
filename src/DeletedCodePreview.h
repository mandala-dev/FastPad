#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "ScintillaTypes.h"
#include "ScintillaCall.h"

class DeletedCodePreview
{
public:
    void show(Scintilla::ScintillaCall& editor, int line, const char* text)
    {
        editor.CallTipShow(editor.PositionFromLine(line), text);
        m_line = line;
        m_top = editor.FirstVisibleLine();
        m_offset = editor.XOffset();
        m_caret = editor.CurrentPos();
        m_anchor = editor.Anchor();
    }

    bool active(Scintilla::ScintillaCall& editor) const
    {
        return m_line >= 0 && editor.CallTipActive();
    }

    int dismiss(Scintilla::ScintillaCall& editor)
    {
        const int line = m_line;
        m_line = -1;
        if (line < 0 || !editor.CallTipActive())
            return -1;
        editor.CallTipCancel();
        return line;
    }

    void dismissIfMoved(Scintilla::ScintillaCall& editor)
    {
        // Scintilla can report change navigation's own scroll and selection after the popup opens.
        if (m_line >= 0 && (m_top != editor.FirstVisibleLine() || m_offset != editor.XOffset() ||
                             m_caret != editor.CurrentPos() || m_anchor != editor.Anchor()))
            dismiss(editor);
    }

private:
    int m_line = -1;
    Scintilla::Line m_top = 0;
    int m_offset = 0;
    Scintilla::Position m_caret = 0, m_anchor = 0;
};
