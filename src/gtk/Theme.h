#pragma once

#include <gtk/gtk.h>

bool editorUsesDarkTheme();
void applyThemePreference(GtkApplication* app);
void monitorTheme(GtkApplication* app, void (*refresh)(GtkApplication*));
