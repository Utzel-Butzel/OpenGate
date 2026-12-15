#pragma once
#include <BLEDevice.h>
#include <Preferences.h>
#include <atomic>
#include "Dial.h"

namespace Bluetooth {
struct Peer {
  esp_bd_addr_t address;
  uint8_t type;
};
struct Event {
  esp_gattc_cb_event_t kind;
  uint16_t connection = 0, handle = 0;
  bool ok = true;
  uint64_t value = 0;
};
struct Press {
  int index;
  uint32_t time, session;
};
QueueHandle_t replies, found, presses;
std::atomic<const char *> status{"Waiting for pairing"};
std::atomic<bool> paired{false}, pairing{false}, haptic{true};
std::atomic<int> confirmed{-1};
std::atomic<uint32_t> session{0}, dropped{0};
esp_gatt_if_t client;
uint16_t connection;
Peer peer{};
Preferences prefs;

class Discovery : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice device) override {
    auto name = device.getName();
    if (name != "Ulanzi Dial" && name != "D100H" && name != "Dial_Lite" && name != "KEHWIN Dial_Lite") return;
    Peer p{};
    memcpy(p.address, device.getAddress().getNative(), sizeof(p.address));
    p.type = device.getAddressType();
    xQueueSend(found, &p, 0);
  }
} discovery;

// Only copy fields needed after Bluedroid releases its callback buffers.
void callback(esp_gattc_cb_event_t kind, esp_gatt_if_t id, esp_ble_gattc_cb_param_t *p) {
  Event e{kind};
  switch (kind) {
    case ESP_GATTC_REG_EVT:
      e.ok = p->reg.status == ESP_GATT_OK;
      e.value = id;
      break;
    case ESP_GATTC_OPEN_EVT:
      e.connection = p->open.conn_id;
      e.ok = p->open.status == ESP_GATT_OK;
      break;
    case ESP_GATTC_DISCONNECT_EVT:
      e.connection = p->disconnect.conn_id;
      break;
    case ESP_GATTC_CFG_MTU_EVT:
      e.connection = p->cfg_mtu.conn_id;
      e.ok = p->cfg_mtu.status == ESP_GATT_OK && p->cfg_mtu.mtu >= Dial::size + 3;
      break;
    case ESP_GATTC_SEARCH_CMPL_EVT:
      e.connection = p->search_cmpl.conn_id;
      e.ok = p->search_cmpl.status == ESP_GATT_OK;
      break;
    case ESP_GATTC_READ_DESCR_EVT:
      e.connection = p->read.conn_id;
      e.handle = p->read.handle;
      e.ok = p->read.status == ESP_GATT_OK && p->read.value_len == 2;
      if (e.ok) e.value = p->read.value[0] | p->read.value[1] << 8;
      break;
    case ESP_GATTC_REG_FOR_NOTIFY_EVT:
      e.ok = p->reg_for_notify.status == ESP_GATT_OK;
      e.handle = p->reg_for_notify.handle;
      break;
    case ESP_GATTC_WRITE_DESCR_EVT:
      e.connection = p->write.conn_id;
      e.ok = p->write.status == ESP_GATT_OK;
      e.handle = p->write.handle;
      break;
    case ESP_GATTC_NOTIFY_EVT:
      e.connection = p->notify.conn_id;
      e.handle = p->notify.handle;
      e.value = Dial::decode(p->notify.value, p->notify.value_len);
      if (!e.value) return;
      break;
    default: return;
  }
  if (!xQueueSend(replies, &e, 0)) ++dropped;
}

Event reply{};
bool waitFor(esp_gattc_cb_event_t kind, uint16_t handle = 0, uint32_t timeout = 5000) {
  uint32_t start = millis();
  while (millis() - start < timeout) {
    if (!xQueueReceive(replies, &reply, pdMS_TO_TICKS(100))) continue;
    if (reply.kind == ESP_GATTC_DISCONNECT_EVT && reply.connection == connection) return false;
    if (reply.kind != kind || (handle && handle != reply.handle)) continue;
    if (kind != ESP_GATTC_REG_EVT && kind != ESP_GATTC_OPEN_EVT &&
        kind != ESP_GATTC_REG_FOR_NOTIFY_EVT && reply.connection != connection) continue;
    return reply.ok;
  }
  return false;
}

