#include "FtdiBridge.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <GateImprov.h>
#include <UsbInstrument.h>
#include <atomic>
#include <fcntl.h>
#include <esp_timer.h>
#include <lwip/sockets.h>
#include "Ftdi.h"

namespace FtdiBridge {
constexpr uint16_t port = 8880;
WebServer web(80);
std::atomic<const char *> state{"Waiting for USB"};
std::atomic<uint32_t> requested{0}, configured{0}, received{0}, sent{0};
// Socket ownership stays with the USB task, including disconnects.
int listener = -1, peer = -1;
uint8_t step;
uint32_t setting;
uint8_t pending[62];
size_t queued;

void release(int &fd) {
  if (fd >= 0) close(fd);
  fd = -1;
}

void disconnect() {
  release(peer);
  queued = 0;
  state = "Waiting for TCP client";
}

void offline(const char *reason) {
  disconnect();
  release(listener);
  configured = 0;
  state = reason;
}

bool acceptDevice(uint16_t vid, uint16_t pid) { return vid == 0x0403 && pid == 0x6001; }

void connected() {
  step = 0;
  setting = requested.load();
  received = sent = 0;
  state = "Configuring FT232R";
}

void configure() {
  uint32_t div = Ftdi::divisor(setting);
  switch (step++) {
    case 0:
      Instrument::control(0x40, 0, 0, 0);
      break;  // reset and flush
    case 1:
      Instrument::control(0x40, 2, 0, 0);
      break;  // no flow control
    case 2:
      Instrument::control(0x40, 4, 8, 0);
      break;  // 8N1
    case 3:
      Instrument::control(0x40, 3, uint16_t(div), uint16_t(div >> 16));
      break;
    case 4:
      Instrument::control(0x40, 9, 4, 0);
      break;  // 4 ms latency timer
    default:
      configured = setting;
      state = "Waiting for TCP client";
      break;
  }
}

bool nonblocking(int fd) {
  int flags = fcntl(fd, F_GETFL, 0);
  return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

void listenForClient() {
  static int64_t retryAt = 0;
  int64_t now = esp_timer_get_time();
  if (now < retryAt) return;
  retryAt = now + 1000000;
  listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (listener < 0) {
    state = "TCP socket unavailable";
    return;
  }
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  int yes = 1;
  setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  if (!nonblocking(listener) || bind(listener, (sockaddr *)&address, sizeof(address)) ||
      listen(listener, 1)) {
    release(listener);
    state = "Retrying TCP listener";
  } else
    state = "Waiting for TCP client";
}

void input(const uint8_t *bytes, size_t n) {
  // IN transfers are exactly one USB packet, including modem and line status.
  if (peer < 0) return;
  queued = Ftdi::payload(n);
  if (queued) memcpy(pending, bytes + 2, queued);
}

void tick() {
  if (Instrument::writing()) return;
  if (setting != requested.load()) {
    disconnect();
    configured = 0;
    connected();
  }
  if (!configured.load()) {
    configure();
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    if (peer >= 0) disconnect();
    release(listener);
    state = "Waiting for Wi-Fi";
    return;
  }
  if (listener < 0) listenForClient();
  if (listener >= 0) {
    int fd = accept(listener, nullptr, nullptr);
    if (fd >= 0) {
      if (peer >= 0 || !nonblocking(fd))
        release(fd);
      else {
        peer = fd;
        int yes = 1;
        setsockopt(peer, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));
        setsockopt(peer, SOL_SOCKET, SO_KEEPALIVE, &yes, sizeof(yes));
        state = "TCP client connected";
      }
    }
  }
  if (peer >= 0 && queued) {
    int n = send(peer, pending, queued, 0);
    if (n > 0) {
      received += n;
      queued -= n;
      memmove(pending, pending + n, queued);
    } else if (n == 0 || errno != EWOULDBLOCK)
      disconnect();
  }
  if (peer >= 0) {
    uint8_t bytes[64];
    int n = recv(peer, bytes, sizeof(bytes), 0);
    if (n > 0) {
      sent += n;
      Instrument::write(bytes, n);
    } else if (n == 0 || errno != EWOULDBLOCK)
      disconnect();
  }
  if (!queued && !Instrument::reading()) Instrument::read();
}

void status() {
  char json[220];
  snprintf(json, sizeof(json),
           "{\"state\":\"%s\",\"baud\":%u,\"requested\":%u,\"port\":%u,\"from_usb\":%u,\"to_usb\":%u}",
           state.load(), unsigned(configured.load()), unsigned(requested.load()), port,
           unsigned(received.load()), unsigned(sent.load()));
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json);
}

void setBaud() {
  if (web.header("X-OpenGate") != "1") {
    web.send(403, "text/plain", "Expected X-OpenGate: 1");
    return;
  }
  for (auto rate : Ftdi::rates) {
    if (web.arg("baud") == String(rate)) {
      requested = rate;
      web.send(202, "text/plain", "Accepted");
      return;
    }
  }
  web.send(400, "text/plain", "Unsupported baud rate");
}

void begin(const char *page, uint32_t baud, bool adjustable) {
  requested = baud;
  Serial.begin(115200);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  GateImprov::begin(nullptr, true, false, true);
  Instrument::begin({0, true, acceptDevice, connected, input, tick, offline});
  const char *headers[] = {"X-OpenGate"};
  web.collectHeaders(headers, 1);
  web.on("/", HTTP_GET, [page] { web.send_P(200, "text/html; charset=utf-8", page); });
  web.on("/status", HTTP_GET, status);
  if (adjustable) web.on("/baud", HTTP_POST, setBaud);
  web.begin();
}
void loop() {
  GateImprov::poll();
  web.handleClient();
  delay(2);
}
}  // namespace FtdiBridge
