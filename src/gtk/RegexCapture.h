#pragma once

#include <gtk/gtk.h>
namespace Scintilla { class ScintillaCall; }

void refreshRegexCapture(GtkWidget* editorWidget);
void showRegexCapture(GtkWidget* editorWidget, Scintilla::ScintillaCall& editor);
