#pragma once

#include <gtk/gtk.h>

namespace Scintilla { class ScintillaCall; }

void sortLines(GtkWindow* parent, Scintilla::ScintillaCall& editor);
