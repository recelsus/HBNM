// vim: filetype=cpp:expandtab:ts=4:sw=4:softtabstop=4
#pragma once
#include <string>
#include <optional>

namespace api_validator {
    // Returns API key role if valid and not expired.
    std::optional<std::string> get_api_key_role(const std::string &key);
}
