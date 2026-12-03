#pragma once

#include <gtk/gtk.h>

namespace Scintilla { class ScintillaCall; }

void applyEditorTheme(GtkWidget* widget, Scintilla::ScintillaCall& editor);
bool chooseEditorFont(GtkWindow* parent);
void applyIndentationGuides(Scintilla::ScintillaCall& editor);
void applyRightMargin(Scintilla::ScintillaCall& editor);
bool chooseRightMargin(GtkWindow* parent);
