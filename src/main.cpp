// vim: filetype=cpp:expandtab:ts=4:sw=4:softtabstop=4
#include <drogon/drogon.h>
#include "db/initialize.hpp"
#include <json/json.h>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <cstdlib>
#include "filters/allowed_origins.hpp"
#ifdef __linux__
#include <unistd.h>
#endif

// Forward declaration for controller registration
void register_root_controller(); // controller/root_controller.cpp
void register_log_controller();  // controller/log_view_controller.cpp

// Resolves executable directory on Linux; falls back to current path elsewhere
static std::filesystem::path executable_dir() {
#ifdef __linux__
    char buf[4096]{};
    ssize_t len = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        std::filesystem::path p(std::string(buf, static_cast<size_t>(len)));
        return p.parent_path();
    }
#endif
    return std::filesystem::current_path();
}

// Simple argv parser for --config, --port/-p, --allow-origin, --rate-limit
struct cli_options {
    std::optional<std::string> config_path;
    std::optional<int> port;
    std::set<std::string> allow_origins;
    std::optional<bool> rate_limit_enabled;
    std::optional<std::string> proxy_url;
    std::optional<bool> root_require_read;
    std::optional<std::string> doc_root;
    std::optional<bool> proxy_prefer;
};

static cli_options parse_cli(int argc, char* argv[]) {
    cli_options opt;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](void) -> const char* { return (i + 1 < argc) ? argv[++i] : nullptr; };
        if (a == "--config") {
            if (const char* v = next()) opt.config_path = std::string(v);
        } else if (a == "--port" || a == "-p") {
            if (const char* v = next()) opt.port = std::atoi(v);
        } else if (a == "--allow-origin") {
            if (const char* v = next()) opt.allow_origins.insert(std::string(v));
        } else if (a == "--rate-limit") {
            if (const char* v = next()) {
                std::string s(v);
                for (auto &ch : s) ch = static_cast<char>(::tolower(ch));
                if (s == "on" || s == "1" || s == "true") opt.rate_limit_enabled = true;
                else if (s == "off" || s == "0" || s == "false") opt.rate_limit_enabled = false;
            }
        } else if (a == "--proxy-url" || a == "--proxy") {
            if (const char* v = next()) opt.proxy_url = std::string(v);
        } else if (a == "--root-require-read") {
            if (const char* v = next()) {
                std::string s(v);
                for (auto &ch : s) ch = static_cast<char>(::tolower(ch));
                if (s == "on" || s == "1" || s == "true") opt.root_require_read = true;
                else if (s == "off" || s == "0" || s == "false") opt.root_require_read = false;
            }
        } else if (a == "--doc-root") {
            if (const char* v = next()) opt.doc_root = std::string(v);
        } else if (a == "--proxy-prefer") {
            if (const char* v = next()) {
                std::string s(v);
                for (auto &ch : s) ch = static_cast<char>(::tolower(ch));
                if (s == "on" || s == "1" || s == "true") opt.proxy_prefer = true;
                else if (s == "off" || s == "0" || s == "false") opt.proxy_prefer = false;
            }
        }
    }
    return opt;
}

// Loads server.json if exists
static Json::Value load_config_json(const std::filesystem::path& p) {
    Json::Value root;
    std::ifstream ifs(p);
    if (ifs) {
        Json::CharReaderBuilder b;
        std::string errs;
        if (!Json::parseFromStream(b, ifs, &root, &errs)) {
            root = Json::Value{}; // ignore parse error and use defaults
        }
    }
    return root;
}

