#pragma once

#include <gtk/gtk.h>

namespace Scintilla { class ScintillaCall; }

void showFunctions(GtkWindow* parent, Scintilla::ScintillaCall& editor, const char* pattern);
