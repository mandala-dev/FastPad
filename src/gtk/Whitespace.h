#pragma once

#include <string_view>

namespace Scintilla { class ScintillaCall; }

void editWhitespace(Scintilla::ScintillaCall& editor, std::string_view command);
