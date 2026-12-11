#include "ScannerBle.h"
#include "KeyboardScan.h"
#include <Arduino.h>
#include <GateImprov.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <atomic>

namespace ScannerBle {
namespace {
// HID over GATT keyboard report: eight modifiers, one reserved byte and six usages.
uint8_t reportMap[] = {
  0x05,0x01,0x09,0x06,0xa1,0x01,0x85,0x01,0x05,0x07,0x19,0xe0,0x29,0xe7,
  0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x08,0x81,0x02,0x95,0x01,0x75,0x08,
  0x81,0x01,0x95,0x06,0x75,0x08,0x15,0x00,0x25,0x65,0x19,0x00,0x29,0x65,
  0x81,0x00,0x05,0x08,0x19,0x01,0x29,0x05,0x95,0x05,0x75,0x01,0x91,0x02,
  0x95,0x01,0x75,0x03,0x91,0x01,0xc0
};
struct Job { char *text; unsigned session; };
QueueHandle_t queue;
BLECharacteristic *input;
BLE2902 *notifications;
std::atomic<unsigned> generation{0}, lost{0};
std::atomic<bool> linked{false};
class Connection : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { ++generation; linked = true; }
  void onDisconnect(BLEServer *) override {
    linked = false; ++generation;
    GateImprov::bleDisconnected();
    BLEDevice::startAdvertising();
  }
};
bool active(unsigned session) {
  return linked && generation == session && notifications->getNotifications();
}
bool typeStroke(unsigned session, KeyboardScan::Stroke s) {
  uint8_t keys[8] = {s.modifier, 0, s.key};
  if (!active(session)) return false;
  input->setValue(keys, sizeof(keys)); input->notify();
  delay(16);
  if (!active(session)) return false;
  memset(keys, 0, sizeof(keys));
  input->setValue(keys, sizeof(keys)); input->notify();
  delay(16);
  return true;
}
void writer(void *) {
  Job job;
  while (xQueueReceive(queue, &job, portMAX_DELAY) == pdTRUE) {
    bool sent = true;
    for (const char *p = job.text; sent && *p; ++p)
      sent = typeStroke(job.session, KeyboardScan::stroke(*p));
    if (!sent || !typeStroke(job.session, KeyboardScan::stroke('\n'))) ++lost;
    free(job.text);
  }
}
}
void begin() {
  queue = xQueueCreate(4, sizeof(Job));
  ESP_ERROR_CHECK(queue ? ESP_OK : ESP_ERR_NO_MEM);
  BLEDevice::init("OpenGate Tera");
  BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT);
  auto *server = BLEDevice::createServer();
  static Connection callbacks;
  server->setCallbacks(&callbacks);
  auto *hid = new BLEHIDDevice(server);
  input = hid->inputReport(1);
  notifications = static_cast<BLE2902 *>(input->getDescriptorByUUID(BLEUUID((uint16_t)0x2902)));
  hid->outputReport(1);
  hid->manufacturer()->setValue("OpenGate");
  hid->hidInfo(0, 0x02);
  hid->reportMap(reportMap, sizeof(reportMap));
  BLESecurity security;
  security.setAuthenticationMode(ESP_LE_AUTH_BOND);
  security.setCapability(ESP_IO_CAP_NONE);
  security.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  hid->startServices();
  hid->setBatteryLevel(100);
  GateImprov::attachBle(server);
  auto *advertising = server->getAdvertising();
  advertising->setAppearance(HID_KEYBOARD);
  advertising->addServiceUUID(hid->hidService()->getUUID());
  advertising->setScanResponse(true);
  advertising->start();
  ESP_ERROR_CHECK(xTaskCreate(writer, "ble-scans", 4096, nullptr, 2, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
void sendScan(const char *text) {
  const unsigned session = generation;
  if (!linked) return;
  if (!active(session)) { ++lost; return; }
  Job job{strdup(text), session};
  if (!job.text || xQueueSend(queue, &job, 0) != pdTRUE) { free(job.text); ++lost; }
}
unsigned dropped() { return lost; }
bool connected() { return linked; }
}
