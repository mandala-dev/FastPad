#pragma once

#include "SciLexer.h"

namespace SyntaxPalette
{
// Scintilla and COLORREF both store red in the low byte.
inline constexpr unsigned rgb(unsigned red, unsigned green, unsigned blue)
{
    return red | (green << 8) | (blue << 16);
}

inline constexpr unsigned cppForeground(int style, unsigned fallback)
{
    switch (style)
    {
        case SCE_C_IDENTIFIER:
            return rgb(0xC9, 0xD1, 0xD9);
        case SCE_C_DEFAULT:
        case SCE_C_OPERATOR:
            return rgb(0xBB, 0xBE, 0xBF);
        case SCE_C_COMMENT:
        case SCE_C_COMMENTLINE:
        case SCE_C_COMMENTDOC:
        case SCE_C_COMMENTLINEDOC:
        case SCE_C_COMMENTDOCKEYWORD:
        case SCE_C_COMMENTDOCKEYWORDERROR:
        case SCE_C_PREPROCESSORCOMMENT:
        case SCE_C_PREPROCESSORCOMMENTDOC:
        case SCE_C_TASKMARKER:
            return rgb(0x8B, 0x94, 0x9E);
        case SCE_C_NUMBER:
            return rgb(0x79, 0xC0, 0xFF);
        case SCE_C_WORD:
            return rgb(0xFF, 0x7B, 0x72);
        case SCE_C_PREPROCESSOR:
            return rgb(0xFF, 0x7B, 0x72);
        case SCE_C_STRING:
        case SCE_C_CHARACTER:
        case SCE_C_STRINGEOL:
        case SCE_C_REGEX:
        case SCE_C_VERBATIM:
        case SCE_C_STRINGRAW:
        case SCE_C_TRIPLEVERBATIM:
        case SCE_C_HASHQUOTEDSTRING:
            return rgb(0xA5, 0xD6, 0xFF);
        case SCE_C_ESCAPESEQUENCE:
            return rgb(0xFF, 0x7B, 0x72);
        case SCE_C_WORD2: // Project functions collected in keyword list 2.
            return rgb(0xD2, 0xA8, 0xFF);
        case SCE_C_UUID:
        case SCE_C_GLOBALCLASS:
        case SCE_C_USERLITERAL:
            return rgb(0x79, 0xC0, 0xFF);
        default:
            return fallback;
    }
}

}
