#include "UserShortcuts.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string_view>
#include <unordered_map>

namespace
{
std::string clean(std::string value)
{
    auto start = value.find_first_not_of(" \t\r");
    if (start == value.npos) return {};
    return value.substr(start, value.find_last_not_of(" \t\r") - start + 1);
}

guint keyValue(const std::string& value)
{
    if (value.empty()) return 0;
    if (value.size() == 1) return gdk_unicode_to_keyval(g_ascii_tolower(value[0]));
    static const std::unordered_map<std::string, std::string> virtualKeys{
        {"BACK", "BackSpace"}, {"SPACE", "space"}, {"INSERT", "Insert"}, {"DELETE", "Delete"},
        {"RETURN", "Return"}, {"ESCAPE", "Escape"}, {"TAB", "Tab"}, {"LEFT", "Left"},
        {"UP", "Up"}, {"DOWN", "Down"}, {"RIGHT", "Right"}, {"PRIOR", "Page_Up"},
        {"NEXT", "Page_Down"}, {"HOME", "Home"}, {"END", "End"}, {"OEM_PERIOD", "period"},
        {"OEM_COMMA", "comma"}, {"OEM_PLUS", "equal"}, {"OEM_MINUS", "minus"},
        {"OEM_6", "bracketright"}, {"ADD", "KP_Add"}, {"SUBTRACT", "KP_Subtract"}
    };
    auto key = value;
    if (g_ascii_strncasecmp(key.c_str(), "VK_", 3) == 0)
    {
        key.erase(0, 3);
        std::transform(key.begin(), key.end(), key.begin(), g_ascii_toupper);
        if (auto it = virtualKeys.find(key); it != virtualKeys.end()) key = it->second;
        else if (key.starts_with("NUMPAD")) key = "KP_" + key.substr(6);
    }
    auto symbol = gdk_keyval_from_name(key.c_str());
    return symbol == GDK_KEY_VoidSymbol ? 0 : gdk_keyval_to_lower(symbol);
}

std::string actionName(const std::string& name)
{
    static const std::unordered_map<std::string, std::string> names{
        {"cmdDependencies", "dependencies"},
        {"cmdNextGitChange", "next-change"},
        {"cmdPrevGitChange", "previous-change"},
        {"cmdCommandPalette", "palette"},
        {"cmdFileTree", "workspace"},
        {"cmdFindInFolder", "find-folder"},
        {"cmdExit", "quit"},
        {"cmdNew", "new"},
        {"cmdAutoComplete", "completion"},
        {"cmdGotoSymbol", "definition"},
        {"cmdClangReferences", "references"},
        {"cmdPeekDefinition", "peek"},
        {"cmdEditSelection", "multi-edit"},
        {"cmdEditEndOfSelectedLines", "line-ends"},
        {"cmdOpen", "open"},
        {"cmdSave", "save"},
        {"cmdSaveAll", "save-all"},
        {"cmdClose", "close"},
        {"cmdPrint", "print"},
        {"cmdLineWrap", "wrap"},
        {"cmdFindReplace", "find"},
        {"cmdFindNext", "find-next"},
        {"cmdFindPrev", "find-previous"},
        {"cmdFindSelectedNext", "find-selected-next"},
        {"cmdFindSelectedPrev", "find-selected-previous"},
        {"cmdCopy", "copy-formatted"},
        {"cmdCut", "cut-formatted"},
        {"cmdUppercase", "uppercase"},
        {"cmdLowercase", "lowercase"},
        {"cmdGotoLine", "goto"},
        {"cmdReload", "reload"},
        {"cmdPrevious", "back"},
        {"cmdNext", "forward"},
        {"cmdBookmarkNext", "next-bookmark"},
        {"cmdBookmarkPrev", "previous-bookmark"},
        {"cmdBookmarkToggle", "bookmark"},
        {"cmdLineUp", "move-up"},
        {"cmdLineDown", "move-down"},
        {"cmdLaunchConsole", "launch-terminal"},
        {"cmdLaunchExplorer", "launch-manager"},
        {"cmdPaste", "paste"},
        {"cmdPasteHistory", "paste-history"},
        {"cmdUndo", "undo"},
        {"cmdRedo", "redo"},
        {"cmdLineDuplicate", "duplicate"},
        {"cmdTabList", "tab-list"},
        {"cmdToggleTheme", "theme"},
        {"cmdToggleLineComment", "toggle-comment"},
        {"cmdZoom100", "zoom-reset"},
        {"cmdZoomIn", "zoom-in"},
        {"cmdZoomOut", "zoom-out"},
        {"cmdGotoBrace", "brace"},
        {"cmdCutPlain", "cut"},
        {"cmdCopyPlain", "copy"},
        {"cmdHeaderSource", "corresponding"},
        {"cmdSessionLast", "reopen"},
        {"cmdNothing", "nothing"},
        {"cmdCodeReview", "review"},
    };
    if (auto it = names.find(name); it != names.end()) return it->second;
    for (auto prefix : {std::string_view("cmdFoldLevel"), std::string_view("cmdLaunchCustom")})
        if (name.starts_with(prefix) && name.size() == prefix.size() + 1 && g_ascii_isdigit(name.back()))
            return std::string(prefix == "cmdFoldLevel" ? "fold-level-" : "launch-") + name.back();
    return name;
}
}

std::vector<UserShortcut> loadUserShortcuts()
{
    std::ifstream input(std::string(g_get_user_config_dir()) + "/revpad/shortcuts.ini");
    std::vector<UserShortcut> result;
    static const std::unordered_map<std::string, unsigned int> editorMessages{
#include "ShortcutMessages.inc"
    };
    bool active = false;
    for (std::string line; std::getline(input, line);)
    {
        if (line.starts_with("\xef\xbb\xbf")) line.erase(0, 3);
        line = clean(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        if (line.front() == '[')
        {
            active = g_ascii_strcasecmp(line.c_str(), "[shortcuts]") == 0;
            continue;
        }
        auto equals = line.find('=');
        if (!active || equals == line.npos) continue;
        auto name = clean(line.substr(0, equals));
        std::istringstream fields(line.substr(equals + 1));
        std::string mods, first, second, extra;
        if (!std::getline(fields, mods, ',') || !std::getline(fields, first, ',')) continue;
        std::getline(fields, second, ',');
        if (std::getline(fields, extra, ',')) continue;
        guint mask = 0;
        bool valid = true;
        std::istringstream modifiers(mods);
        for (std::string mod; std::getline(modifiers, mod, '|');)
        {
            mod = clean(mod);
            if (!g_ascii_strcasecmp(mod.c_str(), "ctrl")) mask |= GDK_CONTROL_MASK;
            else if (!g_ascii_strcasecmp(mod.c_str(), "alt")) mask |= GDK_MOD1_MASK;
            else if (!g_ascii_strcasecmp(mod.c_str(), "shift")) mask |= GDK_SHIFT_MASK;
            else valid = false;
        }
        auto key = keyValue(clean(first));
        second = clean(second);
        auto next = keyValue(second);
        if (valid && key && (second.empty() || next))
        {
            auto message = editorMessages.find(name);
            result.push_back({key, next, mask, actionName(name), message == editorMessages.end() ? 0 : message->second});
        }
    }
    return result;
}
