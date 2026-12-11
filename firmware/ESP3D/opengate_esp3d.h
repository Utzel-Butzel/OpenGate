// OpenGate serial daughterboard configuration for ESP3D v3.1.3.
// This guard also skips the upstream example configuration.
#ifndef _CONFIGURATION_H
#define _CONFIGURATION_H

#define COMMUNICATION_PROTOCOL RAW_SERIAL
#define ESP_SERIAL_OUTPUT USE_SERIAL_1
#define ESP_RX_PIN 17
#define ESP_TX_PIN 18
#define SERIAL_RX_BUFFER_SIZE 512
#define WIFI_FEATURE
#define HTTP_FEATURE
#define WS_DATA_FEATURE
#define TELNET_FEATURE
#define DISABLE_TELNET_WELCOME_MESSAGE
#define FILESYSTEM_FEATURE ESP_LITTLEFS_FILESYSTEM
#define ESP_SAVE_SETTINGS SETTINGS_IN_EEPROM

#endif
