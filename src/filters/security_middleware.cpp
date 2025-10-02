// vim: filetype=cpp:expandtab:ts=4:sw=4:softtabstop=4
#include "security_middleware.hpp"
#include "./ip_control.hpp"
#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>

#include "allowed_origins.hpp"
#include "api_key_validator.hpp"
#include "rate_limiter.hpp"

namespace security {

static int env_int_helper(const char* name, int fallback) {
    if (const char* v = std::getenv(name)) {
        try { return std::max(0, std::stoi(v)); } catch (...) {}
    }
    return fallback;
}

std::pair<bool, std::string> validate_public_request(const drogon::HttpRequestPtr &req) {
    const std::string ip = req->getPeerAddr().toIp();
    const std::string endpoint = req->path();
    const std::string method = req->methodString();
    const std::string user_agent = req->getHeader("User-Agent");
    const auto query_params = req->getParameters();
    const auto headers = req->headers();
    const auto timestamp = trantor::Date::now().toFormattedString(true);

    if (ip_control::is_blacklisted(ip)) {
        return {false, "denied: IP in blacklist"}; // Blacklisted IPs are denied by default
    }

    if (ip_control::is_whitelisted(ip)) {
        return {true, "allowed: IP in whitelist"}; // Whitelisted IPs are allowed by default
    }

    const int MAX_REQUESTS = env_int_helper("RATE_LIMIT_PUBLIC_MAX", 20);
    const int WINDOW_SECONDS = env_int_helper("RATE_LIMIT_PUBLIC_WINDOW", 60);
    if (!rate_limiter::is_allowed(ip, endpoint, MAX_REQUESTS, WINDOW_SECONDS)) {
        return {false, "denied: rate limit exceeded"}; // If the rate limit is exceeded, deny the request
    }

    return {true, "allowed: no specific rules"}; // Default to allowed if not blacklisted or whitelisted
}

std::pair<bool, std::string> validate_api_request(const drogon::HttpRequestPtr &req) {
    const std::string ip = req->getPeerAddr().toIp();
    const std::string endpoint = req->path();
    const std::string method = req->methodString();
    const std::string user_agent = req->getHeader("User-Agent");
    const auto query_params = req->getParameters();
    const auto headers = req->headers();
    const auto timestamp = trantor::Date::now().toFormattedString(true);

    const std::string api_key = req->getHeader("X-API-KEY");
    const std::string origin = req->getHeader("Origin");
    const std::string referer = req->getHeader("Referer");

    auto [allowed, reason] = validate_public_request(req);
    if (!allowed) {
        return {false, reason}; // If the IP is not allowed, return immediately
    }

    if (api_key.empty()) {
        return {false, "denied: missing API key"}; // If the API key is missing, deny the request
    }

    auto role_opt = api_validator::get_api_key_role(api_key);
    if (!role_opt.has_value()) {
        return {false, "denied: invalid or expired API key"}; // If the API key is invalid or expired, deny the request
    }

    const std::string &role = role_opt.value();

    const int MAX_REQUESTS = env_int_helper("RATE_LIMIT_API_MAX", 10);
    const int WINDOW_SECONDS = env_int_helper("RATE_LIMIT_API_WINDOW", 60);
    if (!rate_limiter::is_allowed(ip, endpoint, MAX_REQUESTS, WINDOW_SECONDS)) {
        return {false, "denied: rate limit exceeded"}; // If the rate limit is exceeded, deny the request
    }

    // Generic acceptance; specific role checks are done in controllers
    if (role == "admin" || role == "write") {
        return {true, "allowed: api key (admin/write)"};
    }

    if (role == "read") {
        bool origin_ok = !origin.empty() && config::is_allowed_origin(origin);
        bool referer_ok = !referer.empty() && config::is_allowed_origin(referer);

        if (origin_ok) {
            return {true, "allowed: read API key with valid origin"};
        } else if (referer_ok) {
            return {true, "allowed: read API key with valid referer"};
        }
    }
    return {false, "denied: read API key with invalid origin or referer"};
}
} // namespace security
