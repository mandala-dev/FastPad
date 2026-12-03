#pragma once
#include <gtk/gtk.h>
namespace Scintilla { class ScintillaCall; }

void copyFormatted(GtkWidget* widget, Scintilla::ScintillaCall& editor, bool cut);
