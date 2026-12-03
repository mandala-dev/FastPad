#pragma once
#include <gtk/gtk.h>
#include <string_view>

bool configureSyntaxStyles(GtkWindow* parent, std::string_view currentLanguage);
