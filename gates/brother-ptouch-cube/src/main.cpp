#include <PrinterNetwork.h>
#include <RawUsbPrinter.h>

constexpr RawUsbPrinter::Model cubes[] = {
  {0x04f9, 0x20af, "P-touch CUBE Plus PT-P710BT connected"},
  {0x04f9, 0x20c7, "P-touch CUBE Pro PT-P910BT connected"},
};

void setup() {
  PrinterNetwork::begin("P-touch CUBE USB Bridge", "OpenGate-CUBE", "opengate-local");
  PrinterNetwork::offerHttpPrint();
  RawUsbPrinter::beginModels(cubes, sizeof(cubes) / sizeof(cubes[0]));
}
void loop() {
  PrinterNetwork::poll();
}
