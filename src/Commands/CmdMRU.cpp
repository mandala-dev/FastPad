// Part of FastPad, derived from BowPad.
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
#include "OnOutOfScope.h"
#include "MRU.h"
#include "ResString.h"
#include "StringUtils.h"

bool CCmdMRU::Execute()
{
    const bool foldersOnly = m_command == cmdRecentFolder;
    const auto items = CMRU::Instance().RecentItems(foldersOnly);
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return false;
    OnOutOfScope(DestroyMenu(menu));

    const auto count = static_cast<UINT>(items.size());
    HMENU pins = count ? CreatePopupMenu() : nullptr;
    for (UINT i = 0; i < count; ++i)
    {
        const auto& item = items[i];
        if (i && item.folder != items[i - 1].folder)
        {
            AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
            if (pins)
                AppendMenu(pins, MF_SEPARATOR, 0, nullptr);
        }

        auto label = item.path;
        if (item.folder && !label.ends_with(L'\\'))
            label += L'\\';
        SearchReplace(label, L"&", L"&&");
        AppendMenu(menu, MF_STRING, i + 1, label.c_str());
        if (pins)
            AppendMenu(pins, MF_STRING | (item.pinned ? MF_CHECKED : MF_UNCHECKED), count + i + 1, label.c_str());
    }
    const auto menuText = [](UINT id) {
        auto label = LoadResourceWString(g_hRes, id);
        return label.empty() ? LoadResourceWString(GetModuleHandle(nullptr), id) : label;
    };
    if (pins)
    {
        AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
        if (!AppendMenu(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(pins), menuText(IDS_RECENT_PIN).c_str()))
            DestroyMenu(pins);
    }
    if (!count)
        AppendMenu(menu, MF_STRING | MF_GRAYED, 0, menuText(foldersOnly ? IDS_NO_RECENT_FOLDERS : IDS_NO_RECENT_ITEMS).c_str());

    POINT point{};
    GetCursorPos(&point);
    RECT bounds{};
    GetWindowRect(GetHwnd(), &bounds);
    if (!PtInRect(&bounds, point))
    {
        point = {};
        ClientToScreen(GetHwnd(), &point);
    }
    const auto selection = static_cast<UINT>(TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                                              point.x, point.y, GetHwnd(), nullptr));
    if (!selection)
        return true;
    if (selection > count)
    {
        const auto& item = items[selection - count - 1];
        CMRU::Instance().PinPath(item.path, !item.pinned);
    }
    else
    {
        const auto& path = items[selection - 1].path;
        if (PathFileExists(path.c_str()))
            OpenFile(path.c_str(), OpenFlags::AddToMRU);
        else
            CMRU::Instance().RemovePath(path, true);
    }
    return true;
}
