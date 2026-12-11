#include "P2015Print.h"
#include "MobilePrint.h"
#include <RawUsbPrinter.h>
#include <mdns.h>
#include <OpenGateBase.h>
#include <WebServer.h>
#include "PrinterIcon.h"

namespace P2015Print {
namespace {
uint32_t litAt;
bool identifying;
void identify() {
  digitalWrite(LED_BUILTIN, HIGH);
  identifying = true;
  litAt = millis();
}

mobileprint::Server ipp(RawUsbPrinter::writeRaster, RawUsbPrinter::availableForJob,
                        RawUsbPrinter::flushRaster, RawUsbPrinter::reserveForRaster,
                        RawUsbPrinter::stateReason, identify);
uint32_t connection, lastAttempt;
bool advertised, lpdAvailable, flagship;
char uuid[37];
constexpr char instance[] = "HP LaserJet P2015";

bool advertise() {
  mdns_txt_item_t txt[] = {
    {"txtvers", "1"}, {"qtotal", "1"}, {"rp", "ipp/print"}, {"UUID", uuid},
    {"ty", "HP LaserJet P2015"}, {"product", "(HP LaserJet P2015)"}, {"priority", "0"},
    {"pdl", "image/urf,image/pwg-raster"}, {"URF", "W8,RS300-600"},
    {"Color", "F"}, {"Duplex", "F"}, {"PaperMax", "legal-A4"}, {"kind", "document"}
  };
  if (mdns_service_add(instance, "_ipp", "_tcp", 631, txt, sizeof(txt)/sizeof(txt[0])) != ESP_OK)
    return false;
  mdns_subtype_item_t subtypes[] = {{"_universal"}, {"_print"}};
  if (mdns_service_subtype_add_multiple_items_for_host(instance, "_ipp", "_tcp", nullptr,
                                                       subtypes, 2) != ESP_OK) {
    mdns_service_remove("_ipp", "_tcp");
    return false;
  }
  mdns_txt_item_t queue[] = {{"rp", "lp"}, {"ty", instance}};
  // DNS-SD flagship name uses port zero for a printer without an LPD queue.
  flagship = mdns_service_add(instance, "_printer", "_tcp", lpdAvailable ? 515 : 0,
                              lpdAvailable ? queue : nullptr, lpdAvailable ? 2 : 0) == ESP_OK;
  return true;
}
}

void begin(bool hasLpd) {
  lpdAvailable = hasLpd;
  OpenGateBase::server().on("/p2015.png", HTTP_GET, [] {
    OpenGateBase::server().send_P(200, "image/png", reinterpret_cast<const char *>(printerIcon), sizeof(printerIcon));
  });
}

void poll() {
  if (identifying && millis() - litAt >= 1000) {
    digitalWrite(LED_BUILTIN, LOW);
    identifying = false;
  }
  const uint32_t attached = RawUsbPrinter::connectionFor(0x03f0, 0x3817);
  if (attached != connection) {
    if (connection) {
      ipp.end();
      if (advertised) {
        mdns_service_remove("_ipp", "_tcp");
        if (flagship) mdns_service_remove("_printer", "_tcp");
      }
      advertised = false;
    }
    connection = attached;
    if (attached) {
      uint8_t mac[6];
      WiFi.softAPmacAddress(mac);
      snprintf(uuid, sizeof(uuid), "39aeb31e-d6d2-8671-8c13-%02x%02x%02x%02x%02x%02x",
               mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
      pinMode(LED_BUILTIN, OUTPUT);
      ipp.begin(uuid);
      lastAttempt = millis() - 5000;
    }
  }
  if (!attached) return;
  if (!advertised && millis() - lastAttempt >= 5000) {
    lastAttempt = millis();
    advertised = advertise();
  }
  ipp.poll();
}
}
