// vim: filetype=cpp:expandtab:ts=4:sw=4:softtabstop=4
#include "../filters/security_middleware.hpp"
#include "../filters/ip_control.hpp"
#include "../filters/api_key_validator.hpp"
#include <drogon/drogon.h>
#include <sqlite3.h>
#include <filesystem>
#include <sstream>
#include <cctype>
#include <chrono>
#include <unordered_set>
#include <algorithm>
#include "../utils/json_response.hpp"

using namespace drogon;

// User database dir for SQLite API controller
static const std::string USER_DB_DIR = "./user_data";

// Registers the SQLite API controller for POST /api/{db}
void register_sqlite_api_controller() {
    app().registerHandler("/api/{db}", [](const HttpRequestPtr &req,
                                          std::function<void(const HttpResponsePtr &)> &&callback,
                                          const std::string &db_name) {
        auto [allowed, _reason] = security::validate_api_request(req);
        if (!allowed) {
            return callback(api_response::unauthorized());
        }

        if (db_name.size() < 8 || db_name.substr(db_name.size() - 7) != ".sqlite") {
            return callback(api_response::bad_request("Invalid database file name"));
        }

        std::string path = USER_DB_DIR + "/" + db_name;
        if (!std::filesystem::exists(path)) {
            return callback(api_response::not_found("Database not found"));
        }

        if (req->method() != Post) {
            return callback(api_response::method_not_allowed());
        }

        // Require write/admin role for POST unless IP is whitelisted
        bool ip_whitelisted = ip_control::is_whitelisted(req->getPeerAddr().toIp());
        if (!ip_whitelisted) {
            const std::string api_key = req->getHeader("X-API-KEY");
            auto role = api_validator::get_api_key_role(api_key);
            if (!role.has_value() || (role.value() != "admin" && role.value() != "write")) {
                return callback(api_response::unauthorized());
            }
        }

        std::string sql = std::string(req->getBody());
        if (sql.empty()) {
            return callback(api_response::bad_request("Missing SQL query in request body"));
        }

        // Basic SQL validation: single statement, SELECT/WITH only, no dangerous tokens
        auto to_lower = [](std::string s){ for (auto &ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); return s; };
        auto strip_comments_strings = [](const std::string &s){
            std::string out;
            out.reserve(s.size());
            enum { NORM, SLASH, LINE, BLOCK, SQ, DQ } st = NORM;
            int i = 0; int n = (int)s.size();
            while (i < n) {
                char c = s[i];
                if (st == NORM) {
                    if (c == '/') { st = SLASH; i++; continue; }
                    if (c == '\'') { st = SQ; out.push_back(' '); i++; continue; }
                    if (c == '"') { st = DQ; out.push_back(' '); i++; continue; }
                    out.push_back(c); i++; continue;
                } else if (st == SLASH) {
                    if (c == '/') { st = LINE; i++; continue; }
                    if (c == '*') { st = BLOCK; i++; continue; }
                    out.push_back('/'); st = NORM; continue; // reprocess current
                } else if (st == LINE) {
                    if (c == '\n') { st = NORM; out.push_back(' '); }
                    i++; continue;
                } else if (st == BLOCK) {
                    if (c == '*' && i+1 < n && s[i+1] == '/') { st = NORM; i+=2; out.push_back(' '); continue; }
                    i++; continue;
                } else if (st == SQ) {
                    if (c == '\'' && !(i+1 < n && s[i+1] == '\'')) { st = NORM; }
                    i++; continue;
                } else if (st == DQ) {
                    if (c == '"') { st = NORM; }
                    i++; continue;
                }
            }
            return out;
        };
        auto trimmed = sql;
        trimmed.erase(trimmed.begin(), std::find_if(trimmed.begin(), trimmed.end(), [](unsigned char c){return !std::isspace(c);}));
        auto cleaned = to_lower(strip_comments_strings(trimmed));
        // tokenize identifiers/keywords
        std::vector<std::string> tokens; tokens.reserve(cleaned.size()/4);
        std::string cur;
        auto flush = [&](){ if(!cur.empty()) { tokens.push_back(cur); cur.clear(); } };
        for (char ch : cleaned) {
            if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch=='_') cur.push_back(ch); else flush();
        }
        flush();
        if (tokens.empty() || (tokens[0] != "select" && tokens[0] != "with")) {
            return callback(api_response::bad_request("Only SELECT queries are allowed"));
        }
        static const std::unordered_set<std::string> forbidden_tokens = {
            "insert","update","delete","replace",
            "create","drop","alter","pragma","attach","detach",
            "vacuum","analyze","begin","commit","rollback","savepoint","release",
            "temp","temporary","trigger","index","view","table",
            "union","intersect","except"
        };
        for (const auto &t : tokens) {
            if (forbidden_tokens.count(t)) {
                return callback(api_response::bad_request("Only read-only queries are allowed"));
            }
        }

        sqlite3 *db;
        if (sqlite3_open_v2(path.c_str(), &db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
            return callback(api_response::server_error("Internal error"));
        }

        // Enforce read-only and safety at SQLite-level
        sqlite3_exec(db, "PRAGMA query_only=ON;", nullptr, nullptr, nullptr);
        sqlite3_set_authorizer(db, [](void*, int action, const char*, const char*, const char*, const char*) -> int {
            switch (action) {
                case SQLITE_READ: case SQLITE_SELECT: return SQLITE_OK;
                default: return SQLITE_DENY;
            }
        }, nullptr);

        // Execute as prepared statement and return JSON rows
        const char *tail = nullptr;
        sqlite3_stmt *stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt, &tail) != SQLITE_OK) {
            sqlite3_close(db);
            return callback(api_response::bad_request("Invalid SQL statement"));
        }
        // Ensure no extra statements after the first (allow trailing semicolons and whitespace)
        if (tail) {
            for (const char* p = tail; *p; ++p) {
                unsigned char uc = static_cast<unsigned char>(*p);
                if (!std::isspace(uc) && *p != ';') { sqlite3_finalize(stmt); sqlite3_close(db); return callback(api_response::bad_request("Multiple statements not allowed")); }
            }
        }

        // Set a progress handler for timeout
        struct progress_ctx { std::chrono::steady_clock::time_point start; int timeout_ms; } ctx{ std::chrono::steady_clock::now(), 2000 };
        if (const char* t = std::getenv("DB_QUERY_TIMEOUT_MS")) { try { ctx.timeout_ms = std::stoi(t); } catch (...) {} }
        sqlite3_progress_handler(db, 1000, [](void* ud) -> int {
            auto *c = static_cast<progress_ctx*>(ud);
            auto now = std::chrono::steady_clock::now();
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - c->start).count();
            return (ms > c->timeout_ms) ? 1 : 0; // non-zero aborts
        }, &ctx);

        Json::Value rows(Json::arrayValue);
        int col_count = sqlite3_column_count(stmt);
        int max_rows = 500; if (const char* m = std::getenv("DB_QUERY_MAX_ROWS")) { try { max_rows = std::stoi(m); } catch (...) {} }
        int produced = 0;
        bool hit_limit = false;
        while (true) {
            int rc = sqlite3_step(stmt);
            if (rc == SQLITE_ROW) {
                Json::Value obj(Json::objectValue);
                for (int i = 0; i < col_count; ++i) {
                    const char *name = sqlite3_column_name(stmt, i);
                    const unsigned char *val = sqlite3_column_text(stmt, i);
                    obj[name ? name : "col"] = val ? reinterpret_cast<const char *>(val) : Json::Value();
                }
                rows.append(obj);
                if (++produced >= max_rows) { hit_limit = true; break; }
            } else if (rc == SQLITE_DONE) {
                break;
            } else {
                bool was_timeout = false;
                if (rc == SQLITE_INTERRUPT) was_timeout = true; // aborted by progress handler
                sqlite3_finalize(stmt);
                sqlite3_close(db);
                if (was_timeout) return callback(api_response::query_timeout());
                return callback(api_response::bad_request("SQL execution error"));
            }
        }
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        if (hit_limit) {
            return callback(api_response::result_limit_exceeded());
        }
        Json::Value data(Json::objectValue);
        data["rows"] = rows;
        return callback(api_response::json_ok(data));
    }, {Post});  // Only allow POST method
}
