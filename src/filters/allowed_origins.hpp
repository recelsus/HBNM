#pragma once
#include <string>
#include <unordered_set>

namespace config {
    // Loads allowed origins from env var ALLOWED_ORIGINS.
    void load_allowed_origins();
    // Checks if origin is allowed (scheme-insensitive, host-only).
    bool is_allowed_origin(const std::string &origin);
}
