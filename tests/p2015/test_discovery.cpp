#include "P2015Print.h"
#include <OpenGateBase.h>
#include <RawUsbPrinter.h>
#include <WebServer.h>
#include <WiFi.h>
#include <mdns.h>
#include <cassert>
#include <map>
#include <set>

uint16_t connectedPid = 0;
uint32_t generation = 1;
bool subtypeOk = true;
unsigned starts = 0;
std::map<std::string, unsigned> services;
std::map<std::string, std::string> txt;
std::set<std::string> subtypes;

namespace OpenGateBase {
WebServer &server() { static WebServer http; return http; }
}
namespace RawUsbPrinter {
uint32_t connectionFor(uint16_t vid, uint16_t pid) {
  assert(vid == 0x03f0 && pid == 0x3817);
  return pid == connectedPid ? generation : 0;
}
bool writeRaster(const uint8_t *, size_t) { return true; }
bool availableForJob() { return true; }
bool flushRaster() { return true; }
void reserveForRaster(bool) {}
const char *stateReason() { return "none"; }
}

int mdns_service_add(const char *instance, const char *type, const char *proto, uint16_t port,
                     mdns_txt_item_t *items, size_t count) {
  assert(std::string(instance) == "HP LaserJet P2015" && std::string(proto) == "_tcp");
  assert(services.emplace(type, port).second);
  if (std::string(type) == "_ipp") {
    ++starts;
    txt.clear();
    for (size_t i = 0; i < count; ++i) txt[items[i].key] = items[i].value;
  }
  return ESP_OK;
}
int mdns_service_remove(const char *type, const char *) {
  assert(services.erase(type) == 1);
  if (std::string(type) == "_ipp") subtypes.clear();
  return ESP_OK;
}
int mdns_service_subtype_add_multiple_items_for_host(const char *instance, const char *type,
    const char *proto, const char *host, mdns_subtype_item_t *items, uint8_t count) {
  assert(std::string(instance) == "HP LaserJet P2015" && std::string(type) == "_ipp");
  assert(services.at(type) == 631 && std::string(proto) == "_tcp" && host == nullptr);
  if (!subtypeOk) return 1;
  for (int i = 0; i < count; ++i) subtypes.insert(items[i].subtype);
  return ESP_OK;
}

int main() {
  P2015Print::begin(true);
  connectedPid = 0x1234;
  P2015Print::poll();
  assert(services.empty());

  connectedPid = 0x3817;
  subtypeOk = false;
  P2015Print::poll();
  assert(services.empty());
  testMillis += 5001;
  subtypeOk = true;
  P2015Print::poll();
  assert(services.at("_ipp") == 631 && services.at("_printer") == 515);
  assert((subtypes == std::set<std::string>{"_print", "_universal"}));
  assert(txt.at("rp") == "ipp/print" && txt.at("URF") == "W8,RS300-600");
  assert(txt.at("pdl") == "image/urf,image/pwg-raster");
  assert(txt.at("Color") == "F" && txt.at("Duplex") == "F");
  const auto uuid = txt.at("UUID");
  P2015Print::poll();
  assert(starts == 2);
  ++generation;
  P2015Print::poll();
  assert(starts == 3 && txt.at("UUID") == uuid);
  connectedPid = 0;
  P2015Print::poll();
  assert(services.empty() && subtypes.empty());
  P2015Print::begin(false);
  connectedPid = 0x3817;
  P2015Print::poll();
  assert(services.at("_printer") == 0 && services.at("_ipp") == 631);
}
