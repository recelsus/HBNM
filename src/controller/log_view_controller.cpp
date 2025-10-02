// Provides GET /api/log returning recent access records (admin only)
#include <drogon/drogon.h>
#include "../filters/security_middleware.hpp"
#include "../filters/api_key_validator.hpp"
#include "../db/access_log.hpp"
#include "../utils/json_response.hpp"

using namespace drogon;

void register_log_controller() {
    app().registerHandler("/api/log", [](const HttpRequestPtr &req,
                                          std::function<void(const HttpResponsePtr &)> &&callback) {
        auto [ok, _reason] = security::validate_api_request(req);
        if (!ok) {
            return callback(api_response::unauthorized());
        }

        const std::string api_key = req->getHeader("X-API-KEY");
        auto role = api_validator::get_api_key_role(api_key);
        if (!role.has_value() || role.value() != "admin") {
            return callback(api_response::unauthorized());
        }

        int limit = 100;
        auto params = req->getParameters();
        auto it = params.find("limit");
        if (it != params.end()) {
            try { limit = std::stoi(it->second); } catch (...) {}
            if (limit <= 0) limit = 100;
            if (limit > 1000) limit = 1000;
        }

        auto rows = log_db::selectRecent(limit);
        Json::Value arr(Json::arrayValue);
        for (const auto &t : rows) {
            Json::Value obj(Json::objectValue);
            obj["time"] = std::get<0>(t);
            obj["ip"] = std::get<1>(t);
            obj["endpoint"] = std::get<2>(t);
            arr.append(obj);
        }
        Json::Value data(Json::objectValue);
        data["rows"] = arr;
        callback(api_response::json_ok(data));
    }, {Get});
}
