#pragma once

#include <gtk/gtk.h>
#include <string_view>

void fileCommand(GtkWindow* parent, GFile* file, std::string_view command);
