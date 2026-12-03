#pragma once

#include <gtk/gtk.h>
#include <string>
#include <functional>

class FileWatch
{
public:
    explicit FileWatch(std::function<bool()> onChanged);
    void check();
    ~FileWatch();
    GtkWidget* widget() const { return bar; }
    void reset(GFile* document, const char* etag, const std::string& digest);
    bool matchesDisk() const;

private:
    GtkWidget* bar;
    GtkWidget* label;
    GFile* file{};
    GFileMonitor* monitor{};
    std::string loadedTag, loadedDigest;
    guint timer{};
    std::function<bool()> onChanged;
};
