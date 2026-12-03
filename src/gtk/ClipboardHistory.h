#pragma once

#include <gtk/gtk.h>
#include <memory>

namespace Scintilla { class ScintillaCall; }

class ClipboardHistory
{
public:
    explicit ClipboardHistory(GtkClipboard* clipboard);
    ~ClipboardHistory();
    void paste(GtkWindow* parent, Scintilla::ScintillaCall& editor);

private:
    struct Entries;
    std::shared_ptr<Entries> entries;
    GtkClipboard* clipboard;
#ifdef __APPLE__
    guint listener;
    long changeCount;
#else
    gulong listener;
#endif
    void read();
};
