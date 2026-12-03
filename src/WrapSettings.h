#pragma once

#include "EditorHistory.h"

inline void applyWrapIndent(Scintilla::ScintillaCall& editor, bool enabled)
{
    using namespace Scintilla;
    int width = editor.TabWidth() / 2;
    editor.SetWrapStartIndent(enabled ? (width > 0 ? width : 1) : 0);
    editor.SetWrapIndentMode(enabled ? WrapIndentMode::Indent : WrapIndentMode::Fixed);
    editor.SetWrapVisualFlags(enabled ? static_cast<WrapVisualFlag>(static_cast<int>(WrapVisualFlag::Start) |
                                                                 static_cast<int>(WrapVisualFlag::End)) : WrapVisualFlag::End);
    editor.SetWrapVisualFlagsLocation(WrapVisualLocation::StartByText);
    editor.SetMarginOptions(MarginOption::SubLineSelect);
}
