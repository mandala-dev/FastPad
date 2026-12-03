#pragma once

#include <gtk/gtk.h>
#include <string>
#include <vector>

struct UserShortcut
{
    guint first, second, modifiers;
    std::string action;
    unsigned int editorMessage;
};

std::vector<UserShortcut> loadUserShortcuts();
