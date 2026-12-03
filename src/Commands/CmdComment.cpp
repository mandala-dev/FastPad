// Part of RevPad, derived from BowPad.
//
// Copyright (C) 2013-2016, 2019, 2021-2022 - Stefan Kueng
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
#include "stdafx.h"
#include "../LineComments.h"
#include "CmdComment.h"
#include "LexStyles.h"

bool CCmdComment::Execute()
{
    if (!HasActiveDocument()) return false;
    const auto& styles = CLexStyles::Instance();
    const auto& lang = GetActiveDocument().GetLanguage();
    commentSelection(Scintilla(), styles.GetCommentLineForLang(lang), styles.GetCommentStreamStartForLang(lang),
                     styles.GetCommentStreamEndForLang(lang), styles.GetCommentLineAtStartForLang(lang));
    return true;
}

bool CCmdToggleLineComment::Execute()
{
    if (!HasActiveDocument())
        return false;
    const auto& styles = CLexStyles::Instance();
    const auto& lang = GetActiveDocument().GetLanguage();
    auto prefix = styles.GetCommentLineForLang(lang);
    std::string suffix;
    if (prefix.empty())
    {
        prefix = styles.GetCommentStreamStartForLang(lang);
        suffix = styles.GetCommentStreamEndForLang(lang);
        if (prefix.empty() || suffix.empty())
            return false;
    }

    toggleLineComments(Scintilla(), prefix, suffix, styles.GetCommentLineAtStartForLang(lang), false);
    return true;
}

bool CCmdUnComment::Execute()
{
    if (!HasActiveDocument()) return false;
    const auto& styles = CLexStyles::Instance();
    const auto& lang = GetActiveDocument().GetLanguage();
    uncommentSelection(Scintilla(), styles.GetCommentLineForLang(lang), styles.GetCommentStreamStartForLang(lang),
                       styles.GetCommentStreamEndForLang(lang));
    return true;
}
