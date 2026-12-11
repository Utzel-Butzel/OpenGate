#pragma once
namespace ScannerBle {
void begin();
void sendScan(const char *text);
unsigned dropped();
bool connected();
}
