// Part of RevPad, derived from BowPad.
//
// Copyright (C) 2013-2017, 2021-2022 - Stefan Kueng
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
#include "MRU.h"
#include "AppUtils.h"
#include "PathUtils.h"
#include "UnicodeUtils.h"

#include <fstream>
#include <algorithm>

// Multiple RevPad windows may update the same portable or installed history.
class RecentHistoryLock
{
public:
    RecentHistoryLock()
    {
        if (m_mutex)
        {
            const auto result = WaitForSingleObject(m_mutex, INFINITE);
            m_locked = result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
        }
    }
    ~RecentHistoryLock()
    {
        if (m_locked)
            ReleaseMutex(m_mutex);
        if (m_mutex)
            CloseHandle(m_mutex);
    }
    explicit operator bool() const { return m_locked; }
    RecentHistoryLock(const RecentHistoryLock&) = delete;
    RecentHistoryLock& operator=(const RecentHistoryLock&) = delete;

private:
    HANDLE m_mutex = CreateMutexW(nullptr, FALSE, L"Local\\MandalaDev.RevPad.RecentHistory");
    bool m_locked = false;
};

static size_t RecentLimit()
{
    return static_cast<size_t>(std::clamp<int64_t>(CIniSettings::Instance().GetInt64(L"Defaults", L"MRUSize", 20), 0, 20));
}

CMRU::CMRU()
    : m_bLoaded(false)
{
}

CMRU::~CMRU()
{
}

CMRU& CMRU::Instance()
{
    static CMRU instance;
    return instance;
}

std::vector<MRUItem> CMRU::RecentItems()
{
    RecentHistoryLock lock;
    if (lock)
        ReadHistory(!m_bLoaded);

    std::vector<MRUItem> items(m_mruVec.rbegin(), m_mruVec.rend());

    groupRecentItems(items);
    return items;
}

void CMRU::AddPath(const std::wstring& path)
{
    RecentHistoryLock lock;
    if (!lock || !ReadHistory(!m_bLoaded))
        return;

    const bool folder = PathIsDirectoryW(path.c_str()) != FALSE;
    bool pinned = false;

    // Erase the first MRU item that might already exist
    // with the same path (case insensitive)
    // Remember if it was pinned if it was found.
    for (auto it = m_mruVec.begin(); it != m_mruVec.end(); ++it)
    {
        if (CPathUtils::PathCompare(path, it->path) == 0)
        {
            pinned = it->pinned;
            m_mruVec.erase(it);
            break;
        }
    }
    const auto sameKind = [folder](const MRUItem& item) { return item.folder == folder; };
    if (static_cast<size_t>(std::count_if(m_mruVec.begin(), m_mruVec.end(), sameKind)) >= RecentLimit())
    {
        auto oldest = std::find_if(m_mruVec.begin(), m_mruVec.end(), [&](const MRUItem& item) {
            return sameKind(item) && !item.pinned;
        });
        if (oldest == m_mruVec.end())
            return;
        m_mruVec.erase(oldest);
    }
    m_mruVec.push_back({path, pinned, folder});
    Save();
}

void CMRU::Clear()
{
    RecentHistoryLock lock;
    if (!lock) return;
    m_mruVec.clear();
    Save();
}

void CMRU::RemovePath(const std::wstring& path, bool removeEvenIfPinned)
{
    RecentHistoryLock lock;
    if (!lock || !ReadHistory(!m_bLoaded))
        return;

    for (auto it = m_mruVec.begin(); it != m_mruVec.end(); ++it)
    {
        if (CPathUtils::PathCompare(path, it->path) == 0)
        {
            if (removeEvenIfPinned || !it->pinned)
            {
                m_mruVec.erase(it);
                Save();
            }
            return;
        }
    }
}

std::wstring CMRU::GetMRUFilename()
{
    std::wstring path = CAppUtils::GetDataPath();
    path              = CPathUtils::Append(path, L"mru");
    return path;
}

void CMRU::Load()
{
    if (m_bLoaded)
        return;
    RecentHistoryLock lock;
    if (lock)
        ReadHistory(true);
}