esp_bt_uuid_t uuid(uint16_t id) {
  esp_bt_uuid_t u{};
  u.len = ESP_UUID_LEN_16;
  u.uuid.uuid16 = id;
  return u;
}
uint16_t descriptor(uint16_t handle, uint16_t id) {
  esp_gattc_descr_elem_t d;
  uint16_t n = 1;
  return esp_ble_gattc_get_descr_by_char_handle(client, connection, handle, uuid(id), &d, &n)
         == ESP_GATT_OK && n ? d.handle : 0;
}

struct Reports {
  uint16_t input = 0, output = 0;
  esp_gatt_write_type_t writeType = ESP_GATT_WRITE_TYPE_RSP;

  bool subscribe() {
    status = "Negotiating BLE packet size";
    if (esp_ble_gattc_send_mtu_req(client, connection) != ESP_OK || !waitFor(ESP_GATTC_CFG_MTU_EVT)) return false;
    status = "Looking for D100H reports";
    auto hid = uuid(0x1812);
    if (esp_ble_gattc_search_service(client, connection, &hid) != ESP_OK ||
        !waitFor(ESP_GATTC_SEARCH_CMPL_EVT, 0, 10000)) return false;
    esp_gattc_service_elem_t service;
    uint16_t n = 1;
    if (esp_ble_gattc_get_service(client, connection, &hid, &service, &n, 0) != ESP_GATT_OK || !n) return false;
    esp_gattc_char_elem_t chars[16];
    n = 16;
    if (esp_ble_gattc_get_char_by_uuid(client, connection, service.start_handle, service.end_handle,
                                      uuid(0x2a4d), chars, &n) != ESP_GATT_OK) return false;
    // All reports have the same characteristic UUID. Read each Report Reference,
    // requiring an encrypted link even on devices with public descriptors.
    for (int i = 0; i < n; ++i) {
      auto &c = chars[i];
      auto ref = descriptor(c.char_handle, 0x2908);
      if (!ref) continue;
      if (esp_ble_gattc_read_char_descr(client, connection, ref, ESP_GATT_AUTH_REQ_NO_MITM) != ESP_OK ||
          !waitFor(ESP_GATTC_READ_DESCR_EVT, ref, 15000)) return false;
      if (reply.value == (0x100 | Dial::reportId) && (c.properties & ESP_GATT_CHAR_PROP_BIT_NOTIFY))
        input = c.char_handle;
      if (reply.value == (0x200 | Dial::reportId) &&
          (c.properties & (ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR))) {
        output = c.char_handle;
        if (c.properties & ESP_GATT_CHAR_PROP_BIT_WRITE_NR) writeType = ESP_GATT_WRITE_TYPE_NO_RSP;
      }
    }
    if (!input || !output) return false;
    auto ccc = descriptor(input, 0x2902);
    uint8_t notify[] = {1, 0};
    return ccc && esp_ble_gattc_register_for_notify(client, peer.address, input) == ESP_OK &&
           waitFor(ESP_GATTC_REG_FOR_NOTIFY_EVT, input) &&
           esp_ble_gattc_write_char_descr(client, connection, ccc, 2, notify, ESP_GATT_WRITE_TYPE_RSP,
                                          ESP_GATT_AUTH_REQ_NO_MITM) == ESP_OK &&
           waitFor(ESP_GATTC_WRITE_DESCR_EVT, ccc);
  }

  bool send(uint64_t code) {
    uint8_t frame[Dial::size];
    Dial::command(code, frame);
    return esp_ble_gattc_write_char(client, connection, output, sizeof(frame), frame, writeType,
                                    ESP_GATT_AUTH_REQ_NO_MITM) == ESP_OK;
  }

