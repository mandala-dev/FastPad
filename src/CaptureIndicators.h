#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include "../ext/scintilla/include/ScintillaTypes.h"
#include "../ext/scintilla/include/ScintillaCall.h"

namespace CaptureIndicators
{
inline constexpr int first = 18;
inline constexpr std::array colors = {0x000050, 0x005000, 0x500000, 0x505000, 0x005050,
                                      0x500050, 0x505050, 0x282850, 0x285028, 0x502828};

template<class ThemeColor>
void configure(Scintilla::ScintillaCall& editor, ThemeColor themeColor)
{
    for (size_t group = 0; group < colors.size(); ++group)
    {
        const int indicator = first + static_cast<int>(group);
        editor.IndicSetStyle(indicator, Scintilla::IndicatorStyle::Box);
        editor.IndicSetFore(indicator, themeColor(colors[group]));
        editor.IndicSetStrokeWidth(indicator, 300);
    }
}
}
