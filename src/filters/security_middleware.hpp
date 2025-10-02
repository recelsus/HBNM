// vim: filetype=cpp:expandtab:ts=4:sw=4:softtabstop=4
#pragma once
#include <drogon/HttpRequest.h>
#include <string>

namespace security {
    // Validates non-API requests (public).
    std::pair<bool, std::string> validate_public_request(const drogon::HttpRequestPtr &req);
    // Validates API requests with API key and origin checks.
    std::pair<bool, std::string> validate_api_request(const drogon::HttpRequestPtr &req);
}
