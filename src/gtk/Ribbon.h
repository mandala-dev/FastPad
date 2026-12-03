#pragma once
#include <gtk/gtk.h>

GtkWidget* createRibbon();
void registerShortcuts(GtkApplication* app);
void chooseCommand(GtkWindow* parent);
