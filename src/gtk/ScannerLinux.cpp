#include "../Review/Scanner.h"
#include "../Review/ScannerPlatform.h"
#include <gio/gio.h>
#include <fstream>

std::wstring Wide(const std::string& utf8)
{
    static_assert(sizeof(wchar_t) == sizeof(gunichar));
    glong count = 0;
    auto* safe = g_utf8_make_valid(utf8.data(), utf8.size());
    auto* chars = g_utf8_to_ucs4_fast(safe, -1, &count);
    std::wstring result(chars, chars + count);
    g_free(chars);
    g_free(safe);
    return result;
}

namespace ReviewPlatform
{
fs::path temporaryDirectory()
{
    auto* path = g_dir_make_tmp("RevPadReview-XXXXXX", nullptr);
    if (!path)
        throw std::runtime_error("Cannot create review directory");
    fs::path result(path);
    g_free(path);
    return result;
}

fs::path gitExecutable()
{
    auto* path = g_find_program_in_path("git");
    fs::path result(path ? path : "");
    g_free(path);
    return result;
}

Result run(const fs::path& exe, const std::vector<fs::path>& arguments, const fs::path& cwd,
           const fs::path& log, const std::atomic_bool& stop)
{
    if (stop)
        throw std::runtime_error("Cancelled");
    auto* launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDERR_SILENCE);
    g_subprocess_launcher_set_cwd(launcher, cwd.c_str());
    g_subprocess_launcher_set_stdout_file_path(launcher, log.c_str());
    std::vector<const char*> args{exe.c_str()};
    for (const auto& arg : arguments)
        args.push_back(arg.c_str());
    args.push_back(nullptr);
    GError* error = nullptr;
    auto* process = g_subprocess_launcher_spawnv(launcher, args.data(), &error);
    g_object_unref(launcher);
    if (!process)
    {
        std::runtime_error exception(error->message);
        g_error_free(error);
        throw exception;
    }
    auto* context = g_main_context_new();
    g_main_context_push_thread_default(context);
    bool done = false;
    g_subprocess_wait_async(process, nullptr, +[](GObject* object, GAsyncResult* result, gpointer data) {
        g_subprocess_wait_finish(G_SUBPROCESS(object), result, nullptr);
        *static_cast<bool*>(data) = true;
    }, &done);
    auto* tick = g_timeout_source_new(60);
    g_source_set_callback(tick, +[](gpointer) -> gboolean { return G_SOURCE_CONTINUE; }, nullptr, nullptr);
    g_source_attach(tick, context);
    while (!done)
    {
        if (stop)
            g_subprocess_force_exit(process);
        g_main_context_iteration(context, TRUE);
    }
    g_source_destroy(tick);
    g_source_unref(tick);
    g_main_context_pop_thread_default(context);
    g_main_context_unref(context);
    unsigned long code = g_subprocess_get_if_exited(process) ? g_subprocess_get_exit_status(process) : 1;
    g_object_unref(process);
    if (stop)
        throw std::runtime_error("Cancelled");
    std::ifstream in(log, std::ios::binary);
    return {code, {std::istreambuf_iterator<char>(in), {}}};
}

bool skipDirectory(const fs::path& path) { return fs::is_symlink(path); }
bool samePath(const fs::path& left, const fs::path& right) { return left == right; }
void makeWritable(const fs::path& path) { fs::permissions(path, fs::perms::owner_write, fs::perm_options::add); }
std::wstring displayPath(const fs::path& path) { return Wide(path.string()); }

std::string fingerprint(const std::string& value)
{
    auto* hex = g_compute_checksum_for_data(G_CHECKSUM_SHA256,
        reinterpret_cast<const guchar*>(value.data()), value.size());
    std::string result(hex);
    g_free(hex);
    return result;
}
}
