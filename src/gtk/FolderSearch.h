#pragma once

#include <gtk/gtk.h>
#include <string>

using OpenSearchMatch = void (*)(GtkApplication*, GFile*, int line, int byteColumn);

void findInFolder(GtkWindow* parent, GFile* folder, bool namesOnly, const std::string& selection, OpenSearchMatch open);
