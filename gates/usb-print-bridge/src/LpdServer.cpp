#include "LpdServer.h"

#include <RawUsbPrinter.h>
#include <WiFi.h>
#include <algorithm>
#include <cstring>

namespace LpdServer {
namespace {
WiFiServer server(515);
constexpr uint32_t idleTimeoutMs = 60000;

enum class Phase { Idle, Command, FileHeader, Control, Data, Terminator };

struct Session {
  WiFiClient client;
  Phase phase = Phase::Idle;
  char line[256];
  size_t used = 0;
  uint32_t remaining = 0, lastActivity = 0;
  bool ownsPrinter = false, dataFile = false;

  void close() {
    client.stop();
    if (ownsPrinter) RawUsbPrinter::reserveForRaster(false);
    ownsPrinter = false;
    phase = Phase::Idle;
    used = 0;
  }

  void reply(uint8_t code) {
    if (client.write(&code, 1) != 1 || code != 0) close();
  }

  void command() {
    const char *args = line + 1;
    const bool status = line[0] == 3 || line[0] == 4;
    if (status) {
      // Queue-state requests may include a list of users or job numbers.
      if (char *space = strchr(line + 1, ' ')) *space = 0;
    }
    if (strcmp(args, "lp") != 0) {
      reply(1);
    } else if (status) {
      client.printf("lp: %s\n", RawUsbPrinter::status());
      close();
    } else if (line[0] == 1) {
      // Print waiting jobs: incoming data is already sent directly to USB.
      close();
    } else if (line[0] == 2 && RawUsbPrinter::availableForJob()) {
      RawUsbPrinter::reserveForRaster(true);
      ownsPrinter = true;
      phase = Phase::FileHeader;
      reply(0);
    } else {
      reply(1);
    }
  }

  void fileHeader() {
    if (line[0] == 1 && used == 1) {
      reply(0);
      close();
      return;
    }
    dataFile = line[0] == 3;
    if (!dataFile && line[0] != 2) {
      reply(1);
      return;
    }
    // Counted files keep embedded NULs distinct from the LPR terminator.
    const char *p = line + 1;
    uint32_t size = 0;
    while (*p >= '0' && *p <= '9') {
      unsigned digit = *p++ - '0';
      if (size > (UINT32_MAX - digit) / 10) {
        reply(1);
        return;
      }
      size = size * 10 + digit;
    }
    if (!size || *p != ' ' || !p[1]) {
      reply(1);
      return;
    }
    remaining = size;
    phase = dataFile ? Phase::Data : Phase::Control;
    reply(0);
  }

  void poll() {
    if (phase == Phase::Idle) {
      client = server.available();
      if (!client) return;
      lastActivity = millis();
      phase = Phase::Command;
    }
    int ready = client.available();
    if (!ready) {
      if (!client.connected() || millis() - lastActivity >= idleTimeoutMs) close();
      return;
    }
    lastActivity = millis();
    if (phase == Phase::Data || phase == Phase::Control) {
      uint8_t bytes[1024];
      size_t count = std::min<size_t>(remaining, std::min<size_t>(ready, sizeof(bytes)));
      int n = client.read(bytes, count);
      if (n <= 0 || (phase == Phase::Data && !RawUsbPrinter::writeRaster(bytes, n))) {
        reply(1);
        return;
      }
      remaining -= n;
      if (!remaining) phase = Phase::Terminator;
      return;
    }
    if (phase == Phase::Terminator) {
      bool complete = client.read() == 0 && (!dataFile || RawUsbPrinter::flushRaster());
      phase = Phase::FileHeader;
      reply(complete ? 0 : 1);
      return;
    }
    // Consume a bounded header without waiting for TCP packet boundaries.
    while (ready-- > 0) {
      int c = client.read();
      if (c == '\n' && used) {
        line[used] = 0;
        if (phase == Phase::Command) command();
        else fileHeader();
        used = 0;
        return;
      }
      if (c <= 0 || (used && c < ' ') || used == sizeof(line) - 1) {
        reply(1);
        return;
      }
      line[used++] = char(c);
    }
  }
};

// A second client can query status or receive a busy response during a job.
Session sessions[2];
}

void begin() { server.begin(); }

void poll() {
  for (auto &session : sessions) session.poll();
}
}
