// Part of RevPad, derived from BowPad.
//
// Copyright (C) 2013-2014, 2016-2017, 2021-2022 - Stefan Kueng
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
#include "../EditorHistory.h"
#include "ICommand.h"
#include "RevPadUI.h"

class CCmdUndo : public ICommand
{
public:
    CCmdUndo(void* obj)
        : ICommand(obj)
    {
    }

    ~CCmdUndo() override = default;

    bool Execute() override
    {
        EditorHistory::Execute(Scintilla(), EditorHistory::Command::Undo);
        return true;
    }

    UINT GetCmdId() override { return cmdUndo; }
    void AfterInit() override
    {
        InvalidateUICommand(UI_INVALIDATIONS_STATE, nullptr);
    }

    void ScintillaNotify(SCNotification* pScn) override
    {
        if (pScn->nmhdr.code == SCN_MODIFIED)
            InvalidateUICommand(UI_INVALIDATIONS_STATE, nullptr);
    }

    HRESULT IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT* /*pPropVarCurrentValue*/, PROPVARIANT* pPropVarNewValue) override
    {
        if (UI_PKEY_Enabled == key)
        {
            return UIInitPropertyFromBoolean(UI_PKEY_Enabled, EditorHistory::Available(Scintilla(), EditorHistory::Command::Undo), pPropVarNewValue);
        }
        return E_NOTIMPL;
    }
};

class CCmdRedo : public ICommand
{
public:
    CCmdRedo(void* obj)
        : ICommand(obj)
    {
    }

    ~CCmdRedo() override = default;

    bool Execute() override
    {
        EditorHistory::Execute(Scintilla(), EditorHistory::Command::Redo);
        return true;
    }

    UINT GetCmdId() override { return cmdRedo; }
    void AfterInit() override
    {
        InvalidateUICommand(UI_INVALIDATIONS_STATE, nullptr);
    }

    void ScintillaNotify(SCNotification* pScn) override
    {
        if (pScn->nmhdr.code == SCN_MODIFIED)
            InvalidateUICommand(UI_INVALIDATIONS_STATE, nullptr);
    }

    HRESULT IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT* /*pPropVarCurrentValue*/, PROPVARIANT* pPropVarNewValue) override
    {
        if (UI_PKEY_Enabled == key)
        {
            return UIInitPropertyFromBoolean(UI_PKEY_Enabled, EditorHistory::Available(Scintilla(), EditorHistory::Command::Redo), pPropVarNewValue);
        }
        return E_NOTIMPL;
    }
};
