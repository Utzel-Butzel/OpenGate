#pragma once
#include <cassert>
#include <cstdint>
#include <functional>
#include <map>
#include <string>

// Small Arduino surface for exercising the actual route callbacks on a host.
struct String : std::string {
  using std::string::string;
  String(const std::string &value) : std::string(value) {}
  bool reserve(size_t n) { std::string::reserve(n); return true; }
  bool isEmpty() const { return empty(); }
  void concat(char c) { push_back(c); }
  void replace(const std::string &from, const std::string &to) {
    size_t pos;
    while ((pos = find(from)) != npos) std::string::replace(pos, from.size(), to);
  }
};
inline String operator+(const String &s, uint32_t n) {
  return std::string(s) + std::to_string(n);
}

enum Method { HTTP_GET, HTTP_POST };
class WebServer {
 public:
  explicit WebServer(int = 80) {}
  std::map<std::pair<Method, String>, std::function<void()>> routes;
  std::map<String, String> headers;
  String form, auth, type, body;
  int code = 0;
  void begin() {}
  void handleClient() {}
  void on(String path, Method method, std::function<void()> fn) {
    routes[{method, path}] = fn;
  }
  void collectHeaders(const char **names, int n) {
    assert(n == 1 && String(*names) == "X-OpenGate");
  }
  std::map<String, String> fields;
  int args() { return fields.size(); }
  String arg(String key) {
    if (key == "text") return form;
    return fields.count(key) ? fields.at(key) : String{};
  }
  String header(String key) { assert(key == "X-OpenGate"); return auth; }
  void sendHeader(String key, String value) { headers[key] = value; }
  void send(int status, String mime = "", String data = "") {
    code = status;
    type = mime;
    body = data;
  }
  void send_P(int status, String mime, String data) { send(status, mime, data); }
};
