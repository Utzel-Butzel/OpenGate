#include <OpenGateBase.h>
#include <PrinterNetwork.h>
#include <RawUsbPrinter.h>
#include <WebServer.h>

// USB identities from inkscape-silhouette's Graphtec.py. Its USB transport
// targets interface zero and sends plot commands to bulk OUT endpoint 0x01.
constexpr RawUsbPrinter::Model cutters[] = {
  {0x0b4d, 0x1121, "Silhouette Cameo 1", true, 0x01},
  {0x0b4d, 0x112b, "Silhouette Cameo 2", true, 0x01},
  {0x0b4d, 0x112f, "Silhouette Cameo 3", true, 0x01},
  {0x0b4d, 0x1137, "Silhouette Cameo 4", true, 0x01},
  {0x0b4d, 0x1138, "Silhouette Cameo 4 Plus", true, 0x01},
  {0x0b4d, 0x1139, "Silhouette Cameo 4 Pro", true, 0x01},
  {0x0b4d, 0x1140, "Silhouette Cameo 5", true, 0x01},
  {0x0b4d, 0x1141, "Silhouette Cameo 5 Plus", true, 0x01},
  {0x0b4d, 0x1146, "Silhouette Cameo Pro MK-II", true, 0x01},
  {0x3844, 0x0001, "Silhouette Cameo 5 Alpha", true, 0x01},
  {0x3844, 0x0002, "Silhouette Cameo 5 Alpha Plus", true, 0x01},
};

void setup() {
  PrinterNetwork::begin("Silhouette Cameo LAN Plotter", "OpenGate-Cameo", "opengate-local",
                        "<p><a href='/model'>Plotter model and USB ID</a></p>");
  RawUsbPrinter::beginModels(cutters, sizeof(cutters) / sizeof(cutters[0]));
  OpenGateBase::server().on("/model", HTTP_GET, [] {
    auto &http = OpenGateBase::server();
    http.sendHeader("Cache-Control", "no-store");
    const auto *model = RawUsbPrinter::connectedModel();
    if (!model) {
      http.send(503, "text/plain", "Waiting for a recognized USB Cameo");
      return;
    }
    char info[96];
    snprintf(info, sizeof(info), "%s (USB %04x:%04x)", model->connectedStatus,
             model->vendor, model->product);
    http.send(200, "text/plain", info);
  });
}

void loop() {
  PrinterNetwork::poll();
}
