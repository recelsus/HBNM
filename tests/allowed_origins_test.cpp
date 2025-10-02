#include "filters/allowed_origins.hpp"
#include <cstdlib>
#include <iostream>

int main() {
  // Set allowed origins
  setenv("ALLOWED_ORIGINS", "http://example.com, https://sub.example.com, plain.com", 1);
  config::load_allowed_origins();

  auto ok = true;
  ok = ok && config::is_allowed_origin("http://example.com");
  ok = ok && config::is_allowed_origin("https://sub.example.com/path");
  ok = ok && config::is_allowed_origin("http://plain.com");
  ok = ok && !config::is_allowed_origin("http://evil.com");

  if (!ok) {
    std::cerr << "allowed_origins_test failed" << std::endl;
    return 1;
  }
  return 0;
}

