#pragma once

#include <gtk/gtk.h>

using OpenSearchMatch = void (*)(GtkApplication*, GFile*, int line, int byteColumn);

void findInFolder(GtkWindow* parent, GFile* folder, OpenSearchMatch open);
