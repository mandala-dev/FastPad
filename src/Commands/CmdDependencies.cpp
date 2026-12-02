#include "stdafx.h"
#include "CmdDependencies.h"
#include "MainWindow.h"
#include "Theme.h"
#include <uxtheme.h>
#include "IniSettings.h"
#include "UnicodeUtils.h"
#include "resource.h"
#include <atomic>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <sstream>

namespace
{
namespace fs           = std::filesystem;
using Names            = std::map<std::wstring, std::wstring>;
using Buffers          = std::map<std::wstring, std::string>;
using Links            = std::map<std::wstring, std::set<std::wstring>>;
constexpr int boxWidth = 250, boxHeight = 62, columnStep = 340, rowStep = 80;

std::wstring  Key(const fs::path& path)
{
    auto name = path.lexically_normal().generic_wstring();
    CharLowerBuffW(name.data(), static_cast<DWORD>(name.size()));
    return name;
}

bool Source(const fs::path& path)
{
    static const std::set<std::wstring> extensions = {
        L".c", L".cc", L".cpp", L".cxx", L".h", L".hh", L".hpp", L".hxx", L".inl",
        L".inc", L".ipp", L".tpp", L".ixx", L".cppm", L".m", L".mm", L".rc"};
    return extensions.contains(Key(path.extension()));
}

struct Include
{
    std::wstring name;
    bool         local;
};

// Strip comments before recognizing directives. Preserve quoted paths and join continued lines.
void ReadIncludes(std::istream& input, const std::atomic_bool& stop, const auto& visit)
{
    bool        block = false;
    std::string line, part;
    while (!stop && std::getline(input, part))
    {
        if (!part.empty() && part.back() == '\r')
            part.pop_back();
        line += part;
        if (!line.empty() && line.back() == '\\')
        {
            line.pop_back();
            continue;
        }
        std::string clean;
        char        quote = 0;
        for (size_t i = 0; i < line.size(); ++i)
        {
            char ch = line[i], next = i + 1 < line.size() ? line[i + 1] : 0;
            if (block)
            {
                if (ch == '*' && next == '/')
                {
                    block = false;
                    ++i;
                }
            }
            else if (quote)
            {
                clean += ch;
                if (ch == '\\' && next)
                    clean += line[++i];
                else if (ch == quote)
                    quote = 0;
            }
            else if (ch == '/' && next == '/')
                break;
            else if (ch == '/' && next == '*')
            {
                block = true;
                clean += ' ';
                ++i;
            }
            else
            {
                if (ch == '"' || ch == '\'')
                    quote = ch;
                clean += ch;
            }
        }
        line.clear();
        std::string_view text(clean);
        if (text.starts_with("\xef\xbb\xbf"))
            text.remove_prefix(3);
        auto trim = [&] { text.remove_prefix((std::min)(text.size(), text.find_first_not_of(" \t\f\v"))); };
        trim();
        if (!text.starts_with('#'))
            continue;
        text.remove_prefix(1);
        trim();
        if (!text.starts_with("include"))
            continue;
        text.remove_prefix(7);
        trim();
        bool local = text.starts_with('"');
        if (!local && !text.starts_with('<'))
            continue;
        auto end = text.find(local ? '"' : '>', 1);
        if (end != text.npos && end > 1)
            visit(Include{CUnicodeUtils::StdGetUnicode(std::string(text.substr(1, end - 1))), local});
    }
}

struct Node
{
    std::wstring name, path;
    int          x, y;
};
struct Graph
{
    std::vector<Node>                      nodes;
    std::vector<std::pair<size_t, size_t>> edges;
    bool                                   incomplete = false;
};

Graph Scan(const fs::path& root, const fs::path& active, const Buffers& edits, const std::atomic_bool& stop)
{
    Graph                                             graph;
    Names                                             files, labels;
    std::map<std::wstring, std::vector<std::wstring>> byName;
    std::deque<std::wstring>                          queue;
    std::set<std::wstring>                            scheduled;
    auto                                              schedule = [&](const std::wstring& key) { if (scheduled.insert(key).second) queue.push_back(key); };
    auto                                              add      = [&](const fs::path& path) {
        auto key = Key(path.lexically_relative(root));
        if (files.emplace(key, path.wstring()).second)
        {
            labels[key] = path.lexically_relative(root).generic_wstring();
            byName[Key(path.filename())].push_back(key);
            if (Source(path))
                schedule(key);
        }
        return key;
    };
    auto center = add(active);
    schedule(center);
    std::error_code                  ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    while (!stop && it != end)
    {
        const auto path = it->path();
        if (it->is_directory(ec))
        {
            auto       name = Key(path.filename());
            const auto attr = GetFileAttributesW(path.c_str());
            if (name == L".git" || name == L".svn" || name == L".vs" || (attr & FILE_ATTRIBUTE_REPARSE_POINT))
                it.disable_recursion_pending();
        }
        else if (it->is_regular_file(ec))
            add(path);
        it.increment(ec);
        if (ec)
            graph.incomplete = true;
    }
    Links out, in;
    while (!stop && !queue.empty())
    {
        auto key = queue.front();
        queue.pop_front();
        auto link = [&](const Include& include) {
            fs::path     token(include.name);
            auto         suffix = Key(token);
            std::wstring target;
            if (include.local)
            {
                auto adjacent = Key(fs::path(key).parent_path() / token);
                if (files.contains(adjacent))
                    target = adjacent;
            }
            if (target.empty())
            {
                auto candidates = byName.find(Key(token.filename()));
                if (candidates != byName.end())
                    for (const auto& candidate : candidates->second)
                        if (candidate == suffix || candidate.ends_with(L"/" + suffix))
                        {
                            if (!target.empty())
                            {
                                target.clear();
                                break;
                            }
                            target = candidate;
                        }
            }
            if (target.empty())
            {
                auto spelling  = include.local ? L"\"" + include.name + L"\"" : L"<" + include.name + L">";
                target         = L":" + spelling;
                labels[target] = spelling;
            }
            else
                schedule(target);
            out[key].insert(target);
            in[target].insert(key);
        };
        auto edited = edits.find(Key(fs::path(files.at(key))));
        if (edited != edits.end())
        {
            std::istringstream input(edited->second);
            ReadIncludes(input, stop, link);
        }
        else
        {
            std::ifstream input(fs::path(files.at(key)), std::ios::binary);
            if (input)
                ReadIncludes(input, stop, link);
            else
                graph.incomplete = true;
        }
    }
    if (stop)
        return {};
    std::map<std::wstring, int> levels{{center, 0}};
    auto                        traverse = [&](const Links& links, int sign) {
        std::deque<std::pair<std::wstring, int>> pending{{center, 0}};
        std::set<std::wstring>                   seen{center};
        while (!stop && !pending.empty())
        {
            auto [key, depth] = pending.front();
            pending.pop_front();
            auto next = links.find(key);
            if (next == links.end())
                continue;
            for (const auto& child : next->second)
                if (seen.insert(child).second)
                {
                    levels.try_emplace(child, sign * (depth + 1));
                    pending.emplace_back(child, depth + 1);
                }
        }
    };
    traverse(in, -1);
    traverse(out, 1);
    std::map<std::wstring, size_t> indices;
    for (const auto& [key, level] : levels)
    {
        indices[key] = graph.nodes.size();
        auto file    = files.find(key);
        graph.nodes.push_back({labels.at(key), file == files.end() ? L"" : file->second,
                               level * columnStep, 0});
    }
    for (const auto& [from, targets] : out)
        if (indices.contains(from))
            for (const auto& to : targets)
                if (indices.contains(to))
                    graph.edges.emplace_back(indices.at(from), indices.at(to));
    return graph;
}

struct Overlay
{
    std::atomic_bool   stop{false};
    std::future<Graph> worker;
    Graph              graph;
    std::wstring       chosen, error, hover;
    POINT              pan{}, down{}, previous{};
    double             zoom     = 1;
    bool               dragging = false, moved = false;
    bool               dark = CTheme::Instance().IsDarkTheme() && !CTheme::Instance().IsHighContrastMode();

