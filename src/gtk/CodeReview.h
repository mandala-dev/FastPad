#pragma once
#include <gtk/gtk.h>

using OpenReviewLocation = void (*)(GtkApplication*, GFile*, int line);
void showCodeReview(GtkWindow* parent, GFile* folder, OpenReviewLocation open);
