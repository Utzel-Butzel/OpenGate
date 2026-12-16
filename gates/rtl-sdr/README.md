# RTL-SDR Stick to Wi-Fi

Flash the ESP32-S3-DevKitC-1 N16R8 over USB-to-UART. Plug the receiver into a powered native USB host adapter. Join a trusted Wi-Fi network with Improv and open `http://GATE-IP:8080/`. All services are local and unauthenticated. See [gate.json](gate.json) for setup and hardware checks.

## Mac and browser

The default mode drives an RTL2832U with an R820T or R828D tuner directly. The browser shows a 512-point Hann-windowed FFT and a waterfall. It polls snapshots of the same unsigned 8-bit I/Q data sent to the desktop client. Audio playback and demodulation run in the desktop app.

In [Gqrx](https://github.com/gqrx-sdr/gqrx/releases) on the Mac, open **Configure I/O devices**, choose **Other**, paste the device string from the Gate (for example `rtl_tcp=192.168.1.50:1234`) and use input rate `250000`. Start reception, select **WFM (mono)** and tune a local FM broadcast. Disconnect Gqrx to tune from the browser again.

The server accepts one client. It sends a 12-byte RTL0 header and interleaved I/Q. Supported commands are center frequency (24–1766 MHz), sample rate (226–300 kS/s), manual gain mode, gain in tenths of a dB or by index, and digital AGC. Other commands and out-of-range values are ignored. Direct sampling and antenna bias power are unavailable. A slow client may lose samples or disconnect. At 250 kS/s the stream needs 500 kB/s before network overhead. Actual throughput and tuner range need hardware verification.

## Linux USB/IP

Choose **Switch to Linux USB/IP** and confirm the restart. Attach the receiver using the commands shown on the page. Linux runs the driver in this mode. Start at 240 kS/s. Detach with `sudo usbip detach -p PORT` before switching back. The Gate saves the selected mode in NVS and starts only one USB host on boot.

## Build and test

Keep the repository or extracted source archive layout. From this directory in a Python 3.13 virtual environment run

```sh
python -m pip install -r requirements.txt
esphome compile esphome.yaml
```

The serial image is `.esphome/build/rtl-sdr/.pioenvs/rtl-sdr/firmware.factory.bin` at offset zero. Run `sh tests/rtl-sdr/run.sh` from the checkout root to test framing, the USB/IP adjustment and the browser FFT.

## Sources

The [Osmocom RTL-SDR sources](https://github.com/osmocom/rtl-sdr/tree/797f8143266d983c56d8f35d2d442527529dd8a5) provide the R82xx tuner driver, headers and register initialization adapted in receiver.cpp. The C headers add C++ linkage guards. See the upstream notices and [GPLv2](licenses/rtl-sdr-GPL-2.0.txt). The driver's GPL-2.0-or-later grant allows distribution under GPLv3.

The shared [AirUSB](https://github.com/M-Abozaid/airusb/tree/38b671f3bf8bcd43736de23231143f23f6c4b233) component by M-Abozaid, based on tiehfood/esphome-usbip-printer, uses GPLv3. Both modes use 64-byte bulk packets as in [xtrsdr](https://github.com/XTR1984/xtrsdr/blob/8021113372df1be3d581a26bd53413b216342366/librtlsdr/src/librtlsdr.c#L634-L638). In USB/IP mode the Gate adjusts the desktop driver's 512-byte USB_EPA_MAXPKT write.