    bool showUnresolved = CIniSettings::Instance().GetInt64(L"Review", L"ShowUnresolvedIncludes", 0) != 0;
    int visibleNodes = 0;
    int checkboxHeight = 0;

    void Layout()
    {
        std::map<int, int> rows;
        visibleNodes = 0;
        for (auto& node : graph.nodes)
        {
            node.y = -1;
            if (showUnresolved || !node.path.empty())
            {
                node.y = rows[node.x]++ * rowStep;
                ++visibleNodes;
            }
        }
        hover.clear();
    }

    RECT               Card(HWND dlg) const
    {
        RECT r{};
        GetClientRect(dlg, &r);
        InflateRect(&r, -(std::min)(24L, r.right / 16), -(std::min)(24L, r.bottom / 16));
        return r;
    }
    RECT Area(HWND dlg) const
    {
        auto r = Card(dlg);
        r.top += 48 + checkboxHeight;
        r.bottom -= 32;
        return r;
    }
    RECT Box(const Node& n, RECT area) const
    {
        LONG x = (area.left + area.right) / 2 + pan.x + static_cast<LONG>((n.x - boxWidth / 2) * zoom);
        LONG y = area.top + 12 + pan.y + static_cast<LONG>(n.y * zoom);
        return {x, y, x + static_cast<LONG>(boxWidth * zoom), y + static_cast<LONG>(boxHeight * zoom)};
    }
    const Node* Hit(HWND dlg, POINT p) const
    {
        auto area = Area(dlg);
        if (!PtInRect(&area, p))
            return nullptr;
        for (const auto& n : graph.nodes)
        {
            if (n.y < 0) continue;
            auto box = Box(n, area);
            if (PtInRect(&box, p))
                return &n;
        }
        return nullptr;
    }
    void Draw(HWND dlg, HDC dc, const RECT& dirty) const
    {
        RECT client{};
        GetClientRect(dlg, &client);
        auto     card = Card(dlg), area = Area(dlg);
        COLORREF bg   = dark ? RGB(28, 32, 35) : GetSysColor(COLOR_WINDOW);
        COLORREF fg   = dark ? RGB(232, 237, 239) : GetSysColor(COLOR_WINDOWTEXT);
        COLORREF wire = dark ? RGB(149, 173, 187) : GetSysColor(COLOR_WINDOWTEXT);
        auto     fill = [&](RECT r, COLORREF c) { SetDCBrushColor(dc,c); FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH))); };
        fill(client, dark ? RGB(12, 14, 16) : GetSysColor(COLOR_3DSHADOW));
        fill(card, bg);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, fg);
        auto font = reinterpret_cast<HFONT>(SendMessage(dlg, WM_GETFONT, 0, 0));
        SelectObject(dc, font);
        RECT title = card;
        title.left += 14;
        title.bottom = area.top - checkboxHeight;
        DrawTextW(dc, L"File dependencies     |     Included by   \u2192   Active file   \u2192   Includes", -1, &title, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        RECT footer = card;
        footer.left += 14;
        footer.top = area.bottom;
        auto hint  = hover.empty() ? L"Literal includes   |   Drag to pan   |   Ctrl+wheel to zoom   |   Esc to close" : hover.c_str();
        DrawTextW(dc, hint, -1, &footer, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        RECT damagedGraph{};
        if (!IntersectRect(&damagedGraph, &area, &dirty))
            return;
        int saved = SaveDC(dc);
        IntersectClipRect(dc, area.left, area.top, area.right, area.bottom);
        if (worker.valid() || !error.empty())
        {
            DrawTextW(dc, error.empty() ? L"Scanning workspace includes..." : error.c_str(), -1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            RestoreDC(dc, saved);
            return;
        }
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCPenColor(dc, wire);
        for (auto [from, to] : graph.edges)
        {
            if (graph.nodes[from].y < 0 || graph.nodes[to].y < 0) continue;
            auto a = Box(graph.nodes[from], area), b = Box(graph.nodes[to], area);
            int  y = (a.top + a.bottom) / 2, z = (b.top + b.bottom) / 2;
            MoveToEx(dc, a.right, y, nullptr);
            if (a.right < b.left)
            {
                int mid = (a.right + b.left) / 2;
                LineTo(dc, mid, y);
                LineTo(dc, mid, z);
            }
            else
            {
                LineTo(dc, a.right + 8, y);
                LineTo(dc, a.right + 8, a.bottom + 5);
                LineTo(dc, b.left - 8, a.bottom + 5);
                LineTo(dc, b.left - 8, z);
            }
            LineTo(dc, b.left, z);
            LineTo(dc, b.left - 5, z - 4);
            MoveToEx(dc, b.left, z, nullptr);
            LineTo(dc, b.left - 5, z + 4);
        }
        LOGFONTW lf{};
        GetObjectW(font, sizeof(lf), &lf);
        lf.lfHeight  = static_cast<LONG>(lf.lfHeight * zoom);
        HFONT scaled = CreateFontIndirectW(&lf);
        if (scaled)
            SelectObject(dc, scaled);
        for (const auto& node : graph.nodes)
        {
            if (node.y < 0) continue;
            auto r = Box(node, area);
            RECT visible{};
            if (!IntersectRect(&visible, &area, &r))
                continue;
            bool center = node.x == 0;
            fill(r, center ? GetSysColor(COLOR_HIGHLIGHT) : bg);
            SetDCBrushColor(dc, wire);
            FrameRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            SetTextColor(dc, center ? GetSysColor(COLOR_HIGHLIGHTTEXT) : fg);
            InflateRect(&r, -5, -3);
            RECT           measure = r;
            constexpr UINT flags   = DT_CENTER | DT_WORDBREAK | DT_NOPREFIX;
            DrawTextW(dc, node.name.c_str(), -1, &measure, flags | DT_CALCRECT);
            r.top += (std::max)(0L, (r.bottom - r.top - (measure.bottom - measure.top)) / 2);
            DrawTextW(dc, node.name.c_str(), -1, &r, flags | DT_END_ELLIPSIS);
        }
        if (visibleNodes == 1 || graph.incomplete)
        {
            RECT note = area;
            note.top += static_cast<LONG>(boxHeight * zoom) + 22 + pan.y;
            DrawTextW(dc, graph.incomplete ? L"Some files could not be scanned." : (showUnresolved ? L"No literal include relationships found." : L"No resolved workspace dependencies."), -1, &note, DT_CENTER | DT_SINGLELINE);
        }
        RestoreDC(dc, saved);
        if (scaled)
            DeleteObject(scaled);
    }
};

INT_PTR CALLBACK DiagramProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    auto* s = reinterpret_cast<Overlay*>(GetWindowLongPtrW(dlg, DWLP_USER));
    if (msg == WM_INITDIALOG)
    {
        s = reinterpret_cast<Overlay*>(lp);
        SetWindowLongPtrW(dlg, DWLP_USER, lp);
        HWND owner = GetParent(dlg);
        RECT r{};
        GetClientRect(owner, &r);
        MapWindowPoints(owner, nullptr, reinterpret_cast<POINT*>(&r), 2);
        SetWindowPos(dlg, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
        auto card = s->Card(dlg);
        HWND checkbox = GetDlgItem(dlg, IDC_UNRESOLVED_INCLUDES);
        RECT bounds{};
        GetWindowRect(checkbox, &bounds);
        s->checkboxHeight = bounds.bottom - bounds.top;
        SetWindowPos(checkbox, nullptr, card.left + 14, card.top + 44, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        CheckDlgButton(dlg, IDC_UNRESOLVED_INCLUDES, s->showUnresolved ? BST_CHECKED : BST_UNCHECKED);
        CTheme::SetThemeForDialog(dlg, s->dark);
        SetTimer(dlg, 1, 80, nullptr);
        return TRUE;
    }
    if (!s)
        return FALSE;
    POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    switch (msg)
    {
        case WM_TIMER:
            if (s->worker.valid() && s->worker.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            {
                KillTimer(dlg, 1);
                try
                {
                    s->graph = s->worker.get();
                    s->Layout();
                }
                catch (const std::exception&)
                {
                    s->error = L"Could not read the workspace includes.";
                }
                InvalidateRect(dlg, nullptr, FALSE);
            }
            return TRUE;
        case WM_ERASEBKGND:
            return TRUE;
        case WM_PAINT:
        {
            PAINTSTRUCT ps{};
            auto        dc = BeginPaint(dlg, &ps);
            HDC bufferDC = nullptr;
            auto buffer = BeginBufferedPaint(dc, &ps.rcPaint, BPBF_TOPDOWNDIB, nullptr, &bufferDC);
            s->Draw(dlg, buffer ? bufferDC : dc, ps.rcPaint);
            if (buffer)
                EndBufferedPaint(buffer, TRUE);
            EndPaint(dlg, &ps);
            return TRUE;
        }
        case WM_LBUTTONDOWN:
        {
            auto card = s->Card(dlg);
            if (!PtInRect(&card, p))
            {
                EndDialog(dlg, IDCANCEL);
                return TRUE;
            }
            s->dragging = true;
            s->moved    = false;
            s->down = s->previous = p;
            SetCapture(dlg);
            return TRUE;
        }
        case WM_MOUSEMOVE:
        {
            if (s->dragging)
            {
                if (abs(p.x - s->down.x) + abs(p.y - s->down.y) > 4)
                    s->moved = true;
                if (s->moved)
                {
                    s->pan.x += p.x - s->previous.x;
                    s->pan.y += p.y - s->previous.y;
                    s->previous = p;
                }
            }
            auto node = s->Hit(dlg, p);
            auto text = node ? (node->path.empty() ? L"Unresolved include: " + node->name : node->name) : std::wstring();
            if (s->moved && s->dragging)
            {
                auto area = s->Area(dlg);
                InvalidateRect(dlg, &area, FALSE);
            }
            if (s->hover != text)
            {
                s->hover = std::move(text);
                auto footer = s->Card(dlg);
                footer.top = s->Area(dlg).bottom;
                InvalidateRect(dlg, &footer, FALSE);
            }
            SetCursor(LoadCursor(nullptr, node && !node->path.empty() ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        case WM_LBUTTONUP:
            if (s->dragging)
            {
                s->dragging = false;
                ReleaseCapture();
                auto node = s->Hit(dlg, p);
                if (!s->moved && node && !node->path.empty())
                {
                    s->chosen = node->path;
                    EndDialog(dlg, IDOK);
                }
            }
            return TRUE;
        case WM_CAPTURECHANGED:
            s->dragging = false;
            return TRUE;
        case WM_MOUSEWHEEL:
        {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL)
                s->zoom = std::clamp(s->zoom * (delta > 0 ? 1.2 : 1 / 1.2), 0.35, 2.0);
            else if (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT)
                s->pan.x += delta / 2;
            else
                s->pan.y += delta / 2;
            InvalidateRect(dlg, nullptr, FALSE);
            return TRUE;
        }
        case WM_ACTIVATE:
            if (LOWORD(wp) != WA_INACTIVE || !IsWindowVisible(dlg))
                return FALSE;
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        case WM_CLOSE:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        case WM_COMMAND:
            if (LOWORD(wp) == IDC_UNRESOLVED_INCLUDES && HIWORD(wp) == BN_CLICKED)
            {
                s->showUnresolved = IsDlgButtonChecked(dlg, IDC_UNRESOLVED_INCLUDES) == BST_CHECKED;
                CIniSettings::Instance().SetInt64(L"Review", L"ShowUnresolvedIncludes", s->showUnresolved);
                s->Layout();
                InvalidateRect(dlg, nullptr, FALSE);
                return TRUE;
            }
            if (LOWORD(wp) == IDCANCEL)
            {
                EndDialog(dlg, IDCANCEL);
                return TRUE;
            }
    }
    return FALSE;
}
} // namespace

void CCmdDependencies::OnLangChanged()
{
    InvalidateUICommand(UI_INVALIDATIONS_PROPERTY, &UI_PKEY_Enabled);
}

void CCmdDependencies::TabNotify(TBHDR* notification)
{
    if (notification->hdr.code == TCN_SELCHANGE)
        OnLangChanged();
}

HRESULT CCmdDependencies::IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT*, PROPVARIANT* value)
{
    if (key == UI_PKEY_Enabled)
        return UIInitPropertyFromBoolean(key, HasActiveDocument() && !GetActiveDocument().m_path.empty() && GetActiveDocument().GetLanguage() == "C/C++", value);
    return E_NOTIMPL;
}

bool CCmdDependencies::Execute()
{
    if (!HasActiveDocument() || GetActiveDocument().GetLanguage() != "C/C++" || GetActiveDocument().m_path.empty())
        return false;
    fs::path active = GetActiveDocument().m_path, root = GetFileTreePath();
    auto     relative = active.lexically_relative(root);
    if (root.empty() || relative.empty() || *relative.begin() == L"..")
        root = active.parent_path();
    Buffers edits;
    for (int i = 0; i < GetTabCount(); ++i)
    {
        auto        id  = GetDocIDFromTabIndex(i);
        const auto& doc = GetDocumentFromID(id);
        if (!doc.m_path.empty() && doc.m_bIsDirty)
            edits[Key(fs::path(doc.m_path))] = id == GetDocIdOfCurrentTab() ? GetTextRange(0, Scintilla().Length()) : GetBufferText(id);
    }
    Overlay overlay;
    overlay.worker = std::async(std::launch::async, [&, root, active, edits = std::move(edits)] {
        return Scan(root, active, edits, overlay.stop);
    });
    const HRESULT paintInit = BufferedPaintInit();
    auto result = DialogBoxParamW(GetModuleHandle(nullptr), MAKEINTRESOURCEW(IDD_DEPENDENCIES), GetHwnd(), DiagramProc, reinterpret_cast<LPARAM>(&overlay));
    if (SUCCEEDED(paintInit))
        BufferedPaintUnInit();
    overlay.stop = true;
    if (result == IDOK && !overlay.chosen.empty())
        OpenFile(overlay.chosen.c_str(), OpenFlags::AddToMRU);
    return result != -1;
}
