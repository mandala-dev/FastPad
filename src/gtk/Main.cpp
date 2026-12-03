#include "Application.h"
#include <string>
#include <vector>

int main(int argc, char** argv)
{
    std::vector<std::string> arguments;
    bool options = true, optionValue = false;
    for (int i = 0; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (!i || optionValue)
        {
            arguments.push_back(std::move(arg));
            optionValue = false;
            continue;
        }
        if (arg == "--") options = false;
        optionValue = options && (arg == "--path" || arg == "--line" || arg == "--display");
        if (options && g_ascii_strncasecmp(arg.c_str(), "/line:", 6) == 0)
            arg = "--line=" + arg.substr(6);
        else if (options && g_ascii_strncasecmp(arg.c_str(), "/path:", 6) == 0)
            arg = "--path=" + arg.substr(6);
        else if (options && g_ascii_strcasecmp(arg.c_str(), "/multiple") == 0)
            arg = "--multiple";
        else if (options && g_ascii_strcasecmp(arg.c_str(), "/newifmissing") == 0)
            arg = "--newifmissing";
        arguments.push_back(std::move(arg));
    }
    std::vector<char*> normalized;
    for (auto& arg : arguments) normalized.push_back(arg.data());
    normalized.push_back(nullptr);
    auto* app = createRevPadApplication();
    int status = g_application_run(G_APPLICATION(app), argc, normalized.data());
    g_object_unref(app);
    return status;
}
