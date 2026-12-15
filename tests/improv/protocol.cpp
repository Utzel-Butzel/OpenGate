#include "../../firmware/Improv/src/ImprovProtocol.h"
#include <cassert>
#include <vector>

using namespace ImprovProtocol;
using Bytes = std::vector<uint8_t>;

Frame feed(Receiver &rx, const Bytes &bytes, bool serial) {
  for (size_t i = 0; i + 1 < bytes.size(); ++i)
    assert(rx.push(bytes[i], serial) == Frame::Partial);
  return rx.push(bytes.back(), serial);
}

int main() {
  Receiver uart, ble;
  // Independent Improv wire vectors for state request and open network "AP".
  Bytes request{'I','M','P','R','O','V',1,3,2,2,0,0xe5};
  assert(feed(uart, {'\n','I','M','X','I'}, true) == Frame::Partial);
  assert(feed(uart, request, true) == Frame::Complete);
  assert(feed(uart, request, true) == Frame::Complete);
  request.back() ^= 1;
  assert(feed(uart, request, true) == Frame::Invalid);

  Bytes rpc{1,4,2,'A','P',0,0x98};
  for (size_t split = 1; split < rpc.size(); ++split) {
    assert(feed(ble, Bytes(rpc.begin(), rpc.begin() + split), false) == Frame::Partial);
    assert(feed(ble, Bytes(rpc.begin() + split, rpc.end()), false) == Frame::Complete);
    Credentials credentials{};
    assert(decodeCredentials(ble.bytes + 2, ble.bytes[1], credentials));
    assert(!strcmp(credentials.ssid, "AP") && !credentials.password[0]);
  }
  rpc.back() ^= 1;
  assert(feed(ble, rpc, false) == Frame::Invalid);

  assert(feed(ble, {4,0,4}, false) == Frame::Complete);
  WifiList empty;
  assert(empty.finish() == 3 && empty.bytes[1] == 0 && empty.bytes[2] == 4);
  WifiList networks;
  assert(!networks.append("", "-10", "NO", 23));
  assert(!networks.append("AP", "-40", "NO", 15));
  assert(networks.append("AP", "-40", "NO", 16));
  assert(!networks.append("AP", "-70", "WPA2", 261));
  assert(!networks.append("Guest", "-80", "WPA2", 23));
  assert(networks.append("Guest", "-80", "WPA2", 261));
  Bytes expected{4,25,2,'A','P',3,'-','4','0',2,'N','O',
                 5,'G','u','e','s','t',3,'-','8','0',4,'W','P','A','2'};
  expected.push_back(checksum(expected.data(), expected.size()));
  assert(networks.finish() == expected.size());
  assert(!memcmp(networks.bytes, expected.data(), expected.size()));
  WifiList maximumList;
  for (char c = 'A'; c <= 'Q'; ++c) {
    char name[] = {c,'e','s','t','s',0};
    assert(maximumList.append(name, "-40", "WPA2", 261));
  }
  assert(!maximumList.append("X", "-50", "NO", 517));
  assert(maximumList.finish() == 258);

  Bytes maximum{32};
  maximum.insert(maximum.end(), 32, 's');
  maximum.push_back(64);
  maximum.insert(maximum.end(), 64, 'p');
  Credentials c{};
  assert(decodeCredentials(maximum.data(), maximum.size(), c));
  assert(strlen(c.ssid) == 32 && strlen(c.password) == 64);
  for (size_t length = 0; length < maximum.size(); ++length)
    assert(!decodeCredentials(maximum.data(), length, c));
  for (Bytes invalid : {Bytes{0,0}, Bytes{1,'x',0,0}, Bytes{1,0,0}, Bytes{1,'x',1,0}, Bytes{33,'x',0}})
    assert(!decodeCredentials(invalid.data(), invalid.size(), c));
  Bytes utf8{2,0xc3,0xa4,0};
  assert(decodeCredentials(utf8.data(), utf8.size(), c));
  assert(!strcmp(c.ssid, "ä"));

  Bytes full{'I','M','P','R','O','V',1,3,255};
  full.insert(full.end(), 255, 0xff);
  full.push_back(checksum(full.data(), full.size()));
  assert(feed(uart, full, true) == Frame::Complete);
}
