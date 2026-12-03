#pragma once

#include <filesystem>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <cstdint>
#include <vector>
#endif

inline std::filesystem::path executablePath(std::error_code& error)
{
#ifdef __APPLE__
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> path(size);
    if (_NSGetExecutablePath(path.data(), &size) != 0)
    {
        error = std::make_error_code(std::errc::filename_too_long);
        return {};
    }
    return std::filesystem::canonical(path.data(), error);
#else
    return std::filesystem::read_symlink("/proc/self/exe", error);
#endif
}
