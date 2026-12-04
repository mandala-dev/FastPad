#pragma once

#include <gio/gio.h>
#include <memory>

namespace Scintilla { class ScintillaCall; }

class GitChanges
{
public:
    explicit GitChanges(Scintilla::ScintillaCall& editor);
    ~GitChanges();
    void setVisible(bool visible);
    void setFile(GFile* file);
    void refresh(bool reloadBaseline);
    void pollBaseline();
    void navigate(bool previous);
    void showDeletion(int line);
    void dismissDeletion();
    void dismissMovedDeletion();

private:
    struct State;
    std::shared_ptr<State> state;
};
