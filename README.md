# OpenGate

**Give a USB printer Wi-Fi, read a parcel scale from a browser, or turn a foot switch into a packing counter.** OpenGate runs on an ESP32-S3. Each device gets its own firmware, called a *Gate*, which you can install directly from your browser.

[**Website**](https://opengate.polyxo.de) · [**Find your device**](https://opengate.polyxo.de/gates) · [**Flash a board**](https://opengate.polyxo.de/flash) · [Setup guides](docs/devices.md) · [Contributing](#contribute-a-gate)

<p align="center">
  <a href="https://opengate.polyxo.de/gates/usb-print-bridge"><img src="public/images/usb-printer-cutout.webp" width="31%" alt="Share a USB printer over Wi-Fi"></a>
  <a href="https://opengate.polyxo.de/gates/bench-counter"><img src="public/images/foot-switch-cutout.webp" width="31%" alt="Count packed boxes with a foot switch"></a>
  <a href="https://opengate.polyxo.de/gates/brother-ql500"><img src="public/images/ql-printer-cutout.webp" width="31%" alt="Print shipping labels on a Brother QL"></a>
</p>

## Try it with just the board

You need an **ESP32-S3-DevKitC-1**, a USB data cable and desktop Chrome or Edge. The library and flasher work without an account, API key or local build.

1. Connect your computer to the board’s **UART** port. Leave the native **USB** port free for a peripheral.
2. Open [OpenGate Base in the flasher](https://opengate.polyxo.de/flash?gate=opengate-base). Click **Connect & flash**, choose the serial port and confirm **Install**. This replaces the firmware on the board.
3. Join the board’s Wi-Fi network `OpenGate-Base` with password `opengate-local`. Open [192.168.4.1](http://192.168.4.1/) and look for **Board ready**. The [status endpoint](http://192.168.4.1/status) returns the Gate name, chip and free memory as JSON.
4. Reconnect to your usual network and [choose a Gate](https://opengate.polyxo.de/gates). Check its hardware requirements before wiring anything. You can flash any Gate directly, including on a fresh board.

If the board is missing from the port picker, close any serial monitor and check the cable. If installation stalls, hold **BOOT**, tap **RESET**, release **BOOT** and retry.

## Find a Gate

Filter the library by technology or search for a service such as IPP, Bonjour or MQTT. Open a Gate to see what each service does and which features require a specific model or setup mode.

The library includes 45 firmware profiles. Several profiles cover multiple models. Each guide lists the required hardware, setup steps and a test you can run on your bench.

| What you want to do | Device guides |
| --- | --- |
| Read Bluetooth sensors over Wi-Fi | [RuuviTag](https://opengate.polyxo.de/gates/ruuvitag) · [Govee H5075](https://opengate.polyxo.de/gates/govee-h5075) · [Tilt Hydrometer](https://opengate.polyxo.de/gates/tilt-hydrometer) · [QUICKLYNKS BM2](https://opengate.polyxo.de/gates/quicklynks-bm2) |
| Control automations | [USB keyboard or mouse](https://opengate.polyxo.de/gates/usb-hid) · [Ulanzi D100H Dial](https://opengate.polyxo.de/gates/ulanzi-d100h) · [Elgato Stream Deck MK.2](https://opengate.polyxo.de/gates/elgato-stream-deck-mk2) · [EnOcean USB 300](https://opengate.polyxo.de/gates/enocean-usb-300) |
| Browse a USB drive | [Read-only FAT32 file server](https://opengate.polyxo.de/gates/usb-file-server) |
| Check coffee machine status | [JURA E8](https://opengate.polyxo.de/gates/jura-e8) |
| Share an office printer | [USB Print Bridge](https://opengate.polyxo.de/gates/usb-print-bridge) · [HP LaserJet P2015](https://opengate.polyxo.de/gates/hp-laserjet-p2015) · [Brother HL-1110](https://opengate.polyxo.de/gates/brother-hl1110) |
| Print labels or receipts | [Brother QL](https://opengate.polyxo.de/gates/brother-ql500) · [P-touch CUBE](https://opengate.polyxo.de/gates/brother-ptouch-cube) · [Zebra ZP450](https://opengate.polyxo.de/gates/zebra-zp450) · [TSC TTP-244 Pro](https://opengate.polyxo.de/gates/tsc-ttp244-pro) · [Epson TM-T20II](https://opengate.polyxo.de/gates/epson-tmt20ii) |
| Count, weigh or identify items | [Bench Counter](https://opengate.polyxo.de/gates/bench-counter) · [Parcel scale](https://opengate.polyxo.de/gates/usb-parcel-scale) · [Tera barcode scanner](https://opengate.polyxo.de/gates/tera-d5100y) · [RFID & NFC](https://opengate.polyxo.de/gates/usb-rfid-nfc) |
| Capture images, documents or coordinates | [Webcam](https://opengate.polyxo.de/gates/usb-webcam) · [AirUSB scanner](https://opengate.polyxo.de/gates/airusb-scanner) · [GPS / GNSS](https://opengate.polyxo.de/gates/usb-gnss) |
| Connect workshop equipment | [Silhouette Cameo](https://opengate.polyxo.de/gates/silhouette-cameo) · [3D printer](https://opengate.polyxo.de/gates/esp3d-3d-printer) · [CNC](https://opengate.polyxo.de/gates/esp3d-cnc) · [Sand table](https://opengate.polyxo.de/gates/esp3d-sand-table) |
| Monitor power or energy | [APC Back-UPS](https://opengate.polyxo.de/gates/apc-br1000g) · [SML meter](https://opengate.polyxo.de/gates/sml-meter) · [Victron SmartSolar](https://opengate.polyxo.de/gates/victron-smartsolar) · [Victron SmartShunt](https://opengate.polyxo.de/gates/victron-smartshunt) |
| Send MIDI over Bluetooth or Wi-Fi | [Roland F-20](https://opengate.polyxo.de/gates/roland-f20) |
| Listen to a USB microphone | [RØDE NT-USB](https://opengate.polyxo.de/gates/usb-microphone) |
| Control desk or studio lighting | [BenQ ScreenBar Halo](https://opengate.polyxo.de/gates/benq-screenbar-halo) · [NEEWER PL81 PRO (USB data)](https://opengate.polyxo.de/gates/neewer-pl81-pro) · [NEEWER BASICS BP66 (button contacts)](https://opengate.polyxo.de/gates/neewer-bp66) |
| Monitor a heat pump | [NIBE F-series](https://opengate.polyxo.de/gates/nibe-f-series) |
| Monitor indoor air and temperature | [IKEA VINDRIKTNING](https://opengate.polyxo.de/gates/ikea-vindriktning) · [TFA AIRCO2NTROL MINI](https://opengate.polyxo.de/gates/tfa-airco2ntrol-mini) · [PCsensor TEMPer and TEMPerHUM](https://opengate.polyxo.de/gates/usb-temper) |
| Connect a wired serial instrument | [Adafruit FTDI Friend](https://opengate.polyxo.de/gates/ftdi-friend) |

> **Hardware status** — Many builds still need testing on the physical device. A downloadable image means the firmware has been packaged. Check the model, board memory and power requirements, then follow the Gate’s **Test on your bench** instructions.

### Wi-Fi and peripherals

Use **Set up Wi-Fi** in the flasher to send 2.4 GHz credentials directly to the board over USB or Bluetooth LE. See [Improv setup](docs/devices.md#set-up-wi-fi-with-improv) for pairing steps and exceptions. Several Gates keep an access point with a shared password. Use a trusted network and keep device services off the public internet.

USB peripherals generally need a **powered host adapter** on native USB. A computer may still need the printer’s driver. See the [device notes](docs/devices.md) for Windows LPR, macOS printing, test labels, network protocols and model-specific limits.

### Optional enclosure

The [OpenGate enclosure](ESP32-S3-Gehaeuse/OpenGate/) includes a [printable base](ESP32-S3-Gehaeuse/OpenGate/Unterschale.stl), [2 mm acrylic lid](ESP32-S3-Gehaeuse/OpenGate/OpenGate-Acryldeckel-2mm.dxf), [STEP model](ESP32-S3-Gehaeuse/OpenGate/OpenGate.step) and [Fusion design](ESP32-S3-Gehaeuse/OpenGate/OpenGate.f3d). Check your board dimensions and pin length against the [assembly notes in German](ESP32-S3-Gehaeuse/OpenGate/Montage.txt) before fabrication.

## Run the website locally

Use Node.js 22.9+ or 24 and npm. The repository includes the prebuilt firmware.

```sh
git clone https://github.com/Utzel-Butzel/OpenGate.git
cd OpenGate
npm ci
npm run dev
```

Open [localhost:3000](http://localhost:3000). For production, run `npm run build` followed by `npm start` on a Next.js host with a Node.js runtime. Serve remote installations over HTTPS so the browser can access the serial port.

| Command | What it checks or builds |
| --- | --- |
| `npm run check:gates` | Catalog metadata, REST documentation for web interfaces, source paths, covers, examples and firmware manifest files |
| `tests/rest-api/run.sh` | Counter and printer HTTP handlers with simulated hardware |
| `node --test tests/gate-cover.test.mjs` | Cover generation and Studio submissions with mocked API calls |
| `npm run build` | Catalog validation and the production website |
| `npm run firmware -- opengate-base` | One board image and its source archive, using Python 3 and PlatformIO Core |

The [protocol tests](tests/) run on a host with a C++17 compiler. For example, run `sh tests/gnss/run.sh`. The P2015 suite also needs Python 3 and libcups. Build the parcel scale Gate before running its tests.

## Contribute a Gate

If the firmware serves a web page, expose its data and actions through a local REST API. Document the methods, paths, required headers, JSON responses and a curl example in the `restApi` field of `gate.json`. Mark endpoints that only work during setup. See the [Bench Counter](gates/bench-counter/gate.json) and [Epson receipt printer](gates/epson-tmt20ii/gate.json) examples.

Describe how the device connects to the ESP32-S3 in [gate-connections.mjs](lib/gate-connections.mjs). Include any relevant pins and adapters. List the services the firmware exposes in [gate-technologies.mjs](lib/gate-technologies.mjs). Describe what each one does and flag any limits. The catalog adds Wi-Fi for Improv builds and a REST API badge for Gates with `restApi` documentation. For a new technology, add a matching [SVG icon](components/technology-icons.mjs).

Write a short, single-paragraph `summary`. The library renders Markdown in `gate.json`. Use bullets for `hardware` and numbered steps for `instructions` and `testPlan`. Give each test an expected result. Put commands, pins and network names in backticks. Use a blockquote for important limits or pending verification. See the [AirUSB scanner example](gates/airusb-scanner/gate.json).

1. Start with [OpenGate Base](gates/opengate-base/) and the [catalog schema](lib/catalog.mjs). Create `gates/<id>/gate.json` with the exact hardware, wiring, first-use instructions and a repeatable test. Add `platformio.ini` and `src/main.cpp`, or follow the [AirUSB ESPHome layout](gates/airusb-scanner/). Shared drivers live in [firmware/](firmware/).
2. Include a cover in the same change. Run `npm run cover -- <id> [photo-url]` with `OPENAI_API_KEY` configured. Use a direct HTTPS product photo and the [shared prompt](design/gate-cover-prompts.md). Check the device details and angle. Commit the 1024 × 1024 WebP and `reference.json` with `product` and `referenceUrl` under `public/images/gates/<id>/`.
3. Run `npm run check:gates` and open a pull request. Include the model, board variant, what you tested and any remaining hardware checks. A source-only Gate can appear in the library.
4. To release reviewed firmware, increment the version for changed builds and run `npm run firmware -- <id>`. ESPHome builds require the Gate’s `requirements.txt` in an active Python virtual environment. Omitting the ID builds all Gates. Test the hardware and commit the source with `public/firmware/<id>/<version>/`. The flasher lists versions with a matching manifest.

### Gate Studio

[Gate Studio](https://opengate.polyxo.de/studio) works with [your own assistant](docs/local-studio.md). Keep your Gate private, submit through the OpenGate GitHub App without an account, or open a draft PR from your own GitHub fork. Both Studio and MCP support optional public credit and ask for confirmation before sharing. [Enable direct submissions](docs/submission-setup.md) with `npm run setup:submissions`.

### Optional operator tools

The cover command and the separate, access-controlled `POST /api/pulls` endpoint use [server configuration](.env.example). These settings are only needed for operator automation.

| Variable | Purpose |
| --- | --- |
| `OPENGATE_STUDIO_KEY` | Protects the operator endpoint via `x-studio-key`. Generate one with `openssl rand -hex 32`. |
| `OPENAI_API_KEY` | Product photo search and cover generation. |
| `OPENAI_MODEL` | Optional model override for photo search. |
| `GITHUB_TOKEN` | Fine-grained token limited to the target repo with read/write access to contents and pull requests, plus metadata read access. |
| `GITHUB_REPOSITORY` | Target repository. Defaults to `Utzel-Butzel/OpenGate`. Set this to your fork when applicable. |

Review the code, wiring and test plan before submitting. The operator endpoint includes the cover and reference with the source. It never compiles or runs proposed firmware. Maintainers review and package releases separately.
