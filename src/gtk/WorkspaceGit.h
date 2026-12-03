#pragma once

#include <gio/gio.h>
#include <map>
#include <string>

struct PathStatus
{
    char index = ' ', worktree = ' ';
    char summary() const;
    void merge(PathStatus other);
};
using WorkspaceStatus = std::map<std::string, PathStatus>;

WorkspaceStatus readWorkspaceStatus(GFile* folder, GCancellable* cancel);
