// Part of FastPad, derived from BowPad.
//
// Copyright (C) 2016-2017, 2021-2022 - Stefan Kueng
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
#include "ICommand.h"
#include "../ClangNavigation.h"
#include <future>
#include "FastPadUI.h"

class CCmdGotoSymbol : public ICommand
{
public:
    CCmdGotoSymbol(void* obj);
    ~CCmdGotoSymbol() override = default;

    bool    Execute() override;
    bool    Lookup(bool references);
    void    ScintillaNotify(SCNotification* notification) override;
    void    OnTimer(UINT id) override;

    UINT    GetCmdId() override { return cmdGotoSymbol; }

    HRESULT IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT* pPropVarCurrentValue, PROPVARIANT* pPropVarNewValue) override;
    void    TabNotify(TBHDR* ptbHdr) override;
    void    OnLangChanged() override;

private:
    ClangNavigation m_navigation;
    std::future<std::vector<ClangLocation>> m_pending;
    UINT m_timer = GetTimerID();
    DocID m_origin;
    sptr_t m_position = 0;
    bool m_references = false;
};

class CCmdClangReferences : public ICommand
{
public:
    CCmdClangReferences(void* obj, CCmdGotoSymbol* navigation) : ICommand(obj), m_navigation(navigation) {}
    UINT GetCmdId() override { return cmdClangReferences; }
    bool Execute() override { return m_navigation->Lookup(true); }
    HRESULT IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT*, PROPVARIANT* value) override;

private:
    CCmdGotoSymbol* m_navigation;
};
