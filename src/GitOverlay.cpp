#include "stdafx.h"
#include "GitOverlay.h"
#include "GitStatus.h"
#include "UnicodeUtils.h"
#include <algorithm>
#include <cctype>
#include <string_view>
#include <span>
#include <unordered_map>

namespace
{
using Tokens = std::vector<std::string_view>;
struct Edit
{
    int oldStart, oldEnd, newStart, newEnd;
};

// Myers shortest edit path. Trim unchanged ends before allocating the trace.
// Bound trace memory for wholesale rewrites; the remaining block is one replacement.
std::vector<Edit> Changes(std::span<const std::string_view> a, std::span<const std::string_view> b, int splits = 0)
{
    int start = 0, endA = static_cast<int>(a.size()), endB = static_cast<int>(b.size());
    while (start < endA && start < endB && a[start] == b[start])
        ++start;
    while (endA > start && endB > start && a[endA - 1] == b[endB - 1])
    {
        --endA;
        --endB;
    }
    const int n = endA - start, m = endB - start;
    if (!n && !m)
        return {};
    if (!n || !m)
        return {{start, endA, start, endB}};

    const int                     limit = (std::min)(n + m, 1024);
    std::vector<int>              frontier(2 * limit + 3);
    const int                     zero = limit + 1;
    std::vector<std::vector<int>> trace;
    for (int d = 0; d <= limit; ++d)
    {
        for (int k = -d; k <= d; k += 2)
        {
            int x = (k == -d || (k != d && frontier[zero + k - 1] < frontier[zero + k + 1]))
                        ? frontier[zero + k + 1]
                        : frontier[zero + k - 1] + 1;
            int y = x - k;
            while (x < n && y < m && a[start + x] == b[start + y])
            {
                ++x;
                ++y;
            }
            frontier[zero + k] = x;
            if (x < n || y < m)
                continue;

            std::vector<Edit> edits;
            for (int depth = d; depth > 0; --depth)
            {
                const auto& prev     = trace[depth - 1];
                const int   diag     = x - y;
                const bool  insert   = diag == -depth || (diag != depth && prev[zero + diag - 1] < prev[zero + diag + 1]);
                const int   prevDiag = diag + (insert ? 1 : -1);
                const int   px = prev[zero + prevDiag], py = px - prevDiag;
                Edit        edit{start + px, start + px + !insert, start + py, start + py + insert};
                if (!edits.empty() && edit.oldEnd == edits.back().oldStart && edit.newEnd == edits.back().newStart)
                {
                    edits.back().oldStart = edit.oldStart;
                    edits.back().newStart = edit.newStart;
                }
                else
                    edits.push_back(edit);
                x = px;
                y = py;
            }
            std::reverse(edits.begin(), edits.end());
            return edits;
        }
        trace.push_back(frontier);
    }
    // Split a large diff at a shared token near both midpoints. This keeps
    // unchanged islands visible even in a file with thousands of edits.
    trace.clear();
    if (splits < 16)
    {
        std::unordered_map<std::string_view, int> nearMiddle;
        const int                                 midA = start + n / 2, midB = start + m / 2;
        for (int i = start; i < endB; ++i)
        {
            auto [it, fresh] = nearMiddle.emplace(b[i], i);
            if (!fresh && std::abs(i - midB) < std::abs(it->second - midB))
                it->second = i;
        }
        int     anchorA = -1, anchorB = -1;
        int64_t best = INT64_MAX;
        for (int i = start; i < endA; ++i)
        {
            auto it = nearMiddle.find(a[i]);
            if (it == nearMiddle.end())
                continue;
            const int64_t cost = int64_t(std::abs(i - midA)) * m + int64_t(std::abs(it->second - midB)) * n;
            if (cost < best)
            {
                best    = cost;
                anchorA = i;
                anchorB = it->second;
            }
        }
        if (anchorA >= 0)
        {
            auto result = Changes(a.first(anchorA), b.first(anchorB), splits + 1);
            auto tail   = Changes(a.subspan(anchorA + 1), b.subspan(anchorB + 1), splits + 1);
            for (auto edit : tail)
            {
                edit.oldStart += anchorA + 1;
                edit.oldEnd += anchorA + 1;
                edit.newStart += anchorB + 1;
                edit.newEnd += anchorB + 1;
                result.push_back(edit);
            }
            return result;
        }
    }
    return {{start, endA, start, endB}};
}

Tokens Lines(const std::string& text)
{
    Tokens                 lines;
    const std::string_view view(text);
    for (size_t pos = 0; pos < view.size();)
    {
        auto end = view.find('\n', pos);
        end      = end == view.npos ? view.size() : end + 1;
        lines.push_back(view.substr(pos, end - pos));
        pos = end;
    }
    return lines;
}

Tokens Words(std::string_view line)
{
    if (line.ends_with('\n'))
        line.remove_suffix(1);
    Tokens tokens;
    auto   group = [](unsigned char c) {
        if (c >= 128 || std::isalnum(c) || c == '_')
            return 1;
        if (std::isspace(c))
            return 2;
        return 0;
    };
    for (size_t pos = 0; pos < line.size();)
    {
        auto       end  = pos + 1;
        const auto kind = group(line[pos]);
        while (kind && end < line.size() && group(line[end]) == kind)
            ++end;
        tokens.push_back(line.substr(pos, end - pos));
        pos = end;
    }
    return tokens;
}

std::string Normalize(const std::string& text, std::vector<int>* offsets = nullptr)
{
    std::string result;
    result.reserve(text.size());
    if (offsets)
        offsets->push_back(0);
    for (size_t i = 0; i < text.size(); ++i)
    {
        char c = text[i];
        if (c == '\r')
        {
            if (i + 1 < text.size() && text[i + 1] == '\n')
                ++i;
            c = '\n';
        }
        result += c;
        if (offsets && c == '\n')
            offsets->push_back(static_cast<int>(i + 1));
    }
    return result;
}

bool Decode(std::string& bytes, int encoding)
{
    std::string_view raw(bytes);
    if (raw.starts_with("\xef\xbb\xbf"))
    {
        bytes.erase(0, 3);
        return true;
    }
    const BYTE* data = reinterpret_cast<const BYTE*>(raw.data());
    int         skip = 0;
    if (raw.starts_with(std::string_view("\xff\xfe\0\0", 4)))
    {
        encoding = 12000;
        skip     = 4;
    }
    else if (raw.starts_with(std::string_view("\0\0\xfe\xff", 4)))
    {
        encoding = 12001;
        skip     = 4;
    }
    else if (raw.starts_with("\xff\xfe"))
    {
        encoding = 1200;
        skip     = 2;
    }
    else if (raw.starts_with("\xfe\xff"))
    {
        encoding = 1201;
        skip     = 2;
    }
    std::wstring wide;
    if (encoding == 1200 || encoding == 1201 || encoding == 12000 || encoding == 12001)
    {
        const int width = encoding >= 12000 ? 4 : 2;
        if ((raw.size() - skip) % width)
            return false;
        for (size_t i = skip; i < raw.size(); i += width)
        {
            uint32_t cp = 0;
            for (int j = 0; j < width; ++j)
                cp = (cp << 8) | data[i + ((encoding == 1201 || encoding == 12001) ? j : width - 1 - j)];
            if (cp > 0x10ffff)
                return false;
            if (cp > 0xffff)
            {
                cp -= 0x10000;
                wide += static_cast<wchar_t>(0xd800 + (cp >> 10));
                cp = 0xdc00 + (cp & 1023);
            }
            wide += static_cast<wchar_t>(cp);
        }
    }
    else
    {
        if (encoding == CP_UTF8 || encoding == -1 || bytes.empty())
            return true;
        const auto size = static_cast<int>(bytes.size());
        int        len  = MultiByteToWideChar(encoding, 0, bytes.data(), size, nullptr, 0);
        if (!len)
            return false;
        wide.resize(len);
        MultiByteToWideChar(encoding, 0, bytes.data(), size, wide.data(), len);
    }
    bytes = CUnicodeUtils::StdGetUTF8(wide, false);
    return true;
}
} // namespace

