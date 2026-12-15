#include "LiveData.h"
#include <BLEDevice.h>
#include <BLESecurity.h>
#include <Bridge.h>
#include <atomic>
using namespace Bridge;
// The bike initiates the connection and acts as the GATT server.
const uint8_t ldi[] = {0xe4, 0xcc, 0xdb, 0xe2, 0x2a, 0x2a, 0xb4, 0x81,
                       0xe9, 0x11, 0xa2, 0xea, 0x20, 0xeb, 0,    0};
esp_gatt_if_t app = ESP_GATT_IF_NONE;
esp_bd_addr_t peer;
uint16_t conn, first, lastHandle, valueHandle;
std::atomic<bool> subscribed{false};
std::atomic<bool> connected{false}, discover{false}, paired{false}, pairing{false}, advertiseAgain{false};
uint32_t pairUntil, startedAt;
QueueHandle_t reports;
Bike current;
struct Security : BLESecurityCallbacks {
  uint32_t onPassKeyRequest() override { return 0; }
  void onPassKeyNotify(uint32_t) override {}
  bool onConfirmPIN(uint32_t) override { return pairing; }
  bool onSecurityRequest() override { return pairing; }
  void onAuthenticationComplete(esp_ble_auth_cmpl_t a) override {
    if (!connected)
      return;
    if (a.success && !paired.exchange(true)) {
      discover = true;
    } else if (!a.success)
      esp_ble_gap_disconnect(peer);
  }
} callbacks;
void gap(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *data) {
  if (event != ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT || connected)
    return;
  esp_ble_adv_params_t params{};
  params.adv_int_min = 160;
  params.adv_int_max = 240;
  params.adv_type = ADV_TYPE_IND;
  params.own_addr_type = BLE_ADDR_TYPE_PUBLIC;
  params.channel_map = ADV_CHNL_ALL;
  params.adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY;
  esp_ble_gap_start_advertising(&params);
}
void advertise() {
  if (connected || (!pairing && !esp_ble_get_bond_device_num()))
    return;
  uint8_t payload[31] = {2, 1, 6, 3, 0x19, 0x80, 4, 17, 0x15};
  int i = 7;
  if (pairing) {
    memcpy(payload + 9, ldi, 16);
    i = 25;
  } else
    payload[2] = 4;
  payload[i++] = 5;
  payload[i++] = 9;
  memcpy(payload + i, "Gate", 4);
  esp_ble_gap_config_adv_data_raw(payload, i + 4);
  state = pairing ? "pair in Flow" : "waiting for bike";
}
void parse(const uint8_t *p, uint16_t n) {
  if (decodeBike(p, n, current))
    xQueueOverwrite(reports, &current);
}
void events(esp_gattc_cb_event_t e, esp_gatt_if_t iface, esp_ble_gattc_cb_param_t *p) {
  if (e == ESP_GATTC_REG_EVT && p->reg.app_id == 0x33) {
    app = iface;
    advertiseAgain = true;
    return;
  }
  if (iface != app && iface != ESP_GATT_IF_NONE)
    return;
  if (e == ESP_GATTC_CONNECT_EVT) {
    if (connected)
      return;
    memcpy(peer, p->connect.remote_bda, 6);
    conn = p->connect.conn_id;
    current = Bike{};
    first = valueHandle = 0;
    startedAt = millis();
    connected = true;
    esp_ble_set_encryption(peer, ESP_BLE_SEC_ENCRYPT);
  } else if (e == ESP_GATTC_DISCONNECT_EVT) {
    connected = false;
    subscribed = false;
    discover = false;
    paired = false;
    advertiseAgain = true;
  } else if (e == ESP_GATTC_SEARCH_RES_EVT) {
    auto &s = p->search_res;
    if (s.srvc_id.uuid.len == 16 && !memcmp(s.srvc_id.uuid.uuid.uuid128, ldi, 16)) {
      first = s.start_handle;
      lastHandle = s.end_handle;
    }
  } else if (e == ESP_GATTC_SEARCH_CMPL_EVT) {
    if (!first) {
      esp_ble_gap_disconnect(peer);
      return;
    }
    esp_bt_uuid_t uuid{};
    uuid.len = 16;
    memcpy(uuid.uuid.uuid128, ldi, 16);
    uuid.uuid.uuid128[12]++;
    esp_gattc_char_elem_t ch;
    uint16_t count = 1;
    if (esp_ble_gattc_get_char_by_uuid(app, conn, first, lastHandle, uuid, &ch, &count) != ESP_GATT_OK ||
        !count)
      return;
    valueHandle = ch.char_handle;
    esp_ble_gattc_register_for_notify(app, peer, valueHandle);
  } else if (e == ESP_GATTC_REG_FOR_NOTIFY_EVT && p->reg_for_notify.handle == valueHandle) {
    esp_bt_uuid_t uuid{};
    uuid.len = 2;
    uuid.uuid.uuid16 = 0x2902;
    esp_gattc_descr_elem_t d;
    uint16_t count = 1;
    if (esp_ble_gattc_get_descr_by_char_handle(app, conn, valueHandle, uuid, &d, &count) != ESP_GATT_OK ||
        !count)
      return;
    uint8_t enable[] = {1, 0};
    esp_ble_gattc_write_char_descr(app, conn, d.handle, 2, enable, ESP_GATT_WRITE_TYPE_RSP,
                                   ESP_GATT_AUTH_REQ_NONE);
  } else if (e == ESP_GATTC_WRITE_DESCR_EVT && p->write.status == ESP_GATT_OK) {
    subscribed = true;
    pairing = false;
    esp_ble_gattc_read_char(app, conn, valueHandle, ESP_GATT_AUTH_REQ_NONE);
  } else if (e == ESP_GATTC_READ_CHAR_EVT && p->read.status == ESP_GATT_OK && p->read.handle == valueHandle)
    parse(p->read.value, p->read.value_len);
  else if (e == ESP_GATTC_NOTIFY_EVT && p->notify.handle == valueHandle)
    parse(p->notify.value, p->notify.value_len);
}
void setup() {
  begin(
      R"HTML(<h2 id=ride>Waiting for bike</h2><p>In eBike Flow, add the accessory Gate within five minutes of power-up. Restart to reopen pairing.</p>
 <script>window.render=s=>{let b=s.last;if(s.sequence)$('ride').textContent=(b.battery??'—')+'% · '+(b.km??'—')+' km · '+s.age_s+' s ago'}</script>)HTML");
  reports = xQueueCreate(1, sizeof(Bike));
  if (!reports)
    return;
  BLEDevice::init("Gate");
  BLEDevice::setMTU(247);
  BLEDevice::setSecurityCallbacks(&callbacks);
  BLESecurity security;
  security.setAuthenticationMode(ESP_LE_AUTH_REQ_SC_BOND);
  security.setCapability(ESP_IO_CAP_NONE);
  security.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  security.setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  pairing = true;
  pairUntil = millis() + 300000;
  BLEDevice::setCustomGapHandler(gap);
  BLEDevice::setCustomGattcHandler(events);
  esp_ble_gattc_app_register(0x33);
}
void loop() {
  poll();
  if (!reports)
    return;
  if (pairing && due(pairUntil)) {
    pairing = false;
    esp_ble_gap_stop_advertising();
    state = "pairing closed";
    advertiseAgain = true;
  }
  if (advertiseAgain.exchange(false)) {
    state = "disconnected";
    advertise();
  }
  if (connected && discover.exchange(false)) {
    esp_ble_gattc_send_mtu_req(app, conn);
    esp_ble_gattc_search_service(app, conn, nullptr);
  }
  if (connected) {
    state = subscribed ? "connected" : paired ? "discovering LDI" : "securing link";
    if (!subscribed && millis() - startedAt > 20000)
      esp_ble_gap_disconnect(peer);
  }
  Bike b;
  if (xQueueReceive(reports, &b, 0)) {
    String soc = b.battery >= 0 ? String(b.battery) : String("null"),
           km = b.odometer ? String(b.metres / 1000., 3) : String("null");
    report(R"({"battery":%s,"km":%s})", soc.c_str(), km.c_str());
  }
}
