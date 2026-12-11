# APC Back-UPS BR1000G

OpenGate adapts the USB HID host, report descriptor decoder, feature polling, APC quirks and state handling from Driftah9’s ESP32-S3 NUT Node. The upstream project declares the driver MIT in its README. Its BR1000G report map and physical compatibility report apply to the upstream build. [Driver at commit 820e339](https://github.com/Driftah9/esp32-s3-nut-node/tree/820e339c424b74806709f7f381f62b076abfcd69/src/current/main) · [License declaration](https://github.com/Driftah9/esp32-s3-nut-node/blob/820e339c424b74806709f7f381f62b076abfcd69/README.md#license) · [BR1000G report map](https://github.com/Driftah9/esp32-s3-nut-node/blob/820e339c424b74806709f7f381f62b076abfcd69/docs/HID_REPORT_MAP.md)

This profile selects APC USB ID 051d:0002, tracks charge validity separately, and uses an externally powered native USB port. OpenGate supplies the read-only NUT command handler and Wi-Fi setup. WiFiManager 2.0.17 by tzapu provides the provisioning portal under MIT. Its notice is in the licenses directory. [NUT protocol](https://networkupstools.org/docs/developer-guide.chunked/net-protocol.html) · [WiFiManager](https://github.com/tzapu/WiFiManager/tree/v2.0.17)

Build with PlatformIO using the supplied platformio.ini. The setup and hardware test plan are in gate.json.
