#pragma once

#include <gtk/gtk.h>
#include "../EditorHistory.h"
#include <vector>

class Completion
{
public:
    explicit Completion(Scintilla::ScintillaCall& editor) : editor(editor) {}
    void setLanguage(std::string_view name);
    void suggest(bool manual);
    void insertSnippet(GtkWindow* parent);
    void modified(Scintilla::Position position, Scintilla::Position length, bool insertion);
    bool key(guint key, GdkModifierType modifiers);

private:
    struct Field { int id; Scintilla::Position start, end; };
    Scintilla::ScintillaCall& editor;
    std::string_view language;
    std::vector<std::string> words;
    std::vector<Field> fields;
    std::vector<int> order;
    int current = 0;
    void selectField();
    void expand(std::string_view source);
};
