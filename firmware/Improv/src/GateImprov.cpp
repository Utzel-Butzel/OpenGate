#include "GateImprov.h"
#include <Arduino.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <atomic>
#include <vector>

namespace GateImprov {
namespace {
enum class Source { Idle, Web, SerialPort, Bluetooth };
Source pending = Source::Idle;
Credentials candidate{}, previous{};
Save saveSettings;
wifi_mode_t previousMode;
bool stationOnlyMode, waitingForDisconnect;
bool hasPage, restartAfterSave, pressed, authorized, restarting;
Source scanSource = Source::Idle;
unsigned scanSession;
constexpr uint8_t wifiNetworksCapability = 0x04;
uint32_t started, authorizedAt, completedAt, lastSerial;
Preferences prefs;
bool storageReady;
ImprovProtocol::Receiver uart, radio;
constexpr uint8_t ready = 2, provisioning = 3, provisioned = 4;
constexpr char serviceId[] = "00467768-6228-2272-4663-277478268000";

BLEServer *server;
BLECharacteristic *stateChar, *errorChar, *resultChar;
BLEAdvertising setupAdvertising;
bool sharedServer, advertising;
std::atomic<unsigned> generation{0};
unsigned session;
uint32_t lastFragment;
struct Fragment { uint8_t bytes[105]; uint8_t size; unsigned session; };
QueueHandle_t fragments;
std::atomic<bool> overflow{false};
uint8_t lastState = 0;

bool online() { return WiFi.status() == WL_CONNECTED && uint32_t(WiFi.localIP()) != 0; }
uint8_t state(Source source) {
  if (pending != Source::Idle) return provisioning;
  if (source == Source::Bluetooth && authorized) return ready;
  if (online()) return provisioned;
  return source == Source::Bluetooth ? 1 : ready;
}
void serialPacket(uint8_t type, const uint8_t *payload, size_t size) {
  uint8_t frame[266] = {'I','M','P','R','O','V',1,type,static_cast<uint8_t>(size)};
  memcpy(frame + 9, payload, size);
  frame[9 + size] = ImprovProtocol::checksum(frame, 9 + size);
  frame[10 + size] = '\n';
  Serial.write(frame, 11 + size);
}
void publish(BLECharacteristic *c, uint8_t *bytes, size_t length) {
  c->setValue(bytes, length);
  if (server->getConnectedCount()) c->notify();
}
void error(Source source, uint8_t value) {
  if (source == Source::SerialPort) serialPacket(2, &value, 1);
  if (source == Source::Bluetooth) publish(errorChar, &value, 1);
}
void result(Source source, uint8_t command, std::initializer_list<String> values) {
  std::vector<uint8_t> data{command,0};
  for (const String &value : values) {
    if (data.size() + 1 + value.length() > 255) return;
    data.push_back(value.length());
    data.insert(data.end(), value.c_str(), value.c_str() + value.length());
  }
  data[1] = data.size() - 2;
  if (source == Source::SerialPort) serialPacket(4, data.data(), data.size());
  if (source == Source::Bluetooth) {
    data.push_back(ImprovProtocol::checksum(data.data(), data.size()));
    publish(resultChar, data.data(), data.size());
  }
}
void location(Source source, uint8_t command) {
  String url = "http://" + WiFi.localIP().toString() + "/";
  bool fits = hasPage;
  if (source == Source::Bluetooth) {
    for (const auto &peer : server->getPeerDevices(false))
      if (url.length() + 4 > size_t(peer.second.mtu - 3)) fits = false;
  }
  if (fits) result(source, command, {url});
  else result(source, command, {});
}
bool saveDefault(const Credentials &settings) {
  return storageReady && prefs.putBytes("network", &settings, sizeof(settings)) == sizeof(settings);
}
bool start(Source source, const Credentials &settings) {
  if (busy() || (!saveSettings && !storageReady)) return false;
  // Keep the previous station available for rollback.
  wifi_config_t prior{};
  previous = {};
  if (esp_wifi_get_config(WIFI_IF_STA, &prior) == ESP_OK) {
    memcpy(previous.ssid, prior.sta.ssid, 32);
    memcpy(previous.password, prior.sta.password, 64);
  }
  previousMode = WiFi.getMode();
  waitingForDisconnect = WiFi.status() == WL_CONNECTED;
  // ESP3D explicitly disables STA in mixed mode. Restore its AP on failure.
  if (!(stationOnlyMode ? WiFi.mode(WIFI_STA) : WiFi.enableSTA(true)) ||
      esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) {
    WiFi.mode(previousMode);
    return false;
  }
  WiFi.disconnect();
  candidate = settings;
  pending = source;
  started = millis();
  if (!waitingForDisconnect) WiFi.begin(candidate.ssid, candidate.password);
  if (source == Source::SerialPort) serialPacket(1, &provisioning, 1);
  if (source == Source::Bluetooth) {
    uint8_t current = provisioning;
    publish(stateChar, &current, 1);
    lastState = current;
  }
  return true;
}

void command(Source source, const uint8_t *rpc, size_t size) {
  if (size < 2 || rpc[1] != size - 2) { error(source, 1); return; }
  error(source, 0);
  uint8_t id = rpc[0];
  if (id == 1) {
    if (source == Source::Bluetooth && !authorized) { error(source, 4); return; }
    Credentials settings{};
    if (!ImprovProtocol::decodeCredentials(rpc + 2, rpc[1], settings)) error(source, 1);
    else if (!start(source, settings)) error(source, 0xff);
  } else if (id == 4 || (source == Source::SerialPort && (id == 2 || id == 3))) {
    if (rpc[1]) { error(source, 1); return; }
    if (id == 2) {
      uint8_t current = state(source);
      serialPacket(1, &current, 1);
      if (current == provisioned) location(source, id);
    } else if (id == 3) {
      result(source, id, {GATE_NAME, GATE_VERSION, ESP.getChipModel(), GATE_NAME});
    } else if (source == Source::Bluetooth && !authorized) {
      error(source, 4);
    } else if (busy() || WiFi.scanNetworks(true) != WIFI_SCAN_RUNNING) {
      error(source, 0xff);
    } else {
      scanSource = source;
      scanSession = session;
    }
  } else error(source, 2);
}

const char *authName(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN: return "NO";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2 EAP";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    case WIFI_AUTH_WAPI_PSK: return "WAPI";
    default: return "UNKNOWN";
  }
}

void finishScan(int count) {
  Source source = scanSource;
  scanSource = Source::Idle;
  if (source == Source::Bluetooth) {
    if (scanSession != generation.load() || !server->getConnectedCount()) return;
    if (!authorized) { error(source, 4); return; }
  }
  if (count < 0) { error(source, 0xff); return; }
  if (source == Source::SerialPort) {
    for (int i = 0; i < count; ++i)
      result(source, 4, {WiFi.SSID(i), String(WiFi.RSSI(i)), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "NO" : "YES"});
    result(source, 4, {});
    return;
  }
  size_t mtu = 261;
  for (const auto &peer : server->getPeerDevices(false))
    if (peer.second.mtu < mtu) mtu = peer.second.mtu;
  ImprovProtocol::WifiList list;
  for (int i = 0; i < count; ++i)
    list.append(WiFi.SSID(i).c_str(), String(WiFi.RSSI(i)).c_str(), authName(WiFi.encryptionType(i)), mtu);
  size_t length = list.finish();
  publish(resultChar, list.bytes, length);
}

class Writes : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    Fragment f{};
    auto value = c->getValue();
    if (!value.length()) return;
    if (value.length() <= sizeof(f.bytes)) {
      memcpy(f.bytes, value.c_str(), value.length());
      f.size = value.length();
      f.session = generation.load();
    }
    if (!f.size || !xQueueSend(fragments, &f, 0)) overflow = true;
  }
};
class Connections : public BLEServerCallbacks {
  void onDisconnect(BLEServer *) override { bleDisconnected(); }
};
void advertise(uint8_t current) {
  BLEAdvertisementData adv, response;
  adv.setFlags(6);
  adv.setCompleteServices(BLEUUID(serviceId));
  char serviceData[6] = {static_cast<char>(current),wifiNetworksCapability,0,0,0,0};
  adv.setServiceData(BLEUUID(uint16_t(0x4677)), decltype(stateChar->getValue())(serviceData, sizeof(serviceData)));
  response.setName(std::string(GATE_NAME).substr(0,29).c_str());
  setupAdvertising.stop();
  setupAdvertising.setAdvertisementData(adv);
  setupAdvertising.setScanResponseData(response);
  setupAdvertising.start();
  advertising = true;
}
void pollBle() {
  bool down = digitalRead(0) == LOW;
  if (down && !pressed) {
    authorized = true;
    authorizedAt = millis();
    if (!server) {
      BLEDevice::init(std::string(GATE_NAME).substr(0,29).c_str());
      auto *own = BLEDevice::createServer();
      static Connections callbacks;
      own->setCallbacks(&callbacks);
      attachBle(own);
      sharedServer = false;
    }
  }
  pressed = down;
  if (!server) return;
  if (authorized && pending != Source::Bluetooth && millis() - authorizedAt >= 60000) authorized = false;
  unsigned active = generation.load();
  if (active != session) {
    radio.used = 0;
    resultChar->setValue("");
    session = active;
    advertising = false;
  }
  uint8_t current = state(Source::Bluetooth);
  bool changed = current != lastState;
  if (changed) {
    publish(stateChar, &current, 1);
    lastState = current;
  }
  if (!server->getConnectedCount() && authorized && (!advertising || changed)) advertise(current);
  if (!authorized && advertising) {
    setupAdvertising.stop();
    advertising = false;
    if (sharedServer && !server->getConnectedCount()) BLEDevice::startAdvertising();
  }
  if (overflow.exchange(false)) {
    xQueueReset(fragments);
    radio.used = 0;
    error(Source::Bluetooth, 1);
  }
  Fragment f;
  if (millis() - lastFragment > 1500) radio.used = 0;
  while (xQueueReceive(fragments, &f, 0)) {
    if (f.session != session) continue;
    lastFragment = millis();
    for (size_t i = 0; i < f.size; i++) {
      auto frame = radio.push(f.bytes[i], false);
      if (frame == ImprovProtocol::Frame::Complete) command(Source::Bluetooth, radio.bytes, 2 + radio.bytes[1]);
      if (frame == ImprovProtocol::Frame::Invalid) error(Source::Bluetooth, 1);
    }
  }
}
}

