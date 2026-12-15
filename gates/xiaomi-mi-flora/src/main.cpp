#include <Peripheral.h>
using namespace Peripheral;
Characteristic *dataChar;
uint32_t nextRead;
bool openFlora() {
  dataChar = find("1204", "1a01");
  auto mode = find("1204", "1a00");
  nextRead = millis() + 500;
  return dataChar && dataChar->canRead() && send(mode, {0xa0, 0x1f});
}
void setup() { start(); }
void loop() {
  if (!service(openFlora) || !due(nextRead))
    return;
  auto data = dataChar->readValue();
  auto p = (const uint8_t *)data.data();
  if (data.size() >= 10 && p[7] <= 100)
    report(R"({"temperature_C":%.1f,"lux":%lu,"moisture_percent":%u,"conductivity_uS_cm":%u})",
           int16_t(le(p)) * .1, le(p + 3) | uint32_t(le(p + 5)) << 16, p[7], le(p + 8));
  nextRead = millis() + 60000;
}
