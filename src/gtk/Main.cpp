#include "Application.h"
#include "LauncherWait.h"
#include <cstdio>
#include <sys/wait.h>
#include <string>
#include <vector>

int main(int argc, char** argv)
{
    std::vector<std::string> arguments;
    bool wait = false;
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
        else if (options && g_ascii_strcasecmp(arg.c_str(), "/wait") == 0)
            arg = "--wait";
        if (options && arg == "--wait") wait = true;
        arguments.push_back(std::move(arg));
    }
    std::vector<char*> normalized;
    for (auto& arg : arguments) normalized.push_back(arg.data());
    normalized.push_back(nullptr);
    int sockets[2] = {-1, -1};
    if (wait)
    {
        if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, sockets) < 0)
        {
            perror("RevPad --wait");
            return 1;
        }
        auto child = fork();
        if (child < 0) { perror("RevPad --wait"); return 1; }
        if (child > 0)
        {
            close(sockets[1]);
            int status = 1;
            ssize_t count;
            do { count = recv(sockets[0], &status, sizeof(status), 0); } while (count < 0 && errno == EINTR);
            close(sockets[0]);
            if (count == sizeof(status)) return status;
            int childStatus = 0;
            while (waitpid(child, &childStatus, 0) < 0 && errno == EINTR) {}
            return WIFEXITED(childStatus) ? WEXITSTATUS(childStatus) : 1;
        }
        close(sockets[0]);
    }
    LauncherWait caller(sockets[1]);
    auto* app = createRevPadApplication();
    if (wait) g_object_set_data(G_OBJECT(app), "launcher-wait", &caller);
    int status = g_application_run(G_APPLICATION(app), argc, normalized.data());
    g_object_unref(app);
    caller.finish(status);
    return status;
}
