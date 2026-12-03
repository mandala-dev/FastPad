#include "Application.h"

int main(int argc, char** argv)
{
    auto* app = createRevPadApplication();
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
