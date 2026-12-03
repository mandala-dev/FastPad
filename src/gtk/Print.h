#pragma once

#include <gtk/gtk.h>
namespace Scintilla { class ScintillaCall; }

GtkPrintOperationResult printDocument(GtkWindow* parent, Scintilla::ScintillaCall& editor, const char* title,
    const char* exportPath, GError** error, bool quickPrint = false);