bool CMRU::ReadHistory(bool pruneMissing)
{
    const auto filename = GetMRUFilename();
    std::ifstream file(filename);
    if (!file)
    {
        if (GetFileAttributesW(filename.c_str()) != INVALID_FILE_ATTRIBUTES || GetLastError() != ERROR_FILE_NOT_FOUND)
            return false;
        m_mruVec.clear();
        m_bLoaded = true;
        return true;
    }
    std::vector<MRUItem> items;
    bool changed = false;
    std::wstring lastFolder;
    std::string line;
    while (std::getline(file, line))
    {
        const auto separator = line.find('*');
        const bool typed = separator == 2 && (line[1] == 'D' || line[1] == 'F');
        if ((!typed && separator != 1) || separator + 1 == line.size())
        {
            changed = true;
            continue;
        }
        auto path = CUnicodeUtils::StdGetUnicode(line.substr(separator + 1));
        const DWORD attributes = (pruneMissing || !typed) ? GetFileAttributesW(path.c_str()) : INVALID_FILE_ATTRIBUTES;
        if ((typed && line[1] == 'D') || (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY)))
            lastFolder = path;
        if (pruneMissing && attributes == INVALID_FILE_ATTRIBUTES)
        {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND || error == ERROR_INVALID_NAME)
            {
                changed = true;
                continue;
            }
        }
        const bool folder = attributes != INVALID_FILE_ATTRIBUTES ? (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 : typed && line[1] == 'D';
        changed |= !typed || folder != (line[1] == 'D');
        items.push_back({std::move(path), line.front() == '1', folder});
    }
    const bool readComplete = file.eof() && !file.bad();
    file.close();
    if (!readComplete)
        return false;
    if (!lastFolder.empty() && !CIniSettings::Instance().GetString(L"Workspace", L"LastFolder", nullptr))
        CIniSettings::Instance().SetString(L"Workspace", L"LastFolder", lastFolder.c_str());
    m_mruVec = std::move(items);
    m_bLoaded = true;
    for (bool folder : {true, false})
    {
        const auto sameKind = [folder](const MRUItem& item) { return item.folder == folder; };
        auto count = std::count_if(m_mruVec.begin(), m_mruVec.end(), sameKind);
        while (count > static_cast<ptrdiff_t>(RecentLimit()))
        {
            auto oldest = std::find_if(m_mruVec.begin(), m_mruVec.end(), [&](const MRUItem& item) {
                return sameKind(item) && !item.pinned;
            });
            if (oldest == m_mruVec.end())
                oldest = std::find_if(m_mruVec.begin(), m_mruVec.end(), sameKind);
            m_mruVec.erase(oldest);
            --count;
            changed = true;
        }
    }
    if (changed)
        Save();
    return true;
}

void CMRU::Save() const
{
    std::wstring path = GetMRUFilename();

    try
    {
        std::ofstream file;
        const auto pending = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        file.open(pending);
        if (!file.good())
            return;

        for (const auto& mru : m_mruVec)
            file << (mru.pinned ? "1" : "0") << (mru.folder ? "D*" : "F*") << CUnicodeUtils::StdGetUTF8(mru.path) << std::endl;

        file.close();
        if (!file || !MoveFileExW(pending.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            DeleteFileW(pending.c_str());
    }
    catch (std::ios_base::failure&)
    {
        return;
    }
    catch (std::runtime_error&)
    {
        return;
    }
}

void CMRU::PinPath(const std::wstring& path, bool bPin)
{
    RecentHistoryLock lock;
    if (!lock || !ReadHistory(!m_bLoaded))
        return;

    for (auto& mru : m_mruVec) // Intentionally mutable.
    {
        if (CPathUtils::PathCompare(mru.path, path) == 0)
        {
            // Technically paths are case insensitive on the file system
            // so updating the path might is kind of updating it to itself but
            // do it anyway so it reflects the actual case used even
            // if it refers to the same file.
            bool wasPinned = mru.pinned;
            mru.path       = path;
            mru.pinned     = bPin; // Container update.
            if (wasPinned != bPin)
                Save();
            break; // Assume there is only one path with the same name here.
        }
    }
}
