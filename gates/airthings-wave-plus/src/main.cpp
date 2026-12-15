#include <Peripheral.h>
using namespace Peripheral;
Characteristic *sensor;
uint32_t nextRead;
bool openWave() {
  sensor = find("b42e1c08-ade7-11e4-89d3-123b93f75cba", "b42e2a68-ade7-11e4-89d3-123b93f75cba");
  nextRead = millis();
  return sensor && sensor->canRead();
}
String valid(uint16_t value) { return value <= 16383 ? String(value) : String("null"); }
void setup() { start(); }
void loop() {
  if (!service(openWave) || !due(nextRead))
    return;
  auto data = sensor->readValue();
  auto p = (const uint8_t *)data.data();
  if (data.size() >= 16 && p[0] == 1)
    report(R"({"radon_Bq_m3":%s,"co2_ppm":%s,"temperature_C":%.2f,"humidity_percent":%.1f})",
           valid(le(p + 4)).c_str(), valid(le(p + 12)).c_str(), le(p + 8) * .01, p[1] * .5);
  nextRead = millis() + 300000;
}
