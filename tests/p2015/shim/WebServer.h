#pragma once
#include <cstddef>
constexpr int HTTP_GET = 1;
class WebServer {
 public:
  void on(const char *, int, void (*)()) {}
  void send_P(int, const char *, const char *, size_t) {}
};
