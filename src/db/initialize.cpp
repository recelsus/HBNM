// db/initialize.cpp
#include "initialize.hpp"
#include <sqlite3.h>
#include <filesystem>
#include <iostream>

namespace init_db {
static const std::string DB_DIR = "./data";

static void ensure_directory_exists() {
    if (!std::filesystem::exists(DB_DIR)) {
        std::filesystem::create_directory(DB_DIR);
    }
}

static void create_access_log_table() {
    sqlite3 *db;
    std::string path = DB_DIR + "/access_log.sqlite";
    if (sqlite3_open(path.c_str(), &db) != SQLITE_OK) {
        std::cerr << "Failed to open access_log DB\n";
        return;
    }

    const char *sql = R"sql(
        CREATE TABLE IF NOT EXISTS access_log (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            ip TEXT NOT NULL,
            endpoint TEXT NOT NULL,
            method TEXT NOT NULL,
            allowed INTEGER NOT NULL,
            reason TEXT DEFAULT NULL,
            user_agent TEXT DEFAULT NULL,
            duration_ms INTEGER DEFAULT 0,
            timestamp DATETIME DEFAULT CURRENT_TIMESTAMP
        );
    )sql";

    char *errmsg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::cerr << "Failed to create access_log table: " << errmsg << "\n";
        sqlite3_free(errmsg);
    }

    sqlite3_close(db);
}

static void create_ip_list_tables() {
    sqlite3 *db;
    std::string path = DB_DIR + "/ip_list.sqlite";
    if (sqlite3_open(path.c_str(), &db) != SQLITE_OK) {
        std::cerr << "Failed to open ip_list DB\n";
        return;
    }

    const char *sql = R"sql(
        CREATE TABLE IF NOT EXISTS whitelist ( ip TEXT PRIMARY KEY );
        CREATE TABLE IF NOT EXISTS blacklist ( ip TEXT PRIMARY KEY );
    )sql";

    char *errmsg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::cerr << "Failed to create ip_list tables: " << errmsg << "\n";
        sqlite3_free(errmsg);
    }

    sqlite3_close(db);
}

static void create_api_key_table() {
    sqlite3 *db;
    std::string path = DB_DIR + "/api_keys.sqlite";
    if (sqlite3_open(path.c_str(), &db) != SQLITE_OK) {
        std::cerr << "Failed to open api_keys DB\n";
        return;
    }

    const char *sql = R"sql(
        CREATE TABLE IF NOT EXISTS api_keys (
            key TEXT PRIMARY KEY,
            role TEXT CHECK(role IN ('admin', 'write', 'read')) DEFAULT 'read',
            description TEXT DEFAULT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            expired_at DATETIME DEFAULT NULL
        );
    )sql";

    char *errmsg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::cerr << "Failed to create api_keys table: " << errmsg << "\n";
        sqlite3_free(errmsg);
    }

    sqlite3_close(db);
}

static void create_rate_limit_table() {
    sqlite3 *db;
    std::string path = DB_DIR + "/rate_limit.sqlite";
    if (sqlite3_open(path.c_str(), &db) != SQLITE_OK) {
        std::cerr << "Failed to open rate_limit DB\n";
        return;
    }

    const char *sql = R"sql(
        CREATE TABLE IF NOT EXISTS rate_limit (
            ip TEXT NOT NULL,
            endpoint TEXT NOT NULL,
            window_start TEXT NOT NULL,
            count INTEGER NOT NULL,
            PRIMARY KEY (ip, endpoint, window_start)
        );
    )sql";

    char *errmsg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::cerr << "Failed to create rate_limit table: " << errmsg << "\n";
        sqlite3_free(errmsg);
    }

    sqlite3_close(db);
}

void initialize() {
    ensure_directory_exists();
    create_access_log_table();
    create_ip_list_tables();
    create_api_key_table();
    create_rate_limit_table();
}
} // namespace init_db
