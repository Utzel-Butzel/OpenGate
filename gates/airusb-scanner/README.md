# AirUSB Document Scanner

This Gate packages the USB/IP component from [AirUSB by M-Abozaid](https://github.com/M-Abozaid/airusb/tree/38b671f3bf8bcd43736de23231143f23f6c4b233), based on [tiehfood/esphome-usbip-printer](https://github.com/tiehfood/esphome-usbip-printer). The component sources are in `../../firmware/ESPHome/usbip/`. AirUSB is distributed under the included GPL-3.0 license.

The OpenGate ESPHome configuration targets the DevKitC-1 N16R8 with a powered native USB host port. It uses a setup hotspot to provision Wi-Fi and advertises the USB/IP service on the resulting LAN. VBUS comes from the powered connector. The upstream optional GPIO4 load switch is unused.

To rebuild from the source download, open this directory in a Python virtual environment (Python 3.13 works), then run:

```sh
python -m pip install -r requirements.txt
esphome compile esphome.yaml
```

ESPHome produces the serial installation image at `.esphome/build/airusb/.pioenvs/airusb/firmware.factory.bin`. It contains the bootloader, partition table, OTA data and application. The browser installer writes it at offset 0. In the OpenGate checkout, activate the same environment and run `npm run firmware -- airusb-scanner` to build and package the Gate.