int main(int argc, char* argv[]) {
    auto opt = parse_cli(argc, argv);

    // Resolve config path
    std::filesystem::path cfg_path;
    if (opt.config_path) {
        cfg_path = *opt.config_path;
    } else {
        cfg_path = executable_dir() / "config" / "server.json";
    }
    Json::Value cfg = load_config_json(cfg_path);

    // Configure allowed origins: config + env + cli
    std::set<std::string> origins;
    if (cfg.isMember("allowed_origins") && cfg["allowed_origins"].isArray()) {
        for (const auto &v : cfg["allowed_origins"]) if (v.isString()) origins.insert(v.asString());
    }
    if (const char* env = std::getenv("ALLOWED_ORIGINS")) {
        std::string s(env);
        size_t pos = 0;
        while (true) {
            size_t comma = s.find(',', pos);
            std::string item = s.substr(pos, comma == std::string::npos ? std::string::npos : (comma - pos));
            if (!item.empty()) origins.insert(item);
            if (comma == std::string::npos) break; else pos = comma + 1;
        }
    }
    origins.insert(opt.allow_origins.begin(), opt.allow_origins.end());
    if (!origins.empty()) {
        std::string joined;
        for (const auto &o : origins) {
            if (!joined.empty()) joined.push_back(',');
            joined += o;
        }
        setenv("ALLOWED_ORIGINS", joined.c_str(), 1);
    }
    // Load allowed origins into memory set used by filters
    config::load_allowed_origins();

    // Rate limit enabled: CLI > ENV > config > default(true)
    if (opt.rate_limit_enabled.has_value()) {
        setenv("RATE_LIMIT_ENABLED", opt.rate_limit_enabled.value() ? "1" : "0", 1);
    } else if (const char* env = std::getenv("RATE_LIMIT_ENABLED")) {
        // keep
        (void)env;
    } else if (cfg.isMember("rate_limit") && cfg["rate_limit"].isMember("enabled")) {
        bool enabled = cfg["rate_limit"]["enabled"].asBool();
        setenv("RATE_LIMIT_ENABLED", enabled ? "1" : "0", 1);
    }
    // Rate limit detailed thresholds from config (if provided)
    if (cfg.isMember("rate_limit")) {
        const auto &rl = cfg["rate_limit"];
        if (rl.isMember("public")) {
            const auto &p = rl["public"];
            if (p.isMember("max")) setenv("RATE_LIMIT_PUBLIC_MAX", std::to_string(p["max"].asInt()).c_str(), 1);
            if (p.isMember("window_seconds")) setenv("RATE_LIMIT_PUBLIC_WINDOW", std::to_string(p["window_seconds"].asInt()).c_str(), 1);
        }
        if (rl.isMember("api")) {
            const auto &a = rl["api"];
            if (a.isMember("max")) setenv("RATE_LIMIT_API_MAX", std::to_string(a["max"].asInt()).c_str(), 1);
            if (a.isMember("window_seconds")) setenv("RATE_LIMIT_API_WINDOW", std::to_string(a["window_seconds"].asInt()).c_str(), 1);
        }
    }

    // DB query limits
    if (cfg.isMember("db_query")) {
        const auto &dq = cfg["db_query"];
        if (dq.isMember("timeout_ms")) setenv("DB_QUERY_TIMEOUT_MS", std::to_string(dq["timeout_ms"].asInt()).c_str(), 1);
        if (dq.isMember("max_rows")) setenv("DB_QUERY_MAX_ROWS", std::to_string(dq["max_rows"].asInt()).c_str(), 1);
    }

    // Proxy URL: CLI > ENV > config > default("")
    std::string proxy_url;
    if (opt.proxy_url) proxy_url = *opt.proxy_url;
    else if (const char* env = std::getenv("PROXY_URL")) proxy_url = env;
    else if (cfg.isMember("proxy_url") && cfg["proxy_url"].isString()) proxy_url = cfg["proxy_url"].asString();
    if (!proxy_url.empty()) setenv("PROXY_URL", proxy_url.c_str(), 1);

    // Root require read: CLI > ENV > config > default(false)
    if (opt.root_require_read.has_value()) {
        setenv("ROOT_REQUIRE_READ", opt.root_require_read.value() ? "1" : "0", 1);
    } else if (const char* env = std::getenv("ROOT_REQUIRE_READ")) {
        (void)env;
    } else if (cfg.isMember("root_require_read")) {
        bool rr = cfg["root_require_read"].asBool();
        setenv("ROOT_REQUIRE_READ", rr ? "1" : "0", 1);
    }

    // Doc root: CLI > ENV > config > default("")
    std::string doc_root;
    if (opt.doc_root) doc_root = *opt.doc_root;
    else if (const char* env = std::getenv("DOC_ROOT")) doc_root = env;
    else if (cfg.isMember("doc_root") && cfg["doc_root"].isString()) doc_root = cfg["doc_root"].asString();
    if (!doc_root.empty()) setenv("DOC_ROOT", doc_root.c_str(), 1);

    // Proxy preference: CLI > ENV > config > default(true)
    if (opt.proxy_prefer.has_value()) {
        setenv("PROXY_PREFER", opt.proxy_prefer.value() ? "1" : "0", 1);
    } else if (const char* env = std::getenv("PROXY_PREFER")) {
        (void)env;
    } else if (cfg.isMember("proxy_prefer")) {
        bool pp = cfg["proxy_prefer"].asBool();
        setenv("PROXY_PREFER", pp ? "1" : "0", 1);
    }
    init_db::initialize();

    // Register controllers
    register_root_controller();
    register_log_controller();

    // Compute port precedence: CLI > ENV > config > default(8080)
    int port = 8080;
    if (opt.port) port = *opt.port;
    else if (const char* env = std::getenv("PORT")) port = std::atoi(env);
    else if (cfg.isMember("port")) port = cfg["port"].asInt();

    std::cout << "Starting HBNM server on port " << port << "\n";
    drogon::app()
        .addListener("0.0.0.0", static_cast<uint16_t>(port))
        .run();

    return 0;
}
