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

enum class SymbolAction { Definition, References, Peek };

class CCmdGotoSymbol : public ICommand
{
public:
    CCmdGotoSymbol(void* obj);
    ~CCmdGotoSymbol() override = default;

    bool    Execute() override;
    bool    Lookup(SymbolAction action, sptr_t hoverPosition = -1);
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
    ULONGLONG m_started = 0;
    HWND m_activity = nullptr;
    DocID m_origin;
    sptr_t m_position = 0;
    SymbolAction m_action = SymbolAction::Definition;
    bool m_hover = false;
};

class CCmdClangAction : public ICommand
{
public:
    CCmdClangAction(void* obj, CCmdGotoSymbol* navigation, SymbolAction action) : ICommand(obj), m_navigation(navigation), m_action(action) {}
    UINT GetCmdId() override { return m_action == SymbolAction::Peek ? cmdPeekDefinition : cmdClangReferences; }
    bool Execute() override { return m_navigation->Lookup(m_action); }
    HRESULT IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT*, PROPVARIANT* value) override;

private:
    CCmdGotoSymbol* m_navigation;
    SymbolAction m_action;
};
