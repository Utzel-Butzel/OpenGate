#include "HttpPrint.h"
#include "RawUsbPrinter.h"
#include <Preferences.h>
#include <algorithm>
#include <cstring>
#include <strings.h>

namespace HttpPrint {
// Only a serialized origin can be reflected in the setup page and CORS headers.
// Empty permits non-browser clients only.
bool validOrigin(const char *origin) {
  if (!*origin) return true;
  if (strlen(origin) >= sizeof(Settings::origin)) return false;
  const bool https = !strncmp(origin, "https://", 8);
  if (!https && strncmp(origin, "http://", 7)) return false;
  const char *host = origin + (https ? 8 : 7);
  const char *p = host;
  for (; *p && *p != ':'; ++p) {
    if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) continue;
    if (p == host || p[-1] == '.' || (*p != '-' && *p != '.')) return false;
    if (*p == '.' && p[-1] == '-') return false;
  }
  if (p == host || p[-1] == '-' || p[-1] == '.') return false;
  if (!https && !((p - host == 9 && !strncmp(host, "localhost", 9)) ||
                  (p - host == 9 && !strncmp(host, "127.0.0.1", 9)))) return false;
  if (!*p) return true;
  if (p[1] == '0') return false;
  unsigned port = 0;
  while (*++p) {
    if (*p < '0' || *p > '9') return false;
    port = port * 10 + (*p - '0');
    if (port > 65535) return false;
  }
  return port && port != (https ? 443u : 80u);
}

namespace {
WiFiServer server(8080);
Settings config{};
char device[9];
constexpr uint32_t maxBytes = 16 * 1024 * 1024;

// Parse one bounded request per connection. Arduino WebServer buffers raw
// request bodies, so keep the binary stream on a dedicated socket instead.
struct Session {
  WiFiClient client;
  bool active = false, ownsPrinter = false;
  bool options, first, cors, hasKey, authorized, binary, hasLength, expectContinue;
  size_t used, headerBytes;
  uint32_t remaining, started, activity;
  char line[768];

  void close() {
    if (active) client.stop();
    if (ownsPrinter) RawUsbPrinter::reserveForRaster(false);
    ownsPrinter = active = false;
  }

  void reply(int code, const char *body) {
    client.printf("HTTP/1.1 %d %s\r\nConnection: close\r\nCache-Control: no-store\r\n"
                  "Content-Type: application/json\r\nContent-Length: %u\r\n",
                  code, code == 200 ? "OK" : "Error", unsigned(strlen(body)));
    if (cors) {
      client.printf("Access-Control-Allow-Origin: %s\r\nVary: Origin\r\n", config.origin);
      if (options) client.print("Access-Control-Allow-Methods: POST\r\n"
                                "Access-Control-Allow-Headers: Content-Type, X-OpenGate-Key\r\n");
    }
    client.print("\r\n");
    client.print(body);
    close();
  }

  void badRequest() { reply(400, "{\"error\":\"invalid_request\"}"); }
  void forbidden() { reply(403, "{\"error\":\"forbidden\"}"); }

  void startBody() {
    if (options) {
      if (!cors) return forbidden();
      return reply(200, "{}");
    }
    if (!authorized) return forbidden();
    if (!binary) return reply(415, "{\"error\":\"expected_octet_stream\"}");
    if (!hasLength) return reply(411, "{\"error\":\"length_required\"}");
    if (!remaining) return badRequest();
    if (strcmp(RawUsbPrinter::stateReason(), "none"))
      return reply(503, "{\"error\":\"printer_unavailable\"}");
    if (!RawUsbPrinter::availableForJob()) return reply(409, "{\"error\":\"busy\"}");
    RawUsbPrinter::reserveForRaster(true);
    ownsPrinter = true;
    if (expectContinue) client.print("HTTP/1.1 100 Continue\r\n\r\n");
  }

