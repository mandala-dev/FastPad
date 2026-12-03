#pragma once

#include <gtk/gtk.h>
#include <string_view>

bool configureSnippets(GtkWindow* parent, std::string_view currentLanguage);
