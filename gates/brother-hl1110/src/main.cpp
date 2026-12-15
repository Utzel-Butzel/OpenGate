// Project inspiration: MAXXTANG's ESP32-S3 Wi-Fi Bridge for a USB Printer.
// https://www.hackster.io/hanjourney/esp32-s3-wi-fi-bridge-for-a-usb-printer-24f6d4
#include <PrinterNetwork.h>
#include <RawUsbPrinter.h>

void setup() {
  PrinterNetwork::begin("Brother HL-1110", "OpenGate-HL1110", "opengate-local");
  PrinterNetwork::offerHttpPrint();
  RawUsbPrinter::begin(0x04f9, 0x0054);
}

void loop() {
  PrinterNetwork::poll();
}
