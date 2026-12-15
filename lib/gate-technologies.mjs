// Describe the services exposed by each build. A setup portal alone isn't a web app.
const web = (description) => ({ label: "Web app", description });
const api = (description) => ({ label: "REST API", description });
const setupApi = (description) => ({ ...api(description), qualifier: "Setup only" });
const json = (path, data) => api(`GET /${path} returns ${data} as JSON.`);
const bonjour = (service) => ({
  label: "Bonjour",
  description: `Discover ${service} on the local network with mDNS.`,
});
const home = (description) => ({ label: "Home Assistant", description });

function printer(
  jobs,
  page = "Check the USB connection and configure the Gate’s network.",
  endpoint = json("status", "the USB connection status and board details"),
) {
  return [
    { label: "RAW", description: `Send ${jobs} over TCP port 9100.` },
    bonjour("the RAW queue and web page"),
    web(page),
    endpoint,
  ];
}

function textPrinter(jobs, page) {
  return printer(
    jobs,
    page,
    api("Read the USB status with GET /status or submit text with POST /api/print."),
  );
}

const driverless = [
  { label: "IPP", description: "Print monochrome A4 pages without a driver using IPP Everywhere on port 631 at /ipp/print." },
  { label: "AirPrint", description: "Select the printer directly in the iPhone or iPad print dialog." },
];

function esp3d(page) {
  return [
    web(page),
    { label: "WebSocket", description: "Exchange live controller messages with ESP3D WebUI." },
    json("config?json=1", "the ESP3D board configuration"),
    { label: "Telnet", description: "Send serial commands and read replies from a network terminal." },
  ];
}

function esphome(page, automation) {
  return [
    web(page),
    home(automation + " through the ESPHome integration."),
    api("Read entity states as JSON using the ESPHome web API."),
    bonjour("the ESPHome device"),
  ];
}

function bluetoothSensor(description, readings) {
  return [
    { label: "Bluetooth LE", description },
    web(`View ${readings} and select a sensor by Bluetooth address.`),
    json("status", `${readings} from the last 60 seconds`),
  ];
}

