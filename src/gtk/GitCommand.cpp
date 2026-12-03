#include "GitCommand.h"

std::optional<std::string> gitOutput(const char* directory, const char* const* args, GCancellable* cancel, size_t maxBytes)
{
    auto* launcher = g_subprocess_launcher_new(static_cast<GSubprocessFlags>(
        G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE));
    g_subprocess_launcher_set_cwd(launcher, directory);
    auto* process = g_subprocess_launcher_spawnv(launcher, args, nullptr);
    g_object_unref(launcher);
    if (!process)
        return {};
    auto* stream = g_subprocess_get_stdout_pipe(process);
    std::string result;
    char chunk[16384];
    gssize count;
    while ((count = g_input_stream_read(stream, chunk, sizeof(chunk), cancel, nullptr)) > 0)
    {
        result.append(chunk, count);
        if (result.size() > maxBytes)
            break;
    }
    bool ok = count == 0 && g_subprocess_wait_check(process, cancel, nullptr);
    if (count != 0 || g_cancellable_is_cancelled(cancel))
        g_subprocess_force_exit(process);
    g_object_unref(process);
    if (!ok)
        return {};
    return result;
}
