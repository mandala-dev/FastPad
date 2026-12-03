#pragma once

#include <gtk/gtk.h>

namespace Scintilla { class ScintillaCall; }

struct FunctionDefinition;
void showFunctions(GtkWindow* parent, Scintilla::ScintillaCall& editor, const FunctionDefinition& definition);
