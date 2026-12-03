#pragma once

#include <optional>
#include <string>
#include <vector>

struct JumpLocation
{
    std::string uri;
    long long position;
    bool operator==(const JumpLocation&) const = default;
};

class NavigationTrail
{
public:
    void record(JumpLocation from, JumpLocation to);
    std::optional<JumpLocation> step(bool backwards, const JumpLocation& current);
    bool travelling = false;
private:
    std::vector<JumpLocation> entries;
    size_t index = 0;
};
