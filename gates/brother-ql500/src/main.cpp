#include <PrinterNetwork.h>
#include <RawUsbPrinter.h>

constexpr RawUsbPrinter::Model printers[] = {
  {0x04f9, 0x2015, "Brother QL-500 connected"},
  {0x04f9, 0x2016, "Brother QL-550 connected"},
  {0x04f9, 0x2027, "Brother QL-560 connected"},
  {0x04f9, 0x2028, "Brother QL-570 connected"},
  {0x04f9, 0x2042, "Brother QL-700 connected"},
  {0x04f9, 0x209b, "Brother QL-800 connected"},
};

void setup() {
  PrinterNetwork::begin("Brother QL USB", "OpenGate-QL500", "opengate-local");
  PrinterNetwork::offerHttpPrint();
  RawUsbPrinter::beginModels(printers, sizeof(printers) / sizeof(printers[0]));
}
void loop() {
  PrinterNetwork::poll();
}