  void header() {
    if (first) {
      first = false;
      options = !strcmp(line, "OPTIONS /api/print/raw HTTP/1.1");
      if (!options && strcmp(line, "POST /api/print/raw HTTP/1.1"))
        reply(404, "{\"error\":\"unknown_endpoint\"}");
      return;
    }
    if (!*line) return startBody();
    char *value = strchr(line, ':');
    if (!value || value == line) return badRequest();
    *value++ = 0;
    for (const char *p = line; *p; ++p)
      if (!isalnum((unsigned char)*p) && *p != '-') return badRequest();
    while (*value == ' ' || *value == '\t') ++value;
    if (!strcasecmp(line, "Origin")) {
      if (cors || !*config.origin || strcmp(config.origin, value)) return forbidden();
      cors = true;
    } else if (!strcasecmp(line, "X-OpenGate-Key")) {
      // Chrome may send the key before Origin. Wait for all headers so the
      // permitted app can read a 403 even when its key has been revoked.
      authorized = !hasKey && !strcmp(config.key, value);
      hasKey = true;
    } else if (!strcasecmp(line, "Content-Type")) {
      if (binary || strcasecmp(value, "application/octet-stream"))
        return reply(415, "{\"error\":\"expected_octet_stream\"}");
      binary = true;
    } else if (!strcasecmp(line, "Content-Length")) {
      if (hasLength || !*value) return badRequest();
      hasLength = true;
      for (; *value; ++value) {
        if (*value < '0' || *value > '9') return badRequest();
        remaining = remaining * 10 + (*value - '0');
        if (remaining > maxBytes) return reply(413, "{\"error\":\"too_large\"}");
      }
    } else if (!strcasecmp(line, "Transfer-Encoding") || !strcasecmp(line, "Content-Encoding")) {
      return badRequest();
    } else if (!strcasecmp(line, "Expect")) {
      if (strcasecmp(value, "100-continue")) return badRequest();
      expectContinue = true;
    }
  }

  void poll() {
    if (!active) {
      client = server.accept();
      if (!client) return;
      active = first = true;
      options = cors = hasKey = authorized = binary = hasLength = expectContinue = false;
      used = headerBytes = remaining = 0;
      started = activity = millis();
    }
    int ready = client.available();
    if (ready <= 0 && !client.connected()) return close();
    if (millis() - activity >= 15000 || millis() - started >= (ownsPrinter ? 300000u : 10000u))
      return reply(408, "{\"error\":\"timeout\"}");
    if (ready <= 0) return;
    activity = millis();
    if (ownsPrinter) {
      uint8_t bytes[1024];
      size_t count = std::min<size_t>(remaining, std::min<size_t>(ready, sizeof(bytes)));
      int n = client.read(bytes, count);
      if (n <= 0) return close();
      remaining -= n;
      if (!RawUsbPrinter::writeRaster(bytes, n) || (!remaining && !RawUsbPrinter::flushRaster()))
        return reply(502, "{\"error\":\"usb_transfer_failed\"}");
      if (!remaining) reply(200, "{\"transferred\":true}");
      return;
    }
    while (ready-- > 0) {
      int c = client.read();
      if (++headerBytes > 4096 || used == sizeof(line) - 1)
        return reply(431, "{\"error\":\"headers_too_large\"}");
      if (c == '\n') {
        if (!used || line[used - 1] != '\r') return badRequest();
        line[used - 1] = 0;
        used = 0;
        header();
        if (!active || ownsPrinter) return;
      } else {
        if ((used && line[used - 1] == '\r') || c > 126 ||
            (c < 32 && c != '\t' && c != '\r')) return badRequest();
        line[used++] = char(c);
      }
    }
  }
};

Session sessions[2];

void stop() {
  for (auto &session : sessions) session.close();
  if (server) server.end();
  config = {};
}

void loadModel(uint32_t id) {
  stop();
  device[0] = 0;
  if (!id) return;
  snprintf(device, sizeof(device), "%08lx", (unsigned long)id);
  Preferences prefs;
  Settings stored{};
  if (prefs.begin("http-print", true) && prefs.getBytesLength(device) == sizeof(stored) &&
      prefs.getBytes(device, &stored, sizeof(stored)) == sizeof(stored) &&
      !stored.key[32] && strspn(stored.key, "0123456789abcdef") == 32 &&
      !stored.origin[sizeof(stored.origin)-1] && validOrigin(stored.origin)) {
    config = stored;
    server.begin();
  }
}
}

const char *model() { return device; }
const Settings &settings() { return config; }
bool listening() { return bool(server); }

bool configure(bool enable, const char *origin) {
  if (!*device || !validOrigin(origin)) return false;
  Preferences prefs;
  if (!prefs.begin("http-print")) return false;
  if (!enable) {
    if (prefs.isKey(device) && !prefs.remove(device)) return false;
    stop();
    return true;
  }
  Settings next{};
  strcpy(next.origin, origin);
  for (size_t i = 0; i < 32; i += 8)
    snprintf(next.key + i, 9, "%08lx", (unsigned long)esp_random());
  if (!server) server.begin();
  if (!server) return false;
  if (prefs.putBytes(device, &next, sizeof(next)) != sizeof(next)) {
    if (!*config.key) stop();
    return false;
  }
  for (auto &session : sessions) session.close();
  config = next;
  return true;
}

void poll() {
  static uint32_t last;
  uint32_t id = RawUsbPrinter::usbId();
  if (last != id) {
    last = id;
    loadModel(id);
  }
  if (server) for (auto &session : sessions) session.poll();
}
}
