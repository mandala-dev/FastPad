// Part of RevPad, derived from BowPad.
//
// Copyright (C) 2013-2018, 2020-2023 - Stefan Kueng
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// See <http://www.gnu.org/licenses/> for a copy of the full license text
//

#pragma once

#include <algorithm>
#include <string>
#include <vector>

namespace FunctionSignature
{
inline void Trim(std::string& value)
{
    value.erase(value.find_last_not_of(" \t\n\r") + 1);
    value.erase(0, value.find_first_not_of(" \t\n\r"));
}

// Turns "Hello/* there */world" into "Helloworld"
inline void StripComments(std::string& f)
{
    constexpr char   commentBegin[]  = {"/*"};
    constexpr char   commentEnd[]    = {"*/"};
    constexpr size_t commentBeginLen = std::size(commentBegin) - 1;
    constexpr size_t commentEndLen   = std::size(commentEnd) - 1;

    for (size_t commentBeginPos = 0;;)
    {
        commentBeginPos = f.find(commentBegin, commentBeginPos);
        if (commentBeginPos == std::string::npos)
            break;
        size_t commentEndPos = f.find(commentEnd,
                                      commentBeginPos + commentBeginLen);
        if (commentEndPos == std::string::npos)
            break;
        f.erase(f.begin() + commentBeginPos,
                f.begin() + commentEndPos + commentEndLen);
    }
}

inline void Normalize(std::string& f, const std::vector<std::string>& functionRegexTrim)
{
    // Remove certain chars and replace adjacent whitespace inside the string.
    // Remember to patch up the size to reflect what we remove.
    StripComments(f);
    auto e = std::remove_if(f.begin(), f.end(), [](auto c) {
        return c == '\r' || c == '{';
    });
    f.erase(e, f.end());
    std::replace_if(
        f.begin(), f.end(), [](auto c) {
            return c == '\n' || c == '\t';
        },
        ' ');
    auto newEnd = std::unique(f.begin(), f.end(), [](auto lhs, auto rhs) -> bool {
        return (lhs == ' ' && rhs == ' ');
    });
    f.erase(newEnd, f.end());
    for (const auto& token : functionRegexTrim)
        if (!token.empty())
            for (size_t pos = 0; (pos = f.find(token, pos)) != f.npos;) f.erase(pos, token.size());
    Trim(f);
}

inline bool ParseSignature(const std::string& sig, std::string& name, std::string& nameAndArgs)
{
    static constexpr char   skip[]  = "\t :,.";
    static constexpr size_t skipLen = sizeof(skip) - 1;

    // Look for a ( of perhaps void x::f(whatever)
    if (size_t bracePos = sig.find('('); bracePos != std::string::npos)
    {
        size_t wPos = sig.find_last_of(skip, bracePos - 1, skipLen);
        size_t sPos = (wPos == std::string::npos) ? 0 : wPos + 1;

        // Functions returning pointer or reference will feature these symbols
        // before the name. Ignore them. This logic is a bit C language based.
        while (sPos < bracePos && (sig[sPos] == '*' || sig[sPos] == '&' || sig[sPos] == '^'))
            ++sPos;
        name.assign(sig, sPos, bracePos - sPos);
        nameAndArgs.assign(sig, sPos);
    }
    else
    {
        // Some languages have functions without (), or pseudo-functions like
        // properties in c#. Deal with those here.
        size_t wPos = sig.find_last_of(skip, std::string::npos, skipLen);
        size_t sPos = (wPos == std::string::npos) ? 0 : wPos + 1;

        name.assign(sig, sPos, wPos);
        nameAndArgs.assign(sig, sPos);
    }
    Trim(name);
    return !name.empty();
}

}
