#pragma once

#include <cstdio>
#include <cstdint>
#include <string>
#include <string_view>
#include "../ext/scintilla/include/ScintillaTypes.h"
#include "../ext/scintilla/include/ScintillaCall.h"

inline void configureControlCharacterDisplay(Scintilla::ScintillaCall& editor, bool dark)
{
    const int color = dark ? 0xC8F0FFFF : 0xC8002828;
    auto set = [&](int code) {
        char encoded[3]{};
        if (code < 0x80)
            encoded[0] = static_cast<char>(code);
        else
        {
            encoded[0] = static_cast<char>(0xc2);
            encoded[1] = static_cast<char>(code);
        }
        char label[4];
        std::snprintf(label, sizeof(label), "x%02X", static_cast<unsigned>(code));
        editor.SetRepresentation(encoded, label);
        editor.SetRepresentationAppearance(encoded, Scintilla::RepresentationAppearance::Blob | Scintilla::RepresentationAppearance::Colour);
        editor.SetRepresentationColour(encoded, color);
    };
    for (int code = 0; code < 0x20; ++code) set(code);
    for (int code = 0x7f; code < 0xa0; ++code) set(code);
}
