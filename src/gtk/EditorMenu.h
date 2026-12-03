#pragma once
#include <gtk/gtk.h>
namespace Scintilla { class ScintillaCall; }

void installEditorMenu(GtkWidget* widget, Scintilla::ScintillaCall& editor);
