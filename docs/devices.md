# Device setup and bench tests

[OpenGate](../README.md) · [Gate library](https://opengate.polyxo.de/gates) · [Browser flasher](https://opengate.polyxo.de/flash)

Choose the exact model in the library for wiring, sample downloads and the test plan for the current firmware. The notes below cover network setup, drivers and protocol details. Paths in commands are relative to the repository root.

## Local REST API

Each Gate with a web page lists its HTTP methods, paths and curl examples under **REST API** in the library. Run requests against the same board address as the device page. Use the example address on the Gate’s own access point or the board’s IP on your trusted LAN. Setup-only endpoints close with the Wi-Fi portal.

For example, join `OpenGate-Counter` and run `curl http://192.168.4.1/count`. After five presses the board returns `{"count":5}`. Reading the count leaves it unchanged.

Epson TM-T20II, TSC TTP-244 Pro and Zebra ZP450 accept text jobs at `POST /api/print`. Send a URL-encoded `text` field and the header `X-OpenGate: 1`. A 202 response confirms submission. Check the paper before repeating a request after a timeout.

Run `tests/rest-api/run.sh` with C++17 to exercise the counter and printer handlers with simulated inputs.

## Optional HTTP printing

USB Print Bridge, Brother QL USB, P-touch CUBE, HL-1110, HP LaserJet P2015, Epson TM-T20II, TSC TTP-244 Pro and Zebra ZP450 can receive printer-ready jobs from a web app without a desktop printing service. The new port is closed by default. Existing RAW, text, LPR and IPP services keep their own settings.

1. Connect the powered printer to the Gate. Join the Gate’s setup Wi-Fi and open [Printer network](http://192.168.4.1/network).
2. Under **HTTP printing**, enter one exact web app origin, including its non-default port if applicable. Use HTTPS or a local development origin such as `http://localhost:3000`. Leave it blank for clients that omit the Origin header, such as curl.
3. Choose **Enable HTTP printing** and copy the key. Anyone on the setup access point can manage it. Use a trusted network and protect the setup Wi-Fi. HTTP sends the key and data unencrypted. Keep the key out of URLs, logs and public web bundles.
4. Return to the same LAN as the Gate. Open the web app, use the device’s private IP or .local name, and approve local network access if prompted. Browser support for HTTPS pages connecting to HTTP devices varies. For the included [print example](../public/examples/http-print.html), serve the site and open `/examples/http-print.html` at the allowed origin. The page can generate text labels for the QL-700 on DK-22205 or PT-P710BT on 12 mm laminated tape. For other printers, select a trusted printer-ready file.
5. On the setup page, **Save and replace key** invalidates the previous key. **Disable and revoke key** closes port 8080 and removes the setting. The board remembers each USB vendor/product ID across restarts. Two printers with the same IDs share the setting. Unplugging closes the listener until a configured model is attached again.

The [browser helper](../public/examples/http-print.mjs) accepts a Uint8Array or Blob for one job. Call it from the print button handler with the configured host, the user’s key and the rendered job.

```js
import { printRaw } from "/examples/http-print.mjs";

await printRaw(host, key, job);
```

For direct integration send `POST /api/print/raw` on port 8080 with `X-OpenGate-Key`, `Content-Type: application/octet-stream` and a known Content-Length of 1 byte to 16 MiB. Browsers supply the length for a Blob or Uint8Array. Chunked and compressed requests are rejected. The browser’s OPTIONS preflight never starts a job. Example for the QL-700 with a 62 mm continuous roll and Editor Lite off, after setting OPENGATE_KEY and GATE_HOST locally:

```sh
curl -H "X-OpenGate-Key: $OPENGATE_KEY" -H 'Content-Type: application/octet-stream' \
  --data-binary @public/examples/ql700-62mm.bin "http://$GATE_HOST:8080/api/print/raw"
```

The Gate streams bytes directly to USB. Render the job for the specific model and media first. PDF, PNG and HTML work only when the printer itself accepts them. A 200 response with `{"transferred":true}` confirms USB transfer. It cannot verify paper output. An interrupted transfer may already have printed part or all of a job. Check the printer before retrying.

| HTTP status | Meaning |
| --- | --- |
| 400, 411, 413, 415, 431 | Check request framing, length, size and content type |
| 403 | Wrong key or origin. Browsers may hide responses to disallowed origins |
| 408 | Request timed out. Jobs allow 15 seconds of inactivity and 5 minutes total |
| 409 | Another job owns the USB printer |
| 502, 503 | USB transfer failed or printer unavailable |

Run `tests/http-print/run.sh` for the simulated printer and HTTP tests.

## Starter hardware

Both examples use the **ESP32-S3-DevKitC-1**. Their setup networks use shared demo passwords. Use them on a trusted bench and change the credentials in the firmware before wider deployment.

- [**USB Print Bridge**](https://opengate.polyxo.de/gates/usb-print-bridge) creates the network `OpenGate-Print` with password `print-local`. It sends LPR/LPD jobs on TCP 515 (queue `lp`) and RAW TCP jobs on port 9100 to a USB Printer Class bulk-OUT endpoint. Supply a powered host connector on native USB and use a host-side driver that emits printer-ready bytes. With an HP LaserJet P2015 connected, the bridge also accepts driverless IPP Everywhere and AirPrint jobs.
- [**Bench Counter**](https://opengate.polyxo.de/gates/bench-counter) creates the network `OpenGate-Counter` with password `count-local`. It counts normally open dry-contact closures between GPIO4 and GND and serves the count over HTTP. The counter resets on reboot.

**Windows LPR setup (USB Print Bridge 0.5.0).** Add a printer manually using a Standard TCP/IP Port and the Gate IP address. On the setup access point use `192.168.4.1`. Under **Custom → Settings**, choose **LPR**, enter queue name **lp**, enable **LPR Byte Counting Enabled**, and clear **SNMP Status Enabled**. Select the driver for the attached printer and print a Windows test page. The bridge streams one printer-ready job at a time. Windows handles spooling and copies. An interrupted transfer can leave a partially printed job.

## USB Power Switch

The [USB Power Switch build guide](../gates/usb-power-switch/gate.json) covers the YD-ESP32-S3 V1.4 circuit and a TPS2051BDBVR. Keep the USB-OTG jumper open. GPIO4 controls the switch and GPIO5 monitors its fault output. Reserve the modified USB socket for a dedicated low-current light. Flash and power the board via COM. Check VBUS with a meter before attaching the light. Physical validation is pending.

## OpenGate Base and Brother QL USB

Flash **OpenGate Base** for a board-only check. Join `OpenGate-Base` with password `opengate-local` and open `http://192.168.4.1/`. The `/status` endpoint reports the active firmware, chip and free heap as JSON. Shared firmware code lives in `firmware/OpenGate/src/`.

Flash **Brother QL USB** for the QL-500, QL-550, QL-560, QL-570, QL-700 or QL-800. Use a powered USB host adapter on native USB and a data cable to the printer. Turn off Editor Lite if present. Join `OpenGate-QL500` with the same password and check the printer model on the device page. The shared firmware accepts the six configured USB identities. The sender selects the model and media and generates the raster job with [brother_ql](https://github.com/pklaus/brother_ql).

On macOS, add an IP printer with the Gate hostname shown on its network page, HP Jetdirect – Socket (port 9100), and the Brother CUPS driver for the connected model. For the QL-700, disable bidirectional communication and select the loaded roll manually. A physical QL-700 printed both a raster sample and a driver-rendered PDF on 62 mm DK-22205 tape using the shared USB Print Bridge transport. The QL Gate release still needs a hardware test.

Download the model-specific test label before joining the device network. Load black-on-white **62 mm continuous DK tape**, then run the command on the Gate page. For the QL-500, use `nc -w 2 192.168.4.1 9100 < ql500-62mm.bin` from the download directory on macOS and cut manually. The other samples request an automatic cut. The sample generator is in `gates/brother-ql500/examples/`.

Connect the UART bridge to a desktop browser with Web Serial support (Chrome or Edge), select the Gate and choose **Connect & flash**. Confirm the board and installation in the dialog. If the board cannot sync, hold BOOT, tap RESET and release BOOT, then retry. Installing firmware replaces the previous Gate. Check the Gate’s manual test plan on the physical hardware.

## Set up Wi-Fi with Improv

Select the installed Gate in the flasher. Under **Set up Wi-Fi**, choose **USB** or **Bluetooth**. The ESP32 scans nearby 2.4 GHz networks. The browser sends the credentials directly to the board.

- **USB** — Connect the UART port with a data cable, close the installer or serial monitor, then choose **Scan via USB** and select the board’s port. The serial service runs at 115200 baud. Native USB stays available for the peripheral.
- **Bluetooth** — Press BOOT on the running board, choose **Scan via Bluetooth** and select the board within one minute. For AirUSB, Victron, BenQ, NIBE and IKEA VINDRIKTNING, wait for the offline ESPHome device to advertise, select it and press BOOT when prompted. On Tera and Roland Gates, disconnect any active keyboard or MIDI host first.

Choose a network, enter its password if needed and click **Set up over USB** or **Set up over Bluetooth**. If the board’s Bluetooth pairing window has expired, press BOOT again. Switching methods clears the selected board, network and password.

Bluetooth sends one [Improv Wi-Fi response](https://www.improv-wifi.com/ble/) with as many complete entries as the connection allows. If a network is hidden or missing, use **Enter manually** or scan over USB. To enable Bluetooth scanning on older installs, flash the latest firmware for the same Gate.

Open the returned device URL on the same LAN if the Gate provides a web page. The printer setup portal and Improv share saved credentials. A printer configured by either method can forget its network at `http://192.168.4.1/network` through its access point. On ESP3D, configure Wi-Fi while the machine is idle. Its setup AP closes during association and the bridge restarts after saving. The ESP3D 3.1.3 settings reader supports up to 31 bytes for the network name and 63 for the password.

For a bench check, try a wrong password, retry with the correct password, and power-cycle the board to verify reconnection. Repeat over the other transport and check the attached peripheral. The protocol is documented in the [Improv Serial specification](https://www.improv-wifi.com/serial/) and [Improv BLE specification](https://www.improv-wifi.com/ble/).

## Receipt, shipping and office printers

These profiles share the USB transport and RAW TCP port 9100. Each Gate lists its reference project, media, driver setup and a downloadable test job. Hardware validation with the OpenGate build is pending.

**Home Wi-Fi and discovery.** Join the Gate access point and open `http://192.168.4.1/network`. Enter a 2.4 GHz network name and password. The ESP saves credentials after association. The page shows its unique `.local` name and LAN address. From that LAN, discover the RAW print queue through Bonjour or add port 9100 manually. Rejoin the Gate access point to change or forget the saved Wi-Fi. The HTTP status page shows basic paper and error flags when the printer implements USB Printer Class status. `/printer-id` exposes its IEEE 1284 identification string when available. [CUPS network printing](https://www.cups.org/doc/network) · [USB Printer Class](https://www.usb.org/sites/default/files/usbprint11a021811.pdf)

**AirPrint and IPP Everywhere on the HP LaserJet P2015.** Flash USB Print Bridge 0.5.0 or HP LaserJet P2015 0.4.0. Connect the powered printer to native USB. With the iPhone on the same local Wi-Fi, open a document and choose **Share → Print → Printer → HP LaserJet P2015**. The Gate publishes the Apple `_universal` and PWG `_print` subtypes of `_ipp._tcp` when it claims USB device `03f0:3817`. Unplugging the printer withdraws its queue and closes port 631. Other USB printers on the generic bridge use RAW or LPR. The dedicated P2015 Gate also offers its printer profile for manual configuration.

Use `ipp://<gate-hostname>.local:631/ipp/print` for direct IPP setup. Clients send W8 Apple Raster or monochrome PWG Raster. The Gate streams PCL 5 to USB for one-sided A4 output at 300 or 600 dpi. Job completion reports the final USB transfer. Physical iPhone discovery and paper output with these builds await a bench test. [Apple deployment guide](https://support.apple.com/guide/deployment/dep3b4cf515/web) · [PWG IPP Everywhere](https://www.pwg.org/ipp/everywhere.html) · [Raster implementation and MIT license](https://github.com/WARMW00D/ESP32-S3-PrintServer/tree/a08ae8471f544674274d60ccd842d775896b04a0)

Run `tests/p2015/run.sh` with C++17, Python 3 and libcups to check the IPP job lifecycle, HTTP framing, PCL output and independent CUPS-generated PWG and URF documents. With the Gate connected, run `ipptool -t ipp://<gate-hostname>.local:631/ipp/print get-printer-attributes.test` and print the bench document described in the catalog.

| Gate | Preparing a print job | Reference project |
| --- | --- | --- |
| Zebra ZP450 | Submit ZPL, use the UPS Zebra driver or type one line for a 4 × 6 inch label in the browser. | [mckinlk/esp32-zp450-print-server](https://github.com/mckinlk/esp32-zp450-print-server) |
| Epson TM-T20II | Type a plain ASCII receipt into the browser for feed and cut, or send an ESC/POS job. Select USB Printer Class on the printer. | [itelmex/USB_PRINTING_WITH_ESP32S3](https://github.com/itelmex/USB_PRINTING_WITH_ESP32S3) |
| HP LaserJet P2015 | Use IPP with PWG Raster or URF, or select a generic PCL 5e or PostScript driver for RAW TCP. | [WARMW00D/ESP32-S3-PrintServer](https://github.com/WARMW00D/ESP32-S3-PrintServer) |
| TSC TTP-244 Pro | Type one line for 50 × 25 mm stock with a 3 mm gap or send a TSPL job prepared for your media. | [arslansadiq87/print-server-esp32-s3](https://github.com/arslansadiq87/print-server-esp32-s3) |

## P-touch CUBE and USB barcode scanners

The CUBE Gate reuses the QL-500's USB Printer Class transport. It selects a profile using the USB vendor and product IDs. PT-P710BT (CUBE Plus) and PT-P910BT (CUBE Pro/XP) take different raster data. Each has its own downloadable 12 mm laminated TZe test label. The PT-P710BTH variant needs the Plus USB ID. The PT-P300BT and PT-P320BT receive jobs by Bluetooth only.

The Tera Gate uses the shared USB HID boot-keyboard reader and a US-layout scan decoder. Additional scanner models can reuse them when they expose a boot-keyboard interface and send a carriage return after each scan. The firmware exposes the latest completed scan over HTTP and sends scans to a paired Bluetooth LE keyboard host. Configure the scanner and the receiving keyboard layout as described on the Gate page. Physical compatibility checks are pending for both Gates.

## USB HID to WiFi

Connect one dedicated USB boot keyboard or mouse through a powered host adapter on native USB. Flash over UART, provision a trusted LAN with Improv and note the IP. Open a serial monitor at `115200` baud and tap RESET to see the new board token. Unlock the board page with that token. Use **Go live** to see a key or button name, select **Use … as trigger**, then **Stop** before saving a rule. The eight slots survive a restart. Choose **Actions only** to send fixed HTTP or MQTT messages without exposing live input.

The [API and bench test](../gates/usb-hid/gate.json) cover mode selection, rules and the authenticated WebSocket on port 81. In live mode, subtract successive `x`, `y` and `scroll` values from `GET /status` for relative motion between polls. These totals start at zero each time you activate the mode. They are independent of any desktop pointer. Keyboard names use US physical positions. Boot mouse fallback has no wheel. Run `tests/usb-hid/run.sh` after building the Gate for simulated input checks.

> All network traffic is unencrypted. Keep the token private and use dedicated controls. Live mode remains active when the browser closes. Select **Stop** or disconnect the device to end it. The board stores rules and broker credentials in flash and keeps no input history. Hardware testing is pending.

## Ulanzi D100H Dial

The [D100H Gate](../gates/ulanzi-d100h/gate.json) pairs directly over Bluetooth LE. Set up Wi-Fi with Improv and open the board IP. Choose a free slot with the Bluetooth button underneath the dial, then hold that button for three seconds. When the light flashes, hold **BOOT** on the board and choose **Pair dial**. Keep just one D100H in pairing mode.

Press a key and choose **Use last input** to identify it. Assign separate actions to the seven keys, dial press and both directions. For example, publish `up` and `down` to `studio/level` for clockwise and counterclockwise steps. MQTT can reuse a connection during fast turns. Slow webhooks can cause skipped steps. Check the counters at `GET /status`. Hold **BOOT** for changes, including tactile feedback. Use a trusted LAN since HTTP and MQTT are unencrypted.

The firmware uses [HamDial’s D100H vendor protocol](https://github.com/ftl/hamdial/blob/eaf5b13247e21de88502eff4521141b9f6976263/doc/protocol.md). Run `sh tests/ulanzi-d100h/run.sh` for simulated reports. Testing on a physical dial is pending.

## Elgato Stream Deck MK.2

Use the [15-key MK.2](../gates/elgato-stream-deck-mk2/gate.json) with USB ID `0fd9:0080` and a powered host adapter. Open the board address and initialize icon storage on first use. Select a key and save its label, optional image and action together. Hold **BOOT** to authorize settings changes. This also opens the Improv Bluetooth setup window for 60 seconds. Use a private LAN for HTTP and MQTT.

For a Home Assistant webhook, use the HTTP POST action with your local webhook URL. The message is the plain text body. For MQTT, enter the broker IPv4 address and credentials, then assign a topic such as `studio/light/set` and the payload `TOGGLE`. The indicator is independent of the action. Have the automation publish `ON` or `OFF` to `opengate/deck/1/state` for the top left key, or update the indicator over HTTP.

```sh
curl -H 'X-OpenGate: 1' -d 'key=1&state=ON' http://GATE-IP/state
```

## EnOcean USB 300

The [EnOcean bridge](../gates/enocean-usb-300/gate.json) carries ESP3 telegrams over a single raw TCP connection on port 8880 at 57600 baud, 8N1. Use an ESP3 application with a TCP transport. The Gate reports byte counts at `/status`. It leaves device pairing and telegram decoding to the client.

## Read-only USB file server

Attach a trusted FAT32 stick to powered native USB and open the [file server](../gates/usb-file-server/gate.json). Every client on the LAN can browse and download the contents. To verify a transfer, place a known file in a folder and compare the downloaded digest with the original.

```sh
curl -fG --data-urlencode 'path=/Reports/sample.csv' http://GATE-IP/download -o downloaded.csv
shasum -a 256 downloaded.csv
```

## Bluetooth sensors over Wi-Fi

Flash one sensor profile per board. The ESP32-S3 shares its radio between Bluetooth LE scans and your 2.4 GHz Wi-Fi network. No external receiver is needed. Open the board’s IP address to see the last report from each matching sender, or read the `sensors` array at `GET /status`. Use `age_s` to check freshness. A report disappears after 60 seconds without an update.

- [RuuviTag](../gates/ruuvitag/gate.json) accepts RAWv2 (format 5). A tag can omit individual readings.
- [Govee H5075](../gates/govee-h5075/gate.json) uses active scans to check the model name. Disconnect the phone app if reports stop.
- [Tilt Hydrometer](../gates/tilt-hydrometer/gate.json) shows color, temperature and specific gravity. App calibration offsets do not apply.
- [QUICKLYNKS BM2](../gates/quicklynks-bm2/gate.json) requires your monitor’s Bluetooth address before it decodes voltage and charge. Clearing the address stops readings. The Gate does not download history.

The other three profiles can show eight senders or filter by a saved address. Hold **BOOT** while saving or clearing an address. This also opens the Improv setup window for one minute. Use a trusted network because HTTP is unencrypted and Bluetooth addresses do not authenticate senders. Hardware verification is pending.

To run the packet tests, install the mbedTLS development headers and library and run `tests/ble-sensors/run.sh`.

## JURA E8 and Victron SmartShunt

The [E8 monitor](../gates/jura-e8/gate.json) uses the EF533M service interface. Check signal levels and the Gate-specific UART pins before connecting. Confirm that the reported profile is EF533. Compare the drink count before and after preparing a drink at the machine.

The [SmartShunt receiver](../gates/victron-smartshunt/gate.json) uses Bluetooth only for battery data. Set the MAC and encryption key in the board's web page while holding **BOOT**, which also opens the Improv setup window. Disconnect VictronConnect to resume broadcasts. Check `fresh` at `/status` before using any reading. After 30 seconds without an update the Gate omits the measurements.

Run `sh tests/usb-instruments/run.sh` for the host-side protocol and file path checks. All five profiles still need physical testing.

## USB parcel scales

**USB Parcel Scale to Wi-Fi** reads USB HID POS postal and shipping scales. Join `OpenGate-Scale` with `opengate-local` and open `http://192.168.4.1/`, or provision a 2.4 GHz LAN through Improv. A shipping application can poll `/weight` and use the numeric `value` with its native `unit` when `stable` is true. Motion, overload, disconnects and ten seconds without a fresh measurement clear the usable weight. The firmware discovers the weight report from the HID descriptor. The DYMO M10 is the representative product. Bench testing is pending. [Wiring and test plan](../gates/usb-parcel-scale/gate.json).

## USB RFID and NFC readers

**USB RFID & NFC Reader to Wi-Fi** displays the latest tag identifier and exposes it at `GET /tag` on a provisioned 2.4 GHz LAN. USB HID boot-keyboard readers send their configured identifier followed by Enter. APDU-level CCID readers with a contactless slot and PC/SC GET DATA support return the tag UID as uppercase hexadecimal. A sequence number distinguishes repeated scans, including identifiers with leading zeros. The ACS ACR1252U is the representative CCID reader. Hardware testing is pending. [Setup and test plan](../gates/usb-rfid-nfc/gate.json).

## USB GPS and GNSS receivers

**USB GPS / GNSS Receiver to Wi-Fi** reads NMEA GGA and RMC from a native USB CDC-ACM receiver. Flash the ESP32-S3 via USB-to-UART, connect the receiver to powered native USB and join a trusted 2.4 GHz LAN through the flasher. Open the returned address or poll `GET /position` for signed latitude, longitude and UTC fix time. A void fix, a disconnect or a five-second timeout clears the coordinates. The SparkFun NEO-M9N GPS-15733 is the representative receiver. Bench testing is pending. [Setup and test plan](../gates/usb-gnss/gate.json).

## RØDE NT-USB microphone

Connect the [original NT-USB](https://rode.com/en-int/products/nt-usb) to powered native USB on an N8R8 or N16R8 DevKitC-1. Set up a private LAN via Improv. Anyone with network access to this Gate can listen. Use headphones and obtain consent before streaming. Open the Gate IP to listen or download a ten-second WAV. Only one listener or download can run at a time. Connect GPIO4 to GND to mute network output. Release it and start a fresh session to resume.

The Gate serves `/status` on port 80. Port 81 serves `/live.wav` and `/sample.wav` as 48 kHz, 16-bit PCM. The microphone determines the channel count. For a test with VLC, open `http://GATE-IP:81/live.wav`. Run `tests/usb-microphone/run.sh` to verify the WAV format. [Wiring and bench checks](../gates/usb-microphone/gate.json).

## NEEWER PL81 PRO

The [PL81 PRO](https://neewer.com/products/neewer-pl81-pro-professional-led-streaming-light-66602998) accepts brightness and color temperature commands directly over USB. Use a powered host adapter that supplies the lamp with 5 V / 2 A and keeps that supply isolated from the board’s USB power. Connect a single panel with a data cable. The native USB port carries the data. Flash through UART.

The [documented protocol](https://github.com/m-rk/neewer-usb-control) uses a CH340 at 115200 baud, 8N1. Many devices share USB ID `1a86:7523`. Turn the dial once after each connection so the Gate receives a valid report before it sends settings. The [web page and API](../gates/neewer-pl81-pro/gate.json) support 0–100% brightness and 19 temperature steps from 2900 K to 7000 K. Zero brightness leaves USB power on.

## NEEWER BASICS BP66

The [BP66](https://neewer.com/products/neewer-bp66-basic-2-pack-bi-color-video-light-panel-lighting-kit-66606117) takes power over USB. OpenGate operates its three inline buttons through an isolated adapter. Each panel keeps its own 5 V / 2 A supply. This requires access to the button contacts. Use a 3.3 V active-high driver with pull-downs and three independent normally open dry contacts per controller. Follow the [wiring and isolation checks](../gates/neewer-bp66/gate.json) before attaching either panel.

| Button | Panel A GPIO | Panel B GPIO | API action |
| --- | --- | --- | --- |
| Power | 4 | 7 | `toggle` |
| Brighter | 5 | 8 | `up` |
| Dimmer | 6 | 9 | `down` |

Use the local page or send one request per press. To brighten panel A, run `curl -X POST -H 'X-OpenGate: 1' http://GATE-IP/api/a/up`. Replace `a` with `b` for panel B. A successful response confirms one 150 ms contact pulse. The API has no feedback from the lamp. Check the panel before retrying. Use a trusted LAN since the header is public.

## BenQ ScreenBar Halo

This Gate replaces the Wi-Fi controller in the [ESPBoards bridge](https://github.com/ESPBoards/screenbar-halo-bridge/tree/v1.0.0). It requires a first-generation Halo and a second ESP32-S3 Super Mini with the separate v1.0.0 radio image. Review the upstream radio limitations before use. Follow the [two-board wiring guide](../gates/benq-screenbar-halo/gate.json), then open the ESPHome page, press **Pair remote** and turn the dial. Front and back share brightness and color temperature. Home Assistant can also discover the controller through ESPHome.

## NIBE F-series

Confirm MODBUS40 support for the exact pump and have the [isolated RS-485 gateway](../gates/nibe-f-series/gate.json) installed by a qualified professional. Keep the Gate powered whenever MODBUS40 is enabled. Disable that accessory before updating or disconnecting the board to avoid a pump alarm. Use the local frame counter to check traffic. In [Home Assistant](https://www.home-assistant.io/integrations/nibe_heatpump/) select NibeGW, the matching model and UDP read port 9999. The Gate acknowledges accessory telegrams but rejects register writes.

## Air quality and temperature

The [IKEA VINDRIKTNING Gate](../gates/ikea-vindriktning/gate.json) listens to the PM1006 inside the unit. It requires soldering and a level shifter. Keep the IKEA controller and fan connected. The Gate receives a 9600 baud signal on GPIO4 and displays PM2.5 in µg/m³ on its local ESPHome page and in Home Assistant. Values expire after 90 seconds of silence.

The USB monitors below use a powered native host adapter. Flash through USB-to-UART, set up a private LAN via Improv and open the device IP. Poll `GET /readings` for JSON. Each measurement expires independently after 15 seconds. Missing fields are returned as `null`.

| Model | USB ID | Measurements |
| --- | --- | --- |
| [TFA AIRCO2NTROL MINI 31.5006.02](../gates/tfa-airco2ntrol-mini/gate.json) | `04d9:a052` | `co2_ppm`, `temperature_c` |
| [PCsensor Gold TEMPer V1.4](../gates/usb-temper/gate.json) | `0c45:7401` | `temperature_c` for the internal FM75 sensor |
| [PCsensor TEMPerHUM](../gates/usb-temper/gate.json) | `0c45:7402` | `temperature_c`, `humidity_pct` for the SHT1x revision |

Check the PCsensor revision before relying on the measurements. Several devices use the same USB IDs with different sensors. Keep the sensor away from the board's heat.

## Wired serial instruments

The [FTDI Friend Gate](../gates/ftdi-friend/gate.json) forwards raw bytes between the USB adapter and one TCP client on port 8880. Check the target's TTL logic voltage before connecting it. Use a private LAN. Any client with access to the port can send data. The Gate uses 8N1 with no flow control and defaults to 9600 baud at boot.

Use the local page or run `curl -H 'X-OpenGate: 1' -d 'baud=115200' http://GATE-IP/baud`. Choose 9600, 19200, 38400, 57600 or 115200. A speed change closes the client connection. Check `GET /status` for the applied speed and byte counters. Run `tests/usb-instruments/run.sh` to check the USB descriptors, sensor decoders and FTDI rate settings on a computer.

## USB webcams

**USB Webcam to Wi-Fi** serves live video and JPEG snapshots from UVC cameras that offer MJPEG at USB Full-Speed. Flash an ESP32-S3-DevKitC-1 N8R8 or N16R8 through USB-to-UART, connect the webcam through a powered native USB host adapter, and provision a trusted 2.4 GHz LAN with Improv. Open the returned address for the live view. A single viewer can read MJPEG at `http://<gate-ip>:81/stream` while other clients fetch `/snapshot.jpg` or `/status` on port 80. The driver requests the first advertised MJPEG resolution and prefers 15 fps. The usable rate depends on the camera and USB bandwidth. Frames up to 192 KiB are buffered in PSRAM. See the [Gate and hardware test plan](../gates/usb-webcam/gate.json). Physical testing is pending.

## USB document scanners

**AirUSB Document Scanner** shares a powered USB Full-Speed scanner with one Windows or Linux computer over Wi-Fi. Flash the ESP32-S3-DevKitC-1 **N16R8** via its UART connector and attach the scanner to native USB. Join `OpenGate-AirUSB` with password `opengate-local` and enter your 2.4 GHz LAN credentials at `http://192.168.4.1/`. The Gate page lists the USB/IP attach and detach commands and the A4 scan test. Hardware validation is pending. [AirUSB firmware and wiring](https://github.com/M-Abozaid/airusb/tree/38b671f3bf8bcd43736de23231143f23f6c4b233)

The scanner Gate uses ESPHome and ESP-IDF. To build it individually or as part of the full firmware catalog, install `gates/airusb-scanner/requirements.txt` in an active Python virtual environment. Run `npm run firmware -- airusb-scanner` to package its factory image and source archive.

## Silhouette Cameo

Use the [Cameo guide](../gates/silhouette-cameo/README.md) to identify the plotter, export a job from Inkscape and test a 10 mm square with a pen. The prepared pen file is for the Cameo 3 only. For other models, export the SVG with the matching profile.

## ESP3D Gates

The 3D Printer, CNC and Sand Table Gates run [ESP3D 3.1.3 by luc-github and contributors](https://github.com/luc-github/ESP3D/tree/v3.1.3). Each install includes the matching [ESP3D WebUI 3.1.0](https://github.com/luc-github/ESP3D-WEBUI/tree/v3.1.0) for Marlin printers, Grbl CNC controllers or Grbl sand tables. Flash the ESP32-S3 daughterboard and connect it to the machine controller’s TTL UART. See each Gate for signal levels, pin assignments and the first status query. The cover photos identify representative hardware. Physical compatibility tests are pending.

## Power, metering and MIDI Gates

| Gate | Device connection and network output | Firmware sources |
| --- | --- | --- |
| [APC Back-UPS BR1000G](../gates/apc-br1000g/gate.json) | USB HID to read-only NUT on port 3493. Reports mains status, charge and remaining runtime as available. | [Driftah9’s HID driver and APC quirks](https://github.com/Driftah9/esp32-s3-nut-node/tree/820e339c424b74806709f7f381f62b076abfcd69/src/current/main) |
| [Roland F-20](../gates/roland-f20/gate.json) | USB piano to BLE MIDI and RTP-MIDI on port 5004. Uses a powered USB host connector on the DevKitC-1. | [Saulo Veríssimo and Liam Jones’ Piano BLE Bridge](https://github.com/guitarbeat/esp32-midi-bridge/tree/b4b348881d60d21bdff750b062c752ff369ce1dc) |
| [SML electricity meter](../gates/sml-meter/gate.json) | Optical UART to local MQTT. Import and export in kWh and active power in W, where supplied by the meter. | [Olliiiver’s parser](https://github.com/olliiiver/sml_parser/tree/ef973bd979042c3a35ea8755604be23c8fa93949) and [Lars Wessels’ reference design](https://github.com/lrswss/esp32-sml-multi-reader/tree/f7d1959c4fff424bfd75a27d07f9ed0e54a3a0e9) |
| [Victron SmartSolar MPPT 75/15](../gates/victron-smartsolar/gate.json) | Receive-only VE.Direct to a local web page and the ESPHome integration for Home Assistant. | [KinDR007 and contributors’ VE.Direct component](https://github.com/syssi/esphome-victron-vedirect/tree/06ba004fefeda253fe646aa303e407e29d5b88fb/components/victron) |

Physical testing with these four OpenGate builds is pending. For the Victron build, install its pinned requirements in a Python virtual environment and activate it before running `npm run firmware -- victron-smartsolar`.
