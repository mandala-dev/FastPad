#include "NavigationTrail.h"

void NavigationTrail::record(JumpLocation from, JumpLocation to)
{
    if (travelling || from.uri.empty() || to.uri.empty() || from == to)
        return;
    if (!entries.empty())
        entries.resize(index + 1);
    if (entries.empty() || entries.back() != from)
        entries.push_back(std::move(from));
    entries.push_back(std::move(to));
    if (entries.size() > 200)
        entries.erase(entries.begin(), entries.end() - 200);
    index = entries.size() - 1;
}

std::optional<JumpLocation> NavigationTrail::step(bool backwards, const JumpLocation& current)
{
    if (entries.empty())
        return {};
    if (backwards)
    {
        if (entries[index] != current && !current.uri.empty())
        {
            auto target = entries[index];
            record(target, current);
            --index;
            return target;
        }
        if (!index)
            return {};
        --index;
    }
    else
    {
        if (index + 1 >= entries.size())
            return {};
        ++index;
    }
    return entries[index];
}
