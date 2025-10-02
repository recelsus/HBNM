// Simple JSON response helpers for APIs
#pragma once
#include <drogon/HttpResponse.h>
#include <json/json.h>
#include <string>

namespace api_response {

// Creates a 200 OK JSON response with { ok: true, data }
inline drogon::HttpResponsePtr json_ok(const Json::Value &data) {
  Json::Value root(Json::objectValue);
  root["ok"] = true;
  root["data"] = data;
  auto resp = drogon::HttpResponse::newHttpJsonResponse(root);
  resp->setStatusCode(drogon::k200OK);
  return resp;
}

// Creates an error JSON response with { ok: false, error: { code, message } }
inline drogon::HttpResponsePtr json_error(drogon::HttpStatusCode status,
                                          const std::string &code,
                                          const std::string &message) {
  Json::Value root(Json::objectValue);
  Json::Value err(Json::objectValue);
  root["ok"] = false;
  err["code"] = code;
  err["message"] = message;
  root["error"] = err;
  auto resp = drogon::HttpResponse::newHttpJsonResponse(root);
  resp->setStatusCode(status);
  return resp;
}

// Convenience builders for common cases
inline drogon::HttpResponsePtr unauthorized() {
  return json_error(drogon::k401Unauthorized, "unauthorized", "Unauthorized");
}

inline drogon::HttpResponsePtr forbidden() {
  return json_error(drogon::k403Forbidden, "forbidden", "Forbidden");
}

inline drogon::HttpResponsePtr bad_request(const std::string &msg) {
  return json_error(drogon::k400BadRequest, "bad_request", msg);
}

inline drogon::HttpResponsePtr not_found(const std::string &msg) {
  return json_error(drogon::k404NotFound, "not_found", msg);
}

inline drogon::HttpResponsePtr method_not_allowed() {
  return json_error(drogon::k405MethodNotAllowed, "method_not_allowed", "Method Not Allowed");
}

inline drogon::HttpResponsePtr server_error(const std::string &msg) {
  return json_error(drogon::k500InternalServerError, "server_error", msg);
}

inline drogon::HttpResponsePtr query_timeout() {
  return json_error(drogon::k408RequestTimeout, "query_timeout", "Query timeout");
}

inline drogon::HttpResponsePtr result_limit_exceeded() {
  return json_error(drogon::k400BadRequest, "result_limit_exceeded", "Result limit exceeded");
}

} // namespace api_response
