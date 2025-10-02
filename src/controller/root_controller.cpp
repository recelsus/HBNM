// vim: filetype=cpp:expandtab:ts=4:sw=4:softtabstop=4
#include <chrono>
#include <drogon/drogon.h>
#include "../db/access_log.hpp"
#include "../filters/security_middleware.hpp"
#include "../filters/ip_control.hpp"
#include "../filters/api_key_validator.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unordered_map>

using namespace drogon;

// Registers the root controller for GET /
void register_root_controller() {
    app().registerHandler("/", [](const HttpRequestPtr &req, std::function<void (const HttpResponsePtr &)> &&callback) {
        auto start = std::chrono::steady_clock::now();
        bool allowed = false;
        std::string reason;
        try {
            std::tie(allowed, reason) = security::validate_public_request(req);

            if (!allowed) {
                auto resp = HttpResponse::newHttpResponse();
                resp->setStatusCode(k403Forbidden);
                resp->setContentTypeCode(CT_TEXT_HTML);
                resp->setBody("<h1>Access Denied</h1><p>" + reason + "</p>");

                auto end = std::chrono::steady_clock::now();
                int duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
                log_db::insert(req, false, reason, duration);

                callback(resp);
                return;
            }

            // Optional: require read-level API key for GET / when enabled
            bool whitelisted = ip_control::is_whitelisted(req->getPeerAddr().toIp());
            bool require_read = false;
            if (const char* rr = std::getenv("ROOT_REQUIRE_READ")) require_read = (std::string(rr) == "1");
            if (require_read && !whitelisted) {
                const std::string api_key = req->getHeader("X-API-KEY");
                auto role = api_validator::get_api_key_role(api_key);
                if (!role.has_value() || (role.value() != "admin" && role.value() != "write" && role.value() != "read")) {
                    auto r = HttpResponse::newHttpResponse();
                    r->setStatusCode(k403Forbidden);
                    r->setContentTypeCode(CT_TEXT_HTML);
                    r->setBody("<h1>Access Denied</h1><p>read role required</p>");
                    auto end2 = std::chrono::steady_clock::now();
                    int dur2 = std::chrono::duration_cast<std::chrono::milliseconds>(end2 - start).count();
                    log_db::insert(req, false, "root requires read", dur2);
                    return callback(r);
                }
            }

            // Decide precedence between proxy and doc_root
            auto prefer_proxy = true;
            if (const char* pp = std::getenv("PROXY_PREFER")) prefer_proxy = (std::string(pp) == "1");
            std::string proxy_url; if (const char* p = std::getenv("PROXY_URL")) proxy_url = p;
            std::string doc_root; if (const char* d = std::getenv("DOC_ROOT")) doc_root = d;

            auto try_proxy = [&](auto on_fail){
                if (proxy_url.empty()) return on_fail();
                auto client = drogon::HttpClient::newHttpClient(proxy_url);
                auto prox_req = drogon::HttpRequest::newHttpRequest();
                prox_req->setMethod(drogon::Get);
                prox_req->setPath("/");
                client->sendRequest(prox_req, [callback, on_fail, doc_root](ReqResult r, const HttpResponsePtr &pr) {
                    if (r == ReqResult::Ok && pr) return callback(pr);
                    // Serve custom 502 error page if exists
                    if (!doc_root.empty()) {
                        std::filesystem::path p1 = std::filesystem::path(doc_root) / "502.html";
                        std::filesystem::path p2 = std::filesystem::path(doc_root) / "error/502.html";
                        if (std::filesystem::exists(p1) || std::filesystem::exists(p2)) {
                            std::filesystem::path pe = std::filesystem::exists(p1) ? p1 : p2;
                            std::ifstream ifs(pe, std::ios::binary);
                            std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                            auto resp = HttpResponse::newHttpResponse();
                            resp->setStatusCode(k502BadGateway);
                            resp->setContentTypeCode(CT_TEXT_HTML);
                            resp->setBody(std::move(body));
                            return callback(resp);
                        }
                    }
                    on_fail();
                });
            };

            auto try_doc_root = [&](){
                if (!doc_root.empty()) {
                    std::filesystem::path p = std::filesystem::path(doc_root) / "index.html";
                    if (std::filesystem::exists(p) && std::filesystem::is_regular_file(p)) {
                        std::ifstream ifs(p, std::ios::binary);
                        std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                        auto resp = HttpResponse::newHttpResponse();
                        resp->setStatusCode(k200OK);
                        resp->setContentTypeCode(CT_TEXT_HTML);
                        resp->setBody(std::move(body));
                        return callback(resp);
                    }
                }
                // Try custom 404 page
                if (!doc_root.empty()) {
                    std::filesystem::path p1 = std::filesystem::path(doc_root) / "404.html";
                    std::filesystem::path p2 = std::filesystem::path(doc_root) / "error/404.html";
                    if (std::filesystem::exists(p1) || std::filesystem::exists(p2)) {
                        std::filesystem::path pe = std::filesystem::exists(p1) ? p1 : p2;
                        std::ifstream ifs(pe, std::ios::binary);
                        std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                        auto resp = HttpResponse::newHttpResponse();
                        resp->setStatusCode(k404NotFound);
                        resp->setContentTypeCode(CT_TEXT_HTML);
                        resp->setBody(std::move(body));
                        return callback(resp);
                    }
                }
                auto resp = HttpResponse::newHttpResponse();
                resp->setStatusCode(k404NotFound);
                resp->setContentTypeCode(CT_TEXT_HTML);
                resp->setBody("<h1>Not Found</h1><p>No proxy nor index.html</p>");
                callback(resp);
            };

            if (prefer_proxy) {
                return try_proxy(try_doc_root);
            } else {
                // Prefer doc root, then proxy
                if (!doc_root.empty()) {
                    std::filesystem::path p = std::filesystem::path(doc_root) / "index.html";
                    if (std::filesystem::exists(p) && std::filesystem::is_regular_file(p)) {
                        std::ifstream ifs(p, std::ios::binary);
                        std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                        auto resp = HttpResponse::newHttpResponse();
                        resp->setStatusCode(k200OK);
                        resp->setContentTypeCode(CT_TEXT_HTML);
                        resp->setBody(std::move(body));
                        callback(resp);
                        return;
                    }
                }
                return try_proxy(try_doc_root);
            }

            // The code flow above returns; keep fallback minimal if it reaches here
            auto resp = HttpResponse::newHttpResponse();
            resp->setStatusCode(k404NotFound);
            resp->setContentTypeCode(CT_TEXT_HTML);
            resp->setBody("<h1>Not Found</h1>");
            callback(resp);

            auto end = std::chrono::steady_clock::now();
            int duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

            log_db::insert(req, true, "allowed via default", duration);
        } catch (const std::exception &e) {
            auto resp = HttpResponse::newHttpResponse();
            resp->setStatusCode(k500InternalServerError);
            resp->setContentTypeCode(CT_TEXT_HTML);
            resp->setBody(std::string("Internal Server error: ") + e.what());

            auto end = std::chrono::steady_clock::now();
            int duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
            log_db::insert(req, false, "Internal Server Error: " + std::string(e.what()), duration);

            callback(resp);
        }
    });

    // Serve any path from doc_root or proxy when configured
    app().registerHandler("/{path:.+}", [](const HttpRequestPtr &req,
                                            std::function<void (const HttpResponsePtr &)> &&callback,
                                            const std::string &rel_path) {
        auto start = std::chrono::steady_clock::now();

        bool prefer_proxy = true; if (const char* pp = std::getenv("PROXY_PREFER")) prefer_proxy = (std::string(pp) == "1");
        std::string proxy_url; if (const char* p = std::getenv("PROXY_URL")) proxy_url = p;
        std::string doc_root; if (const char* d = std::getenv("DOC_ROOT")) doc_root = d;

        auto send_proxy = [&](){
            if (proxy_url.empty()) return false;
            auto client = drogon::HttpClient::newHttpClient(proxy_url);
            auto prox_req = drogon::HttpRequest::newHttpRequest();
            prox_req->setMethod(drogon::Get);
            prox_req->setPath("/" + rel_path);
            client->sendRequest(prox_req, [callback, doc_root](ReqResult r, const HttpResponsePtr &pr) {
                if (r == ReqResult::Ok && pr) return callback(pr);
                // Serve custom 502 page if available
                if (!doc_root.empty()) {
                    std::filesystem::path p1 = std::filesystem::path(doc_root) / "502.html";
                    std::filesystem::path p2 = std::filesystem::path(doc_root) / "error/502.html";
                    if (std::filesystem::exists(p1) || std::filesystem::exists(p2)) {
                        std::filesystem::path pe = std::filesystem::exists(p1) ? p1 : p2;
                        std::ifstream ifs(pe, std::ios::binary);
                        std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                        auto resp = HttpResponse::newHttpResponse();
                        resp->setStatusCode(k502BadGateway);
                        resp->setContentTypeCode(CT_TEXT_HTML);
                        resp->setBody(std::move(body));
                        return callback(resp);
                    }
                }
                auto r2 = HttpResponse::newHttpResponse();
                r2->setStatusCode(k502BadGateway);
                r2->setContentTypeCode(CT_TEXT_HTML);
                r2->setBody("<h1>Bad Gateway</h1><p>Proxy unavailable</p>");
                callback(r2);
            });
            return true;
        };

        auto send_docroot = [&](){
            if (doc_root.empty()) return false;
            // naive traversal guard
            if (rel_path.find("..") != std::string::npos) {
                auto r = HttpResponse::newHttpResponse();
                r->setStatusCode(k400BadRequest);
                r->setContentTypeCode(CT_TEXT_PLAIN);
                r->setBody("Bad request");
                callback(r);
                return true;
            }
            std::filesystem::path p = std::filesystem::path(doc_root) / rel_path;
            if (std::filesystem::exists(p) && std::filesystem::is_regular_file(p)) {
                std::ifstream ifs(p, std::ios::binary);
                std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                auto ext = p.extension().string();
                auto resp = HttpResponse::newHttpResponse();
                resp->setStatusCode(k200OK);
                // conservative set of common static content types
                if (ext == ".html" || ext == ".htm") resp->setContentTypeCode(CT_TEXT_HTML);
                else if (ext == ".css") resp->setContentTypeCode(CT_TEXT_CSS);
                else if (ext == ".js") resp->setContentTypeString("application/javascript");
                else if (ext == ".json") resp->setContentTypeCode(CT_APPLICATION_JSON);
                else if (ext == ".png") resp->setContentTypeCode(CT_IMAGE_PNG);
                else if (ext == ".jpg" || ext == ".jpeg") resp->setContentTypeCode(CT_IMAGE_JPG);
                else if (ext == ".gif") resp->setContentTypeCode(CT_IMAGE_GIF);
                else if (ext == ".svg") resp->setContentTypeCode(CT_IMAGE_SVG_XML);
                else if (ext == ".ico") resp->setContentTypeCode(CT_IMAGE_XICON);
                else if (ext == ".txt") resp->setContentTypeCode(CT_TEXT_PLAIN);
                else if (ext == ".webp") resp->setContentTypeString("image/webp");
                else if (ext == ".mp4") resp->setContentTypeString("video/mp4");
                else if (ext == ".mp3") resp->setContentTypeString("audio/mpeg");
                else if (ext == ".wav") resp->setContentTypeString("audio/wav");
                else if (ext == ".ogg") resp->setContentTypeString("audio/ogg");
                else if (ext == ".woff") resp->setContentTypeString("font/woff");
                else if (ext == ".woff2") resp->setContentTypeString("font/woff2");
                else if (ext == ".ttf") resp->setContentTypeString("font/ttf");
                else if (ext == ".otf") resp->setContentTypeString("font/otf");
                else if (ext == ".eot") resp->setContentTypeString("application/vnd.ms-fontobject");
                else if (ext == ".pdf") resp->setContentTypeString("application/pdf");
                else if (ext == ".xml") resp->setContentTypeString("application/xml");
                else if (ext == ".csv") resp->setContentTypeString("text/csv");
                else resp->setContentTypeCode(CT_APPLICATION_OCTET_STREAM);
                resp->setBody(std::move(body));
                callback(resp);
                auto end = std::chrono::steady_clock::now();
                int duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
                log_db::insert(req, true, "served static file", duration);
                return true;
            }
            // custom 404 page
            std::filesystem::path p1 = std::filesystem::path(doc_root) / "404.html";
            std::filesystem::path p2 = std::filesystem::path(doc_root) / "error/404.html";
            if (std::filesystem::exists(p1) || std::filesystem::exists(p2)) {
                std::filesystem::path pe = std::filesystem::exists(p1) ? p1 : p2;
                std::ifstream ifs(pe, std::ios::binary);
                std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
                auto r = HttpResponse::newHttpResponse();
                r->setStatusCode(k404NotFound);
                r->setContentTypeCode(CT_TEXT_HTML);
                r->setBody(std::move(body));
                callback(r);
                return true;
            }
            return false;
        };

        if (prefer_proxy) {
            if (send_proxy()) return; // async path
            if (send_docroot()) return;
        } else {
            if (send_docroot()) return;
            if (send_proxy()) return; // async path
        }

        auto r = HttpResponse::newHttpResponse();
        r->setStatusCode(k404NotFound);
        r->setContentTypeCode(CT_TEXT_HTML);
        r->setBody("<h1>Not Found</h1><p>File not found</p>");
        callback(r);
    }, {Get});
}