GitOverlay CompareGitBuffer(const std::wstring& path, int encoding, const std::string& buffer,
                            const std::shared_ptr<const std::string>& cached, bool refresh,
                            const std::atomic_bool& stopping)
{
    GitOverlay result{cached, {}};
    if (refresh)
    {
        result.baseline.reset();
        std::string raw;
        if (ReadGitBlob(path, raw, stopping) && Decode(raw, encoding) && raw.find('\0') == raw.npos)
            result.baseline = std::make_shared<const std::string>(Normalize(raw));
    }
    if (!result.baseline || stopping || buffer.find('\0') != buffer.npos)
        return result;

    std::vector<int> offsets;
    const auto       current = Normalize(buffer, &offsets);
    if (current == *result.baseline)
        return result;
    const auto oldLines = Lines(*result.baseline), newLines = Lines(current);
    for (auto edit : Changes(oldLines, newLines))
    {
        if (stopping)
            break;
        const int removed = edit.oldEnd - edit.oldStart, inserted = edit.newEnd - edit.newStart;
        const int paired = (std::min)(removed, inserted);
        GitHunk   hunk{(std::min)(edit.newStart, static_cast<int>(offsets.size()) - 1), paired, inserted - paired, {}};
        for (int i = 0; i < paired; ++i)
        {
            const auto line     = newLines[edit.newStart + i];
            auto       oldWords = Words(oldLines[edit.oldStart + i]), newWords = Words(line);
            for (auto span : Changes(oldWords, newWords))
            {
                if (span.newStart == span.newEnd)
                    continue;
                const auto first = newWords[span.newStart], last = newWords[span.newEnd - 1];
                hunk.spans.push_back({offsets[edit.newStart + i] + static_cast<int>(first.data() - line.data()),
                                      static_cast<int>(last.data() + last.size() - first.data())});
            }
        }
        if (removed > paired)
        {
            hunk.deletionLine = (std::min)(edit.newEnd, static_cast<int>(offsets.size()) - 1);
            for (int i = edit.oldStart + paired; i < edit.oldEnd; ++i)
                hunk.deleted.append(oldLines[i]);
        }
        result.hunks.push_back(std::move(hunk));
    }
    return result;
}
