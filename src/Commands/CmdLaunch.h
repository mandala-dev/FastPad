// Part of FastPad, derived from BowPad.
//
// Copyright (C) 2013-2014, 2016-2017, 2020-2022 - Stefan Kueng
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
#include "FastPadUI.h"
#include "BaseDialog.h"
#include "DlgResizer.h"
#include "StringUtils.h"

class LaunchBase : public ICommand
{
public:
    LaunchBase(void* obj)
        : ICommand(obj)
    {
    }

    ~LaunchBase() override = default;

protected:
    bool Launch(const std::wstring& cmdline) const;
};

class CCmdLaunchConsole : public LaunchBase
{
public:
    CCmdLaunchConsole(void* obj)
        : LaunchBase(obj)
    {
    }
    ~CCmdLaunchConsole() override = default;

    bool Execute() override
    {
        if (HasActiveDocument() && !GetActiveDocument().m_path.empty())
            return Launch(L"cmd /K cd /d \"$(TAB_DIR)\"");
        else
            return Launch(L"cmd /K");
    }
    UINT GetCmdId() override { return cmdLaunchConsole; }
};

class CCmdLaunchExplorer : public LaunchBase
{
public:
    CCmdLaunchExplorer(void* obj)
        : LaunchBase(obj)
    {
    }
    ~CCmdLaunchExplorer() override = default;

    bool Execute() override { return Launch(L"explorer \"$(TAB_DIR)\""); }
    UINT GetCmdId() override { return cmdLaunchExplorer; }
};

class CCmdLaunchCustom : public LaunchBase
{
public:
    CCmdLaunchCustom(UINT customId, void* obj);
    ~CCmdLaunchCustom() override = default;

    bool    Execute() override { return Launch(CIniSettings::Instance().GetString(L"CustomLaunch", m_settingsID.c_str(), L"")); }
    UINT    GetCmdId() override { return m_customCmdId; }
    void    AfterInit() override;

    HRESULT IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT* pPropVarCurrentValue, PROPVARIANT* pPropVarNewValue) override;

private:
    UINT         m_customId;
    UINT         m_customCmdId;
    std::wstring m_settingsID;
};

class CCustomCommandsDlg : public CDialog
{
public:
    CCustomCommandsDlg();
    ~CCustomCommandsDlg() override = default;

protected:
    LRESULT CALLBACK DlgFunc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam) override;
    LRESULT          DoCommand(int id);

private:
    CDlgResizer m_resizer;
};

class CCmdCustomCommands : public ICommand
{
public:
    CCmdCustomCommands(void* obj)
        : ICommand(obj)
    {
    }
    ~CCmdCustomCommands() override = default;

    bool Execute() override;
    UINT GetCmdId() override { return cmdCustomCommands; }
};
