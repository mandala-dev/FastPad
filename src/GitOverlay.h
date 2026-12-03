#pragma once
#include <memory>
#include <string>
#include <vector>
#include <atomic>

struct GitSpan
{
    int  offset;
    int  length;
    bool operator==(const GitSpan&) const = default;
};

struct GitHunk
{
    int                  line;
    int                  modified;
    int                  added;
    std::vector<GitSpan> spans; // UTF-8 byte offsets in the original editor buffer.
    int                  deletionLine = -1;
    std::string          deleted;
    bool                 operator==(const GitHunk&) const = default;
};

struct GitOverlay
{
    // A null baseline means the path has no comparable text in Git.
    std::shared_ptr<const std::string> baseline;
    std::vector<GitHunk>               hunks;
};

GitOverlay CompareGitBuffer(const std::wstring& path, int encoding, const std::string& buffer,
                            const std::shared_ptr<const std::string>& cached, bool refresh,
                            const std::atomic_bool& stopping);

std::string NormalizeGitText(const std::string& text, std::vector<int>* offsets = nullptr);
GitOverlay CompareGitText(const std::shared_ptr<const std::string>& baseline, const std::string& buffer,
                          const std::atomic_bool& stopping);