const services = {
  "govee-h5075": bluetoothSensor("Identify H5075 sensors by their scan responses.", "temperature, humidity and battery level"),
  "quicklynks-bm2": bluetoothSensor("Read broadcasts only from the selected BM2.", "voltage and reported charge"),
  ruuvitag: bluetoothSensor("Receive RAWv2 broadcasts from RuuviTags.", "climate, motion and battery readings"),
  "tilt-hydrometer": bluetoothSensor("Identify Tilt and Tilt Pro broadcasts by color.", "specific gravity and temperature"),
  "airusb-scanner": [
    { label: "USB/IP", description: "Connect one computer at a time to the scanner on TCP port 3240." },
    bonjour("the USB/IP service"),
    setupApi("Read board details and nearby networks with GET /config.json."),
  ],
  "apc-br1000g": [
    { label: "NUT", description: "Read mains status, battery charge and runtime with Network UPS Tools on port 3493." },
    home("Monitor the UPS with the Network UPS Tools integration."),
    bonjour("the UPS at opengate-ups.local"),
    setupApi("Check battery charge and remaining runtime with GET /api/status."),
  ],
  "bench-counter": [
    web("Watch the total update in your browser with each pedal press."),
    json("count", "the number of presses since startup"),
  ],
  "benq-screenbar-halo": esphome(
    "Switch the front and back lights separately and adjust brightness and color temperature.",
    "Automate the lights",
  ),
  "brother-hl1110": printer("pages prepared by the Brother HL-1110 driver"),
  "brother-ptouch-cube": printer("Brother raster data for your CUBE model and tape width"),
  "brother-ql500": printer("DK labels prepared by the Brother driver or brother_ql"),
  "elgato-stream-deck-mk2": [
    web("Assign icons, local webhooks and MQTT actions to 15 keys."),
    { label: "Webhooks", description: "Send an HTTP POST request to a local service when you press a key." },
    { label: "MQTT", description: "Publish key actions and receive ON/OFF indicators from a broker on port 1883." },
    api("Read key assignments with GET /status and set indicators with POST /state."),
  ],
  "enocean-usb-300": [
    { label: "TCP", description: "Exchange ESP3 telegrams with one client on port 8880." },
    web("Monitor the radio connection and traffic counters."),
    json("status", "bridge status and transferred bytes"),
  ],
  "epson-tmt20ii": textPrinter("ESC/POS receipts", "Type, print and cut a text receipt from the browser."),
  "esp3d-3d-printer": esp3d("Monitor nozzle and bed temperatures and send G-code in the Marlin WebUI."),
  "esp3d-cnc": esp3d("Check machine position and controller state in the Grbl CNC WebUI."),
  "esp3d-sand-table": esp3d("Send commands to the Grbl controller from the sand table WebUI."),
  "ftdi-friend": [
    { label: "TCP", description: "Connect one client to the serial device on port 8880." },
    web("Set the baud rate and check the number of bytes transferred."),
    api("Read traffic counters with GET /status or set the baud rate with POST /baud."),
  ],
  "hp-laserjet-p2015": [
    ...driverless,
    ...printer("jobs from a desktop printer driver"),
  ],
  "ikea-vindriktning": esphome("View the current PM2.5 level in µg/m³.", "Track indoor particle levels"),
  "jura-e8": [
    web("Check the current drink and maintenance counters."),
    json("status", "machine status, drink counts and maintenance readings"),
  ],
  "neewer-bp66": [
    web("Toggle power or step the brightness up or down for either light."),
    api("Control either panel by sending button presses to its HTTP endpoints."),
  ],
  "neewer-pl81-pro": [
    web("Set brightness and color temperature over USB and see changes made on the panel."),
    api("Read the last USB report with GET /status or set both values with POST /api/light."),
  ],
  "nibe-f-series": [
    { label: "NibeGW", description: "Read heat pump data on UDP port 9999. Register writes are disabled." },
    home("Monitor heating with the NIBE Heat Pump integration in NibeGW mode."),
    web("Check the MODBUS40 frame count, uptime and Wi-Fi signal."),
    api("Read the frame counter and board diagnostics as JSON through ESPHome."),
    bonjour("the local diagnostics page"),
  ],
  "opengate-base": [
    web("Check that the board is ready and open the device status page."),
    json("status", "the Gate name, chip, board status and free memory"),
  ],
  "roland-f20": [
    { label: "BLE MIDI", description: "Play a software instrument over Bluetooth LE MIDI." },
    { label: "RTP-MIDI", description: "Send notes, velocity and sustain to a network MIDI session on port 5004." },
    setupApi("Check for saved Wi-Fi settings with GET /api/status."),
  ],
  "silhouette-cameo": printer("model-specific pen or cut jobs", "Identify the Cameo generation and USB ID at /model."),
  "sml-meter": [
    { label: "MQTT", description: "Publish energy imports, exports and active power as JSON to a local broker on port 1883." },
    setupApi("Check Wi-Fi and broker status with GET /api/status."),
  ],
  "tera-d5100y": [
    { label: "Bluetooth LE", description: "Type completed scans into a paired device as a Bluetooth keyboard." },
    web("See the latest barcode, scan number and connection status."),
    json("latest", "the latest scan and its sequence number"),
  ],
  "tfa-airco2ntrol-mini": [
    web("Monitor CO₂ concentration and room temperature in your browser."),
    json("readings", "CO₂ in ppm and temperature in °C"),
  ],
  "tsc-ttp244-pro": textPrinter("TSPL jobs", "Type and print a 50 × 25 mm text label."),
  "ulanzi-d100h": [
    { label: "Bluetooth LE", description: "Read the D100H’s vendor HID reports and control the dial’s tactile feedback." },
    web("Pair the dial, identify controls and assign actions."),
    { label: "Webhooks", description: "Send a local HTTP POST for each press or dial step." },
    { label: "MQTT", description: "Publish a message per trigger to a local broker on port 1883." },
    api("Read GET /status and use POST /pair, /rule or /haptic while holding BOOT."),
  ],
  "usb-file-server": [
    web("Browse folders and download files from a FAT32 drive with read-only access."),
    api("Check the drive with GET /status or fetch a file by path with GET /download."),
  ],
  "usb-gnss": [
    web("View the current position, fix status and UTC time."),
    json("position", "the fix status, coordinates and UTC time"),
  ],
  "usb-hid": [
    web("Unlock the board, inspect live input and assign up to eight actions."),
    api("Read GET /status and use POST /mode or POST /rule with the board token."),
    { label: "WebSocket", description: "Authenticate on port 81 to stream live keyboard and mouse events." },
    { label: "Webhooks", description: "Send a fixed message to a local HTTP endpoint on a press or scroll." },
    { label: "MQTT", description: "Publish a configured message to a local broker on port 1883." },
  ],
  "usb-microphone": [
    web("Listen live or download a ten-second recording."),
    { label: "WAV", description: "Stream /live.wav or download /sample.wav on port 81, one listener at a time." },
    json("status", "microphone readiness, mute and streaming status"),
  ],
  "usb-parcel-scale": [
    web("Watch the weight and see when the scale settles."),
    json("weight", "the scale state, stable weight and unit"),
  ],
  "usb-power-switch": [
    web("Switch the USB output on or off and check for a latched fault."),
    api("Read GET /status and set the output with POST /api/power/on or /api/power/off."),
  ],
  "usb-print-bridge": [
    ...printer("printer-ready jobs"),
    { label: "LPR/LPD", description: "Print to queue lp on TCP port 515 with LPR byte counting enabled." },
    ...driverless.map(service => ({ ...service, qualifier: "HP P2015 only" })),
  ],
  "usb-rfid-nfc": [
    web("View the last tag identifier, reader mode and scan number."),
    json("tag", "the latest tag ID and scan number"),
  ],
  "usb-temper": [
    web("Monitor temperature and, on the TEMPerHUM, relative humidity."),
    json("readings", "temperature and humidity where available"),
  ],
  "usb-webcam": [
    web("Watch live video and save JPEG snapshots at /snapshot.jpg."),
    { label: "MJPEG", description: "View the video feed at /stream on port 81, one viewer at a time." },
    json("status", "camera status, frame count and resolution"),
  ],
  "victron-smartshunt": [
    { label: "Bluetooth LE", description: "Receive Instant Readout broadcasts from the SmartShunt." },
    web("Configure the monitor and check battery voltage, current and charge."),
    json("status", "reception status and fresh battery readings"),
  ],
  "victron-smartsolar": esphome(
    "Check solar power, battery voltage and charging mode.",
    "Track solar yield and battery readings",
  ),
  "zebra-zp450": textPrinter("ZPL shipping labels", "Type and print a 4 × 6 inch label."),
};

export function gateTechnologies(gate) {
  const entries = [...(services[gate.id] ?? [])];
  if (gate.category === "Printing" && entries.some(entry => entry.label === "RAW")) {
    const index = entries.findIndex(entry => entry.label === "REST API");
    if (index >= 0) entries[index] = api(entries[index].description +
      " Enable HTTP printing per USB model to send printer-ready jobs to POST /api/print/raw on port 8080.");
  }
  if (gate.improv) {
    entries.unshift({ label: "Wi-Fi", description: "Join a 2.4 GHz network using Improv over USB or Bluetooth LE." });
  }
  if (gate.restApi && !entries.some(entry => entry.label === "REST API")) {
    entries.push(api("Access the Gate from a script or another app over HTTP."));
  }
  return entries;
}
