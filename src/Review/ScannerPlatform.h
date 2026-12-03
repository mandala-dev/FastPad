#pragma once

#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

namespace ReviewPlatform
{
namespace fs = std::filesystem;
struct Result { unsigned long code; std::string output; };
fs::path temporaryDirectory();
fs::path gitExecutable();
Result run(const fs::path& exe, const std::vector<fs::path>& arguments, const fs::path& cwd,
           const fs::path& log, const std::atomic_bool& stop);
bool skipDirectory(const fs::path& path);
bool samePath(const fs::path& left, const fs::path& right);
void makeWritable(const fs::path& path);
std::string fingerprint(const std::string& value);
std::wstring displayPath(const fs::path& path);
}
