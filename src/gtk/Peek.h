#pragma once

#include <gtk/gtk.h>
#include <string_view>

bool peekDefinition(GtkWindow* parent, const char* title, std::string_view text, int line);
