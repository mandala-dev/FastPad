// Part of FastPad, derived from BowPad.
//
// Copyright (C) 2016-2017, 2020-2022, 2024 - Stefan Kueng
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
#include "CmdGotoSymbol.h"
#include "UnicodeUtils.h"
#include "LexStyles.h"
#include "OnOutOfScope.h"
#include <filesystem>

extern void findReplaceFindFunction(void* mainWnd, const std::wstring& functionName);

CCmdGotoSymbol::CCmdGotoSymbol(void* obj)
    : ICommand(obj)
{
}

bool CCmdGotoSymbol::Execute()
{
    if (HasActiveDocument() && GetActiveDocument().GetLanguage() == "C/C++" && !GetActiveDocument().m_path.empty())
        return Lookup(false);
    if (HasActiveDocument())
    {
        const auto& doc       = GetActiveDocument();
        const auto& funcRegex = CLexStyles::Instance().GetFunctionRegexForLang(doc.GetLanguage());
        if (!funcRegex.empty())
        {
            std::wstring symbolName = CUnicodeUtils::StdGetUnicode(GetSelectedText(SelectionHandling::CurrentWordIfSelectionIsEmpty));
            if (!symbolName.empty())
            {
                findReplaceFindFunction(m_pMainWindow, symbolName);
                return true;
            }
        }
    }
    return false;
}

bool CCmdGotoSymbol::Lookup(bool references)
{
    if (!HasActiveDocument() || GetActiveDocument().GetLanguage() != "C/C++" || GetActiveDocument().m_path.empty())
        return false;
    if (m_pending.valid()) return true;
    const auto& doc = GetActiveDocument();
    std::wstring root = GetFileTreePath();
    std::error_code error;
    if (root.empty() || !std::filesystem::is_directory(root, error))
        root = std::filesystem::path(doc.m_path).parent_path().wstring();
    m_origin = GetDocIdOfCurrentTab();
    m_position = Scintilla().CurrentPos();
    m_references = references;
    auto line = Scintilla().LineFromPosition(m_position);
    auto column = Scintilla().CountCodeUnits(Scintilla().PositionFromLine(line), m_position);
    std::vector<ClangDocument> documents{{doc.m_path, GetTextRange(0, Scintilla().Length())}};
    for (int i = 0; i < GetTabCount(); ++i)
    {
        auto id = GetDocIDFromTabIndex(i);
        const auto& other = GetDocumentFromID(id);
        if (id != m_origin && other.m_bIsDirty && other.GetLanguage() == "C/C++" && !other.m_path.empty())
            documents.push_back({other.m_path, GetBufferText(id)});
    }
    m_pending = std::async(std::launch::async, [this, root, documents = std::move(documents), line, column, references] {
        return m_navigation.Lookup(root, documents, static_cast<int>(line), static_cast<int>(column), references);
    });
    SetTimer(GetHwnd(), m_timer, 60, nullptr);
    return true;
}

void CCmdGotoSymbol::ScintillaNotify(SCNotification* notification)
{
    if (m_pending.valid() && notification->nmhdr.code == SCN_MODIFIED &&
        (notification->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT)))
        m_origin = DocID();
}

HRESULT CCmdClangReferences::IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT*, PROPVARIANT* value)
{
    if (key == UI_PKEY_Enabled)
        return UIInitPropertyFromBoolean(key, HasActiveDocument() && GetActiveDocument().GetLanguage() == "C/C++" &&
                                         !GetActiveDocument().m_path.empty(), value);
    return E_NOTIMPL;
}

void CCmdGotoSymbol::OnTimer(UINT id)
{
    if (id != m_timer || !m_pending.valid() || m_pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;
    KillTimer(GetHwnd(), m_timer);
    const bool current = HasActiveDocument() && GetDocIdOfCurrentTab() == m_origin && Scintilla().CurrentPos() == m_position;
    try
    {
        auto locations = m_pending.get();
        if (!current) return;
        if (locations.empty())
        {
            if (m_references) MessageBoxW(GetHwnd(), L"No indexed references found.", L"FastPad", MB_OK);
            else findReplaceFindFunction(m_pMainWindow, CUnicodeUtils::StdGetUnicode(GetCurrentWord(false)));
            return;
        }
        size_t selected = 0;
        if (locations.size() > 1)
        {
            HMENU menu = CreatePopupMenu();
            if (!menu) return;
            OnOutOfScope(DestroyMenu(menu));
            for (const auto& loc : locations)
            {
                auto label = loc.path + L":" + std::to_wstring(loc.line + 1) + L":" + std::to_wstring(loc.column + 1);
                for (size_t p = 0; (p = label.find(L'&', p)) != std::wstring::npos; p += 2)
                    label.insert(p, 1, L'&');
                AppendMenuW(menu, MF_STRING, ++selected, label.c_str());
            }
            POINT point{};
            GetCursorPos(&point);
            auto choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, GetHwnd(), nullptr);
            if (!choice) return;
            selected = choice - 1;
        }
        const auto& target = locations[selected];
        if (OpenFile(target.path.c_str(), OpenFlags::AddToMRU) >= 0)
        {
            auto pos = Scintilla().PositionRelativeCodeUnits(Scintilla().PositionFromLine(target.line), target.column);
            GotoLine(target.line);
            Scintilla().GotoPos(pos);
        }
    }
    catch (const std::exception& e)
    {
        if (!current) return;
        MessageBoxW(GetHwnd(), CUnicodeUtils::StdGetUnicode(e.what()).c_str(), L"FastPad - clangd", MB_OK | MB_ICONINFORMATION);
        if (!m_references) findReplaceFindFunction(m_pMainWindow, CUnicodeUtils::StdGetUnicode(GetCurrentWord(false)));
    }
}

HRESULT CCmdGotoSymbol::IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT* /*pPropVarCurrentValue*/, PROPVARIANT* pPropVarNewValue)
{
    if (UI_PKEY_Enabled == key)
    {
        if (HasActiveDocument())
        {
            const auto& doc       = GetActiveDocument();
            const auto& funcRegex = CLexStyles::Instance().GetFunctionRegexForLang(doc.GetLanguage());
            return UIInitPropertyFromBoolean(UI_PKEY_Enabled, !funcRegex.empty(), pPropVarNewValue);
        }
        return UIInitPropertyFromBoolean(UI_PKEY_Enabled, false, pPropVarNewValue);
    }
    return E_NOTIMPL;
}

void CCmdGotoSymbol::TabNotify(TBHDR* ptbHdr)
{
    if (ptbHdr->hdr.code == TCN_SELCHANGE)
        OnLangChanged();
}

void CCmdGotoSymbol::OnLangChanged()
{
    InvalidateUICommand(cmdClangReferences, UI_INVALIDATIONS_PROPERTY, &UI_PKEY_Enabled);
    InvalidateUICommand(UI_INVALIDATIONS_PROPERTY, &UI_PKEY_Enabled);
}