  void listen() {
    static uint32_t generation;
    Dial::Link link(millis());
    status = "Waiting for dial response";
    for (;;) {
      uint32_t now = millis();
      if (link.expired(now)) return;
      auto command = link.next(now, haptic);
      if (command && !send(command)) return;
      Event e;
      if (!xQueueReceive(replies, &e, pdMS_TO_TICKS(25)) || e.connection != connection) continue;
      if (e.kind == ESP_GATTC_DISCONNECT_EVT) return;
      if (e.kind != ESP_GATTC_NOTIFY_EVT || e.handle != input) continue;
      int index = link.receive(e.value, millis());
      if (link.ready && !session) {
        if (!paired) {
          if (prefs.putBytes("peer", &peer, sizeof(peer)) != sizeof(peer)) return;
          paired = true;
        }
        session = ++generation;
        status = "Connected";
      }
      confirmed = link.confirmed;
      if (index >= 0) {
        Press event{index, millis(), session};
        if (!xQueueSend(presses, &event, 0)) ++dropped;
      }
    }
  }
};

// The BLE heartbeat must keep running while a webhook or browser is slow.
void worker(void *) {
  if (esp_ble_gattc_app_register(0x100) != ESP_OK || !waitFor(ESP_GATTC_REG_EVT)) {
    status = "Bluetooth unavailable";
    vTaskDelete(nullptr);
    return;
  }
  client = reply.value;
  auto *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&discovery, true);
  scan->setActiveScan(true);
  scan->setInterval(160);
  scan->setWindow(80);
  for (;;) {
    if (!paired) {
      if (!pairing) { delay(100); continue; }
      status = "Searching for Ulanzi Dial";
      xQueueReset(found);
      bool started = scan->start(60, nullptr, false);
      bool seen = started && xQueueReceive(found, &peer, pdMS_TO_TICKS(60000));
      scan->stop();
      if (!seen) {
        status = "No dial found. Try pairing again.";
        pairing = false;
        continue;
      }
    }
    status = "Connecting";
    xQueueReset(replies);
    if (esp_ble_gattc_open(client, peer.address, esp_ble_addr_type_t(peer.type), true) == ESP_OK &&
        waitFor(ESP_GATTC_OPEN_EVT, 0, 35000)) {
      connection = reply.connection;
      Reports reports;
      if (reports.subscribe()) reports.listen();
      session = 0;
      confirmed = -1;
      if (reports.input) esp_ble_gattc_unregister_for_notify(client, peer.address, reports.input);
      esp_ble_gattc_close(client, connection);
    }
    pairing = false;
    status = paired ? "Disconnected. Retrying…" : "Pairing failed. Check the Bluetooth slot and retry.";
    delay(2500);
  }
}

void begin() {
  replies = xQueueCreate(48, sizeof(Event));
  presses = xQueueCreate(48, sizeof(Press));
  found = xQueueCreate(1, sizeof(Peer));
  ESP_ERROR_CHECK(replies && presses && found && prefs.begin("d100h-ble", false) ? ESP_OK : ESP_FAIL);
  paired = prefs.getBytesLength("peer") == sizeof(peer) && prefs.getBytes("peer", &peer, sizeof(peer)) == sizeof(peer);
  haptic = prefs.getBool("haptic", true);
  BLEDevice::init("Ulanzi D100H Gate");
  BLEDevice::setMTU(261);
  BLESecurity security;
  security.setAuthenticationMode(ESP_LE_AUTH_BOND);
  security.setCapability(ESP_IO_CAP_NONE);
  security.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  security.setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  // Improv uses GATTS. Route the separate GATTC interface directly to our client.
  ESP_ERROR_CHECK(esp_ble_gattc_register_callback(callback));
  ESP_ERROR_CHECK(xTaskCreate(worker, "dial-ble", 8192, nullptr, 2, nullptr) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
}
