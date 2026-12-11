#pragma once
#include "ImprovProtocol.h"

class BLEServer;

namespace GateImprov {
using Credentials = ImprovProtocol::Credentials;
using Save = bool (*)(const Credentials &);

// Without a custom backend, reuse the existing printer NVS record and reconnect at boot.
void begin(Save save = nullptr, bool webPage = true, bool restartOnSuccess = false,
           bool stationOnly = false);
void poll();
bool busy();
bool connect(const Credentials &credentials);
bool forget();
// Commit to the station settings used by WiFiManager.
bool saveStation(const Credentials &settings);

// Profiles with BLE peripherals register on the same GATT server.
void attachBle(BLEServer *server);
void bleDisconnected();
}
