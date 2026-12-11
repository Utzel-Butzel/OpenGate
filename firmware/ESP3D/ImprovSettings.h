#pragma once
#include <EEPROM.h>
#include <GateImprov.h>
#include <core/esp3d_settings.h>

inline bool saveStationSettings(const GateImprov::Credentials &c) {
  // ESP3D 3.1.3 reads at most 32/64 bytes, including the terminating NUL.
  if (!ESP3DSettings::isValidStringSetting(c.ssid, ESP_STA_SSID) ||
      !ESP3DSettings::isValidStringSetting(c.password, ESP_STA_PASSWORD) ||
      strlen(c.ssid) == 32 || strlen(c.password) == 64) return false;

  // Commit one copy of ESP3D's EEPROM record so a reset cannot mix old and new settings.
  if (!EEPROM.begin(2048)) return false;
  EEPROM.writeBytes(ESP_STA_SSID, c.ssid, sizeof(c.ssid));
  EEPROM.writeBytes(ESP_STA_PASSWORD, c.password, sizeof(c.password));
  EEPROM.write(ESP_STA_IP_MODE, DHCP_MODE);
  EEPROM.write(ESP_RADIO_MODE, ESP_WIFI_STA);
  bool saved = EEPROM.commit();
  EEPROM.end();
  return saved;
}
