// vim: filetype=cpp:expandtab:ts=4:sw=4:softtabstop=4
#include "access_log.hpp"
#include <sqlite3.h>
#include <iostream>
#include <string>

namespace log_db {

static const std::string DB_PATH = "./data/access_log.sqlite";

void insert(const drogon::HttpRequestPtr &req,
            bool allowed,
            const std::string &reason,
            int duration_ms) {
    sqlite3 *db;

    if (sqlite3_open(DB_PATH.c_str(), &db) != SQLITE_OK) {
        std::cerr << "Failed to open database: " << sqlite3_errmsg(db) << "\n";
        return;
    }

    const char *sql = R"sql(
        INSERT INTO access_log 
            (ip, endpoint, method, allowed, reason, user_agent, duration_ms)
        VALUES
            (?, ?, ?, ?, ?, ?, ?)
    )sql";

    const std::string ip = req->getPeerAddr().toIp();
    const std::string endpoint = req->getPath();
    const std::string method = req->getMethodString();
    const std::string userAgent = req->getHeader("User-Agent");
    int allowed_int = allowed ? 1 : 0;

    sqlite3_stmt *stmt;
    sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    sqlite3_bind_text(stmt, 1, ip.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, endpoint.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, method.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, allowed_int);
    sqlite3_bind_text(stmt, 5, reason.empty() ? nullptr : reason.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 6, userAgent.empty() ? nullptr : userAgent.c_str(), -1, SQLITE_TRANSIENT);
    if (duration_ms >= 0) {
        sqlite3_bind_int(stmt, 7, duration_ms);
    } else {
        sqlite3_bind_null(stmt, 7);
    }

    int rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE) {
        std::cerr << "Insert failed: " << sqlite3_errmsg(db) << "\n";
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

std::vector<std::tuple<std::string, std::string, std::string>> selectRecent(int limit) {
    std::vector<std::tuple<std::string, std::string, std::string>> rows;
    sqlite3 *db;
    if (sqlite3_open(DB_PATH.c_str(), &db) != SQLITE_OK) {
        std::cerr << "Failed to open database: " << sqlite3_errmsg(db) << "\n";
        return rows;
    }

    const char *sql = R"sql(
        SELECT timestamp, ip, endpoint
        FROM access_log
        ORDER BY id DESC
        LIMIT ?
    )sql";

    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db) << "\n";
        sqlite3_close(db);
        return rows;
    }
    sqlite3_bind_int(stmt, 1, limit);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *t0 = sqlite3_column_text(stmt, 0);
        const unsigned char *t1 = sqlite3_column_text(stmt, 1);
        const unsigned char *t2 = sqlite3_column_text(stmt, 2);
        std::string s0 = t0 ? reinterpret_cast<const char *>(t0) : "";
        std::string s1 = t1 ? reinterpret_cast<const char *>(t1) : "";
        std::string s2 = t2 ? reinterpret_cast<const char *>(t2) : "";
        rows.emplace_back(std::move(s0), std::move(s1), std::move(s2));
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return rows;
}
} // namespace log_db
