# OpenGate

[OpenGate](https://opengate.polyxo.de) connects devices to your local network through an ESP32-S3. Each *Gate* is firmware for a particular device or type of device.

For example, to print over Wi-Fi, flash USB Print Bridge onto the board from your browser and plug in your USB printer. The printer keeps its original firmware.

<p align="center">
  <a href="https://opengate.polyxo.de/gates/usb-print-bridge"><img src="public/images/usb-printer-cutout.webp" width="31%" alt="Share a USB printer over Wi-Fi"></a>
  <a href="https://opengate.polyxo.de/gates/bench-counter"><img src="public/images/foot-switch-cutout.webp" width="31%" alt="Count packed boxes with a foot switch"></a>
  <a href="https://opengate.polyxo.de/gates/brother-ql500"><img src="public/images/ql-printer-cutout.webp" width="31%" alt="Print shipping labels on a Brother QL"></a>
</p>

## [Find a Gate](https://opengate.polyxo.de/gates)

Look up your device, check the wiring and power requirements, then open the [browser flasher](https://opengate.polyxo.de/flash). You can install a Gate directly on a fresh board.

Some builds still need testing on the physical device. Follow the test plan on the Gate’s page to check your model.

## Try it with just the board

To check your ESP32-S3-DevKitC-1 before connecting a device, use a USB data cable and Chrome or Edge on a computer.

1. Plug the cable into the board’s **UART** port. Leave the native **USB** port free for the device.
2. Open [OpenGate Base in the flasher](https://opengate.polyxo.de/flash?gate=opengate-base). Click **Connect & flash**, choose the serial port and confirm **Install**. This replaces the firmware on the board.
3. Join the Wi-Fi network `OpenGate-Base` with the password `opengate-local`. Open [192.168.4.1](http://192.168.4.1/) and look for **Board ready**. The [status endpoint](http://192.168.4.1/status) reports the chip and free memory as JSON.
4. Reconnect to your usual Wi-Fi before flashing another Gate.

If the board is missing from the port picker, close any serial monitor and check the cable. If installation stalls, hold **BOOT**, tap **RESET**, release **BOOT** and retry.

## Connecting a device

Most USB peripherals need a powered host adapter on the native USB port. The [device guides](docs/devices.md) cover wiring, printer drivers and tests for individual models.

Use **Set up Wi-Fi** in the flasher to send your 2.4 GHz network credentials over [USB or Bluetooth LE](docs/devices.md#set-up-wi-fi-with-improv). Some Gates keep a Wi-Fi access point open with a shared password. Use a trusted network and keep device services off the public internet.

The [enclosure files](ESP32-S3-Gehaeuse/OpenGate/) include a printable base, a drawing for a 2 mm acrylic lid and the CAD models. Check the board dimensions and pin length against the [assembly notes in German](ESP32-S3-Gehaeuse/OpenGate/Montage.txt) before printing.

## Run the website locally

Use Node.js 22.9+ or 24 and npm. The repository includes the prebuilt firmware.

```sh
git clone https://github.com/Utzel-Butzel/OpenGate.git
cd OpenGate
npm ci
npm run dev
```

Open [localhost:3000](http://localhost:3000). For production, run `npm run build` followed by `npm start` on a Next.js host with a Node.js runtime. Serve remote installations over HTTPS so the browser can access the serial port.

## Contribute a Gate

Start with [Gate Studio](https://opengate.polyxo.de/studio) or follow the [contribution guide](CONTRIBUTING.md) to add a Gate in this repository. In your pull request, include the device model, board variant and what you tested on the hardware.
