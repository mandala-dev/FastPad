#pragma once

#include <gtk/gtk.h>
namespace Scintilla { class ScintillaCall; }

void showRegexCapture(GtkWidget* editorWidget, Scintilla::ScintillaCall& editor);
