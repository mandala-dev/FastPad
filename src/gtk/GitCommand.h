#pragma once

#include <gio/gio.h>
#include <limits>
#include <optional>
#include <string>

std::optional<std::string> gitOutput(const char* directory, const char* const* args, GCancellable* cancel,
    size_t maxBytes = std::numeric_limits<size_t>::max());
