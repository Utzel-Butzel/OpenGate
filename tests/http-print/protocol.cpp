#include "HttpPrint.h"
#include "RawUsbPrinter.h"
#include <cassert>
#include <fstream>
#include <iterator>

uint32_t attached;
bool reserved, offline, usbError;
std::string printed;

namespace RawUsbPrinter {
uint32_t usbId() { return attached; }
bool availableForJob() { return !reserved && !offline; }
const char *stateReason() { return offline ? "offline" : "none"; }
void reserveForRaster(bool active) {
  assert(active != reserved);
  reserved = active;
}
bool writeRaster(const uint8_t *bytes, size_t count) {
  assert(reserved && count <= 1024);
  printed.append(reinterpret_cast<const char *>(bytes), count);
  return true;
}
bool flushRaster() { return reserved && !usbError; }
}

using namespace HttpPrint;
using SocketPtr = std::shared_ptr<Socket>;
SocketPtr connect() {
  auto s = std::make_shared<Socket>();
  WiFiServer::incoming.push_back(s);
  poll();
  return s;
}
void send(const SocketPtr &s, const std::string &data) {
  s->input.insert(s->input.end(), data.begin(), data.end());
  while (s->open && s->pos < s->input.size()) {
    auto before = s->pos;
    poll();
    assert(s->pos > before || !s->open);
  }
}
std::string response(const SocketPtr &s, int code) {
  assert(!s->open);
  std::string result(s->output.begin(), s->output.end());
  assert(result.find("HTTP/1.1 " + std::to_string(code) + " ") != std::string::npos);
  return result;
}
std::string request(const std::string &data, int code) {
  auto s = connect();
  send(s, data);
  return response(s, code);
}
int main() {
  for (auto *value : {"", "https://inventory.example", "https://a.com:8443", "http://localhost:9000", "http://127.0.0.1"})
    assert(validOrigin(value));
  for (auto *value : {"*", "null", "http://localhost.foo", "https://", "https://a/path", "https://x:0",
                      "https://x:65536", "https://x:443", "https://x:080", "https://x.", "https://x\r\nFake: a", "https://x' onclick='", "https://*.test"})
    assert(!validOrigin(value));
  const char *app = "https://inventory.example";
  assert(!listening() && !configure(true, app));
  attached = 0x04f92042;
  poll();
  assert(!listening() && !configure(true, "*"));
  assert(configure(true, app) && listening());
  const std::string key = settings().key;
  assert(key.size() == 32);
  attached = 0x04f920af;
  poll();
  assert(!listening() && !*settings().key);
  attached = 0x04f92042;
  poll();
  assert(listening() && settings().key == key);

  const std::string post = "POST /api/print/raw HTTP/1.1\r\nHost: gate.local:8080\r\n";
  const std::string preflight = "OPTIONS /api/print/raw HTTP/1.1\r\nAccess-Control-Request-Method: POST\r\n";
  const std::string origin = "Origin: https://inventory.example\r\n";
  const std::string auth = "x-opengate-key: " + key + "\r\n";
  const std::string type = "Content-Type: application/octet-stream\r\n";
  const std::string body = "Content-Length: 1\r\n\r\nx";
  auto cors = request(preflight + origin + "\r\n", 200);
  assert(cors.find("Access-Control-Allow-Origin: https://inventory.example\r\n") != std::string::npos);
  assert(cors.find("X-OpenGate-Key") != std::string::npos);
  assert(request(preflight + "Origin: null\r\n\r\n", 403).find("Allow-Origin") == std::string::npos);
  request(post + "Origin: https://inventory.example.net\r\n" + auth + type + body, 403);
  request(post + origin + type + body, 403);
  request(post + auth + auth + type + body, 403);
  const auto wrongKey = request(post + "X-OpenGate-Key: wrong\r\n" + origin + type + body, 403);
  assert(wrongKey.find("Access-Control-Allow-Origin: https://inventory.example\r\n") != std::string::npos);
  request(post + auth + body, 415);
  request(post + auth + type + "\r\n", 411);
  request(post + auth + type + "Content-Length: 0\r\n\r\n", 400);
  request(post + auth + type + "Content-Length: 3\r\n" + body, 400);
  request(post + auth + type + "Content-Length: 16777217\r\n\r\n", 413);
  request(post + auth + type + "Transfer-Encoding: chunked\r\n" + body, 400);
  request(post + std::string(800, 'a'), 431);
  offline = true;
  request(post + auth + type + body, 503);
  offline = false;
  assert(printed.empty() && !reserved);

  std::ifstream file("public/examples/ql700-62mm.bin", std::ios::binary);
  std::string job{std::istreambuf_iterator<char>(file), {}};
  assert(job.size() == 31484);
  auto s = connect();
  std::string headers = post + origin + type + auth + "Expect: 100-continue\r\nContent-Length: " +
                        std::to_string(job.size()) + "\r\n\r\n";
  for (char c : headers) send(s, std::string(1, c));
  assert(reserved);
  request(post + auth + type + body, 409);
  assert(reserved);
  for (size_t i = 0; i < job.size(); i += 1337) send(s, job.substr(i, 1337));
  auto reply = response(s, 200);
  assert(reply.find("100 Continue") != std::string::npos && reply.find("{\"transferred\":true}") != std::string::npos);
  assert(printed == job && !reserved);

  s = connect();
  send(s, headers);
  testMillis += 15001;
  poll();
  response(s, 408);
  assert(!reserved);
  usbError = true;
  request(post + auth + type + body, 502);
  usbError = false;
  assert(!reserved);

  assert(configure(true, "") && key != settings().key);
  request(post + auth + type + body, 403);
  request(preflight + origin + "\r\n", 403);
  auto newAuth = std::string("X-OpenGate-Key: ") + settings().key + "\r\n";
  request(post + newAuth + type + body, 200);
  s = connect();
  send(s, post + newAuth + type + "Content-Length: 2\r\n\r\nx");
  assert(reserved);
  assert(configure(false, "") && !listening() && !s->open && !reserved);
  attached = 0;
  poll();
  attached = 0x04f92042;
  poll();
  assert(!listening() && !*settings().key);
  puts("HTTP print settings, CORS, binary streaming and failure handling passed.");
}
