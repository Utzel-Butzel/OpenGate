// Device side of the bridge. The USB-to-UART flashing port is separate.
const usb = (description) => ({ label: "USB", description });
const uart = (description) => ({ label: "UART", description });
const gpio = (description) => ({ label: "GPIO", description });
const ble = (description) => ({ label: "Bluetooth LE", description });

const printer = usb("Connect the printer to the ESP32-S3’s powered USB host port with a data cable.");
const esp3d = uart("The controller uses TTL serial on GPIO18 (TX), GPIO17 (RX) and GND. A 5 V UART needs a level shifter.");

export const deviceConnections = {
  "airusb-scanner": usb("The document scanner connects to the powered USB host port at Full Speed."),
  "apc-br1000g": usb("The UPS connects to the USB host port with its APC data cable."),
  "bench-counter": gpio("The normally open foot switch connects between GPIO4 and GND."),
  "benq-screenbar-halo": uart("GPIO8 (TX), GPIO7 (RX) and GND connect to the separate radio board that controls the Halo."),
  "brother-hl1110": usb("A USB-B printer cable connects the HL-1110 to the powered USB host port."),
  "brother-ptouch-cube": usb("Connect the CUBE to the powered USB host port. The Plus uses Micro-USB and the Pro uses USB-C."),
  "brother-ql500": printer,
  "elgato-stream-deck-mk2": usb("The Stream Deck connects to the board’s powered USB OTG host adapter."),
  "enocean-usb-300": usb("The USB 300 radio adapter connects to the USB host port and carries ESP3 telegrams."),
  "epson-tmt20ii": usb("The receipt printer connects to the powered USB host port in USB Printer Class mode."),
  "esp3d-3d-printer": esp3d,
  "esp3d-cnc": esp3d,
  "esp3d-sand-table": esp3d,
  "ftdi-friend": usb("The FTDI Friend plugs into the USB host port. Its TX, RX and GND pins connect to the TTL serial device."),
  "govee-h5075": ble("The ESP32-S3 requests Bluetooth scan responses to identify the H5075 and read its measurements."),
  "hp-laserjet-p2015": printer,
  "ikea-vindriktning": uart("GPIO4 (RX) reads the PM1006 sensor through a 5 V to 3.3 V level shifter with a shared GND."),
  "jura-e8": uart("The E8 service port connects through a level converter to GPIO5 (RX), GPIO4 (TX) and GND."),
  "neewer-bp66": gpio("Isolated contacts control power, brightness up and brightness down. Panel A uses GPIO4/5/6 and panel B uses GPIO7/8/9."),
  "neewer-pl81-pro": usb("The light connects directly to the powered USB host adapter with a USB-A to USB-C data cable."),
  "nibe-f-series": {
    label: "RS-485",
    description: "An isolated RS-485 adapter connects the MODBUS40 bus to GPIO17 (TX), GPIO18 (RX), GPIO21 (direction) and logic GND.",
  },
  "opengate-base": {
    label: "ESP32-S3",
    description: "The board reports its own status. No external device or signal wiring is required.",
  },
  "quicklynks-bm2": ble("The ESP32-S3 listens for battery reports from the Bluetooth address you save."),
  "roland-f20": usb("The piano’s USB COMPUTER port sends MIDI events to the powered USB host adapter."),
  ruuvitag: ble("The ESP32-S3 listens for nearby tags broadcasting Ruuvi data format 5 (RAWv2)."),
  "silhouette-cameo": usb("The Cameo connects to the powered USB host port and uses its own power supply."),
  "sml-meter": uart("A 3.3 V optical reading head sends SML data to GPIO4 (RX) at 9600 baud with a shared GND."),
  "tera-d5100y": usb("The scanner connects to the powered USB host port in USB keyboard mode."),
  "tilt-hydrometer": ble("The board receives color-coded Tilt or Tilt Pro broadcasts without pairing."),
  "tfa-airco2ntrol-mini": usb("The monitor sends CO₂ and temperature readings through the USB host port."),
  "tsc-ttp244-pro": printer,
  "ulanzi-d100h": ble("Pair a free Bluetooth slot on the D100H with the board for key, dial and tactile feedback reports."),
  "usb-file-server": usb("A FAT32 flash drive plugs into the powered USB host port for read-only access."),
  "usb-gnss": usb("The GNSS receiver sends NMEA sentences over USB serial (CDC-ACM)."),
  "usb-hid": usb("Connect one boot-compatible keyboard or mouse to the powered native USB host port."),
  "usb-microphone": usb("Connect the microphone to the powered USB host port. An optional mute switch connects GPIO4 to GND."),
  "usb-parcel-scale": usb("The scale sends USB HID weight reports to the powered USB host port."),
  "usb-power-switch": gpio("GPIO4 enables the TPS2051B and GPIO5 reads its fault signal. The modified USB port supplies power only."),
  "usb-print-bridge": printer,
  "usb-rfid-nfc": usb("The USB host port accepts a keyboard-style RFID reader or a CCID contactless reader."),
  "usb-temper": usb("The TEMPer or TEMPerHUM sensor plugs into the powered USB host port."),
  "usb-webcam": usb("The webcam sends MJPEG video over the powered USB host port using UVC."),
  "victron-smartshunt": {
    label: "Bluetooth LE",
    description: "The board receives Instant Readout broadcasts from the SmartShunt wirelessly.",
  },
  "victron-smartsolar": uart("The charger’s VE.Direct TX signal goes to GPIO4 (RX) at 3.3 V. The Gate only receives data."),
  "zebra-zp450": printer,
};
