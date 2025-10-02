// vim: filetype=cpp:expandtab:ts=4:sw=4:softtabstop=4
#pragma once
#include <string>

namespace ip_control {
    bool is_whitelisted(const std::string &ip);
    bool is_blacklisted(const std::string &ip);
}
