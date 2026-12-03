#pragma once

#include <gtk/gtk.h>
#include "../IncludeGraph.h"

std::filesystem::path chooseDependency(GtkWindow* parent, const std::filesystem::path& root,
    const std::filesystem::path& active, Includes::Buffers edits);
