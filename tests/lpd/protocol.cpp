#include <cassert>
#include <WiFi.h>
#include <RawUsbPrinter.h>
#include "LpdServer.h"

bool reserved, offline, flushFails;
std::string printed;

namespace RawUsbPrinter {
bool availableForJob() { return !reserved && !offline; }
void reserveForRaster(bool active) { reserved = active; }
const char *status() { return reserved ? "printing" : "ready"; }
bool writeRaster(const uint8_t *bytes, size_t count) {
  assert(reserved);
  if (offline) return false;
  printed.append(reinterpret_cast<const char *>(bytes), count);
  return true;
}
bool flushRaster() { return reserved && !offline && !flushFails; }
}

using Connection = std::shared_ptr<Socket>;
Connection connect() {
  auto socket = std::make_shared<Socket>();
  WiFiServer::incoming.push_back(socket);
  LpdServer::poll();
  return socket;
}

void send(const Connection &socket, const std::string &bytes) {
  socket->input.insert(socket->input.end(), bytes.begin(), bytes.end());
  while (socket->open && socket->pos < socket->input.size()) {
    size_t before = socket->pos;
    LpdServer::poll();
    assert(socket->pos > before || !socket->open);
  }
}

void expect(const Connection &socket, const std::string &bytes) {
  assert(std::string(socket->output.begin(), socket->output.end()) == bytes);
  socket->output.clear();
}

int main() {
  using namespace std::string_literals;
  LpdServer::begin();
  std::string data;
  for (int i = 0; i < 4001; ++i) data += char(i % 256);
  const auto file = "\3" + std::to_string(data.size()) + " dfA012pc\n" + data + '\0';
  const std::string control = "\2" "8 cfA012pc\nHpc\nPme\n\0"s;

  for (bool controlFirst : {true, false}) {
    auto job = connect();
    send(job, "\2l");
    expect(job, "");
    send(job, "p\n");
    expect(job, "\0"s);
    assert(reserved);
    auto status = connect();
    send(status, "\4lp user 12\n");
    expect(status, "lp: printing\n");
    auto other = connect();
    send(other, "\2lp\n");
    expect(other, "\1");
    assert(reserved);

    printed.clear();
    auto files = controlFirst ? control + file : file + control;
    for (size_t offset = 0; offset < files.size(); offset += 37)
      send(job, files.substr(offset, 37));
    expect(job, std::string(4, '\0'));
    assert(printed == data);
    job->open = false;
    LpdServer::poll();
    assert(!reserved);
  }

  for (const char *bad : {"\3" "0 df\n", "\3" "4294967296 df\n", "\2" "8\n"}) {
    auto job = connect();
    send(job, std::string("\2lp\n") + bad);
    expect(job, "\0\1"s);
    assert(!reserved && !job->open);
  }

  auto job = connect();
  send(job, "\2lp\n\3" "1 df\na!");
  expect(job, "\0\0\1"s);
  assert(!reserved);
  flushFails = true;
  job = connect();
  send(job, "\2lp\n\3" "1 df\na\0"s);
  expect(job, "\0\0\1"s);
  assert(!reserved);
  flushFails = false;

  job = connect();
  send(job, "\2lp\n\1\n");
  expect(job, "\0\0"s);
  assert(!reserved);
  job = connect();
  send(job, "\2lp\n\3" "5 df\na");
  testMillis += 60001;
  LpdServer::poll();
  assert(!reserved && !job->open);
  offline = true;
  job = connect();
  send(job, "\2lp\n");
  expect(job, "\1");
  offline = false;
  job = connect();
  send(job, "\2unknown\n");
  expect(job, "\1");
}
