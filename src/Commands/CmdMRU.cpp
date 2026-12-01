Ã¯Â»Â¿// Part of FastPad, derived from BowPad.
//
// Copyright (C) 2014, 2021-2022 - Stefan Kueng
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
#include "CmdMRU.h"
#include "FastPad.h"
#include "MRU.h"
#include "ResString.h"
#include "Theme.h"
#include "resource.h"

namespace
{
struct RecentList
{
    std::vector<MRUItem> items;
    std::wstring openPath;

    void Refresh(HWND list, int selected)
    {
        items = CMRU::Instance().RecentItems();
        EnableWindow(GetDlgItem(GetParent(list), IDC_CLEAR_RECENT), !items.empty());
        ListView_DeleteAllItems(list);
        for (int i = 0; i < static_cast<int>(items.size()); ++i)
        {
            auto& item = items[i];
            LVITEM row{};
            row.mask = LVIF_TEXT | LVIF_GROUPID;
            row.iItem = i;
            row.iGroupId = item.folder ? 1 : 2;
            auto label = item.path;
            if (item.folder && !label.ends_with(L'\\')) label += L'\\';
            row.pszText = label.data();
            ListView_InsertItem(list, &row);
            ListView_SetItemText(list, i, 1, const_cast<wchar_t*>(item.pinned ? L"\u2713" : L""));
            ListView_SetItemText(list, i, 2, const_cast<wchar_t*>(L"\u00D7"));
        }
        if (!items.empty())
        {
            selected = std::clamp(selected, 0, static_cast<int>(items.size()) - 1);
            ListView_SetItemState(list, selected, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(list, selected, FALSE);
        }
    }

    void Activate(HWND dlg, HWND list, int index, int column)
    {
        if (index < 0 || index >= static_cast<int>(items.size())) return;
        const auto item = items[index];
        if (column == 0)
        {
            openPath = item.path;
            EndDialog(dlg, IDOK);
            return;
        }
        if (column == 1) CMRU::Instance().PinPath(item.path, !item.pinned);
        else if (column == 2) CMRU::Instance().RemovePath(item.path, true);
        else return;
        Refresh(list, index);
        if (column == 1)
        {
            for (int i = 0; i < static_cast<int>(items.size()); ++i)
                if (items[i].path == item.path)
                {
                    ListView_SetItemState(list, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                    ListView_EnsureVisible(list, i, FALSE);
                    break;
                }
        }
    }
};

void PaintRecentHeadings(HWND list, HDC dc)
{

    for (int group : {1, 2})
    {
        RECT rect{};
        if (!ListView_GetGroupRect(list, group, LVGGR_HEADER, &rect) || rect.bottom <= 0)
            continue;
        const int saved = SaveDC(dc);
        IntersectClipRect(dc, rect.left, (std::max)(0L, rect.top), rect.right, rect.bottom);
        const COLORREF background = ListView_GetBkColor(list);
        const COLORREF foreground = ListView_GetTextColor(list);
        SetDCBrushColor(dc, background);
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        SelectObject(dc, reinterpret_cast<HFONT>(SendMessage(list, WM_GETFONT, 0, 0)));
        SetTextColor(dc, foreground);
        SetBkMode(dc, TRANSPARENT);
        const wchar_t* label = group == 1 ? L"Folders" : L"Files";
        const int gap = GetDialogBaseUnits() & 0xFFFF;
        rect.left += gap;
        SIZE extent{};
        GetTextExtentPoint32W(dc, label, lstrlenW(label), &extent);
        DrawTextW(dc, label, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        rect.left += extent.cx + gap;
        rect.right -= gap;
        rect.top = (rect.top + rect.bottom) / 2;
        rect.bottom = rect.top + 1;
        SetDCBrushColor(dc, foreground);
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        RestoreDC(dc, saved);
    }
}

// Group headings are labels. Keep mouse and keyboard interaction on the history entries.
LRESULT CALLBACK RecentListProc(HWND list, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
    if (msg == WM_PAINT || msg == WM_PRINTCLIENT)
    {
        auto result = DefSubclassProc(list, msg, wParam, lParam);
        HDC dc = wParam ? reinterpret_cast<HDC>(wParam) : GetDC(list);
        if (dc)
        {
            PaintRecentHeadings(list, dc);
            if (!wParam) ReleaseDC(list, dc);
        }
        return result;
    }
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK || msg == WM_LBUTTONUP || msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP)
    {
        POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        for (int group : {1, 2})
        {
            RECT heading{};
            if (ListView_GetGroupRect(list, group, LVGGR_HEADER, &heading) && PtInRect(&heading, point))
                return 0;
        }
    }
    if (msg == WM_KEYDOWN && ListView_GetItemCount(list))
    {
        const int last = ListView_GetItemCount(list) - 1;
        int row = ListView_GetNextItem(list, -1, LVNI_FOCUSED);
        switch (wParam)
        {
            case VK_UP:    --row; break;
            case VK_DOWN:  ++row; break;
            case VK_HOME:  row = 0; break;
            case VK_END:   row = last; break;
            case VK_PRIOR: row -= ListView_GetCountPerPage(list); break;
            case VK_NEXT:  row += ListView_GetCountPerPage(list); break;
            default: return DefSubclassProc(list, msg, wParam, lParam);
        }
        row = std::clamp(row, 0, last);
        ListView_SetItemState(list, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, row, FALSE);
        return 0;
    }
    return DefSubclassProc(list, msg, wParam, lParam);
}

INT_PTR CALLBACK RecentDialog(HWND dlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    HWND list = GetDlgItem(dlg, IDC_RECENT_LIST);
    auto* state = reinterpret_cast<RecentList*>(GetWindowLongPtrW(dlg, DWLP_USER));
    if (message == WM_INITDIALOG)
    {
        state = reinterpret_cast<RecentList*>(lParam);
        SetWindowLongPtrW(dlg, DWLP_USER, lParam);
        CTheme::SetThemeForDialog(dlg, CTheme::Instance().IsDarkTheme());
        ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
        RECT client{};
        GetClientRect(list, &client);
        RECT action{0, 0, 42, 0};
        MapDialogRect(dlg, &action);
        const wchar_t* headers[] = {L"Path", L"Pin", L"Review"};
        for (int i = 0; i < 3; ++i)
        {
            LVCOLUMN column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
            column.fmt = i ? LVCFMT_CENTER : LVCFMT_LEFT;
            column.cx = i ? action.right : client.right - 2 * action.right - GetSystemMetrics(SM_CXVSCROLL);
            column.pszText = const_cast<wchar_t*>(headers[i]);
            ListView_InsertColumn(list, i, &column);
        }
        SetWindowSubclass(list, RecentListProc, 1, 0);
        ListView_EnableGroupView(list, TRUE);
        for (int i = 1; i <= 2; ++i)
        {
            LVGROUP group{sizeof(LVGROUP)};
            group.mask = LVGF_HEADER | LVGF_GROUPID;
            group.iGroupId = i;
            group.pszHeader = const_cast<wchar_t*>(i == 1 ? L"Folders" : L"Files");
            ListView_InsertGroup(list, -1, &group);
        }
        state->Refresh(list, 0);
        SetFocus(list);
        return FALSE;
    }
    if (!state) return FALSE;
    if (message == WM_COMMAND)
    {
        if (LOWORD(wParam) == IDCANCEL) EndDialog(dlg, IDCANCEL);
        else if (LOWORD(wParam) == IDC_CLEAR_RECENT)
        {
            CMRU::Instance().Clear();
            state->Refresh(list, 0);
            SetFocus(list);
        }
        else if (LOWORD(wParam) == IDOK)
            state->Activate(dlg, list, ListView_GetNextItem(list, -1, LVNI_FOCUSED), 0);
        else return FALSE;
        return TRUE;
    }
    if (message == WM_NOTIFY)
    {
        auto* notification = reinterpret_cast<NMHDR*>(lParam);
        if (notification->hwndFrom != list) return FALSE;
        if (notification->code == LVN_GETEMPTYMARKUP)
        {
            auto* markup = reinterpret_cast<NMLVEMPTYMARKUP*>(lParam);
            auto text = LoadResourceWString(g_hRes, IDS_NO_RECENT_ITEMS);
            wcscpy_s(markup->szMarkup, text.c_str());
            markup->dwFlags = EMF_CENTERED;
            SetWindowLongPtrW(dlg, DWLP_MSGRESULT, TRUE);
            return TRUE;
        }
        if (notification->code == NM_CLICK)
        {
            auto* click = reinterpret_cast<NMITEMACTIVATE*>(lParam);
            LVHITTESTINFO hit{};
            hit.pt = click->ptAction;
            int row = ListView_SubItemHitTest(list, &hit);
            state->Activate(dlg, list, row, hit.iSubItem);
        }
        else if (notification->code == LVN_KEYDOWN)
        {
            auto key = reinterpret_cast<NMLVKEYDOWN*>(lParam)->wVKey;
            if (key == VK_SPACE || key == VK_DELETE)
                state->Activate(dlg, list, ListView_GetNextItem(list, -1, LVNI_FOCUSED), key == VK_SPACE ? 1 : 2);
        }
    }
    return FALSE;
}
}

bool CCmdMRU::Execute()
{
    RecentList state;
    if (DialogBoxParamW(GetModuleHandle(nullptr), MAKEINTRESOURCEW(IDD_OPEN_RECENT), GetHwnd(),
                        RecentDialog, reinterpret_cast<LPARAM>(&state)) != IDOK)
        return true;
    if (PathFileExists(state.openPath.c_str()))
        OpenFile(state.openPath.c_str(), OpenFlags::AddToMRU);
    else
        CMRU::Instance().RemovePath(state.openPath, true);
    return true;
}