void attachBle(BLEServer *existing) {
  BLEDevice::setMTU(261);
  server = existing;
  sharedServer = true;
  fragments = xQueueCreate(8, sizeof(Fragment));
  ESP_ERROR_CHECK(fragments ? ESP_OK : ESP_ERR_NO_MEM);
  auto *service = server->createService(BLEUUID(serviceId), 20);
  auto characteristic = [service](char suffix, uint32_t properties) {
    char uuid[sizeof(serviceId)];
    strcpy(uuid, serviceId);
    uuid[sizeof(uuid) - 2] = suffix;
    auto *c = service->createCharacteristic(uuid, properties);
    if (properties & BLECharacteristic::PROPERTY_NOTIFY) c->addDescriptor(new BLE2902());
    return c;
  };
  auto readNotify = BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY;
  stateChar = characteristic('1', readNotify);
  errorChar = characteristic('2', readNotify);
  auto *rpc = characteristic('3', BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  resultChar = characteristic('4', readNotify);
  uint8_t zero = 0;
  uint8_t capabilities = wifiNetworksCapability;
  characteristic('5', BLECharacteristic::PROPERTY_READ)->setValue(&capabilities, 1);
  errorChar->setValue(&zero, 1);
  uint8_t initial = state(Source::Bluetooth);
  stateChar->setValue(&initial, 1);
  static Writes writes;
  rpc->setCallbacks(&writes);
  service->start();
}
void bleDisconnected() { ++generation; }

void begin(Save save, bool webPage, bool restartOnSuccess, bool stationOnly) {
  stationOnlyMode = stationOnly;
  saveSettings = save;
  hasPage = webPage;
  restartAfterSave = restartOnSuccess;
  pinMode(0, INPUT_PULLUP);
  if (save) return;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  storageReady = prefs.begin("og-printer", false);
  Credentials stored{};
  if (storageReady && prefs.getBytesLength("network") == sizeof(stored) &&
      prefs.getBytes("network", &stored, sizeof(stored)) == sizeof(stored) &&
      stored.ssid[0] && !stored.ssid[32] && !stored.password[64])
    WiFi.begin(stored.ssid, stored.password);
}
bool saveStation(const Credentials &) {
  wifi_config_t config{};
  if (esp_wifi_get_config(WIFI_IF_STA, &config) != ESP_OK ||
      esp_wifi_set_storage(WIFI_STORAGE_FLASH) != ESP_OK) return false;
  bool saved = esp_wifi_set_config(WIFI_IF_STA, &config) == ESP_OK;
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  return saved;
}

bool busy() { return pending != Source::Idle || scanSource != Source::Idle || restarting; }
bool connect(const Credentials &credentials) { return start(Source::Web, credentials); }
bool forget() {
  if (!storageReady || (prefs.isKey("network") && !prefs.remove("network"))) return false;
  if (scanSource != Source::Idle) return false;
  if (busy()) error(pending, 3);
  pending = Source::Idle;
  candidate = previous = {};
  WiFi.disconnect(true);
  return true;
}

void poll() {
  if (restarting && millis() - completedAt >= 2000) ESP.restart();
  if (millis() - lastSerial > 1000) uart.used = 0;
  for (int i = 0; i < 265 && Serial.available(); ++i) {
    auto frame = uart.push(Serial.read(), true);
    lastSerial = millis();
    if (frame == ImprovProtocol::Frame::Complete) command(Source::SerialPort, uart.bytes + 9, uart.bytes[8]);
    if (frame == ImprovProtocol::Frame::Invalid) error(Source::SerialPort, 1);
  }
  pollBle();
  if (scanSource != Source::Idle) {
    int count = WiFi.scanComplete();
    if (count != WIFI_SCAN_RUNNING) {
      finishScan(count);
      WiFi.scanDelete();
    }
  }
  if (pending == Source::Idle) return;
  if (waitingForDisconnect && WiFi.status() != WL_CONNECTED) {
    waitingForDisconnect = false;
    WiFi.begin(candidate.ssid, candidate.password);
  }
  bool connected = !waitingForDisconnect && online() && WiFi.SSID() == candidate.ssid;
  if (!connected && millis() - started < 30000) return;
  Source source = pending;
  pending = Source::Idle;
  if (connected && (saveSettings ? saveSettings(candidate) : saveDefault(candidate))) {
    authorized = false;
    if (source == Source::SerialPort) serialPacket(1, &provisioned, 1);
    if (source == Source::Bluetooth) {
      uint8_t current = provisioned;
      publish(stateChar, &current, 1);
      lastState = current;
    }
    location(source, 1);
    restarting = restartAfterSave;
    completedAt = millis();
  } else {
    error(source, connected ? 0xff : 3);
    WiFi.disconnect();
    WiFi.mode(previousMode);
    if ((previousMode & WIFI_MODE_STA) && previous.ssid[0]) WiFi.begin(previous.ssid, previous.password);
    if (source == Source::SerialPort) serialPacket(1, &ready, 1);
    if (source == Source::Bluetooth) authorizedAt = millis();
  }
  candidate = previous = {};
}
}
