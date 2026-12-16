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

function bleDevice(page, actions = "") {
  return [
    { label: "Bluetooth LE", description: "Scan for nearby peripherals and connect to the saved Bluetooth address." },
    web(page),
    api(("GET /status returns connection state and the last report. " + actions).trim()),
  ];
}

const services = {
  "logitech-litra-glow": [web("Set the light level, color temperature and power of a Litra Glow from a local web page or a Home Assistant REST command."), json("status", "the USB connection state and latest report")],
  "sony-buzz": [web("Run a four-player quiz with the original wired PlayStation buzzers. Light the first red button and award points from a browser."), json("status", "the USB connection state and latest report")],
  "fnirsi-fnb58": [web("Compare charging curves for USB power supplies. Plot watts, volts or amps and save timestamped samples to CSV."), json("status", "the USB connection state and latest report")],
  "akai-mpk-mini-mk3": [web("Play a Bluetooth MIDI instrument from a wired MPK mini or send channel messages to a hardware synthesizer through a MIDI output circuit."), json("status", "the USB connection state and latest report"), { label: "BLE MIDI", description: "Send channel messages to a Bluetooth MIDI instrument." }],
  "korg-nanokontrol2": [web("Use eight physical faders to mix OBS inputs over Wi-Fi. Press the M buttons to toggle mute."), json("status", "the USB connection state and latest report"), { label: "WebSocket", description: "Connect directly to OBS WebSocket v5 on TCP port 4455." }],
  "elgato-stream-deck-pedal": [web("Send press and release events from three Stream Deck foot switches to a local webhook."), json("status", "the USB connection state and latest report"), { label: "Webhooks", description: "Send pedal edges to a private HTTP receiver." }],
  "griffin-powermate": [web("Turn a wired PowerMate into a dimmer or volume control with a press counter and a local MQTT feed."), json("status", "the USB connection state and latest report"), { label: "MQTT", description: "Send the latest report to opengate/powermate on a private broker." }],
  "logitech-extreme-3d-pro": [web("Pair a wired flight stick as a Bluetooth gamepad with four axes, twelve buttons and an eight-way hat."), json("status", "the USB connection state and latest report"), { label: "Bluetooth LE", description: "Advertise a BLE HID gamepad with four axes and a hat switch." }],
  "nintendo-wup-028": [web("Check four GameCube controllers for drift and stuck buttons using a Wii U USB adapter and a browser."), json("status", "the USB connection state and latest report")],
  "spacemouse-compact": [web("Move the camera in FreeCAD over Wi-Fi with a six-axis USB SpaceMouse. The included macro receives the motion on your workstation."), json("status", "the USB connection state and latest report"), { label: "UDP", description: "Send six axes and two buttons to FreeCAD over UDP 4242." }],
  "uni-t-ut61e": [web("Graph readings from a UNI-T UT61E with its optical USB cable. Save a CSV with the unit and range for each sample."), json("status", "the USB connection state and latest report")],
  "davis-vantage-vue": [web("Publish outdoor temperature, humidity, wind and daily rain counts from a Vantage Vue console to a local MQTT broker."), json("status", "the USB connection state and latest report"), { label: "MQTT", description: "Send the latest report to opengate/vantage on a private broker." }],
  "cyberpower-cp1500pfclcd": [web("Watch utility power, UPS load, battery charge and estimated runtime on the network. Forward the latest readings to MQTT."), json("status", "the USB connection state and latest report"), { label: "MQTT", description: "Send the latest report to opengate/cyberpower on a private broker." }, { label: "NUT", description: "Query read-only UPS variables with upsc on port 3493." }],
  "aquacomputer-quadro": [web("Monitor a PC cooling loop with four temperature inputs and four fan RPM channels over Wi-Fi and MQTT."), json("status", "the USB connection state and latest report"), { label: "MQTT", description: "Send the latest report to opengate/quadro on a private broker." }],
  "gq-gmc-300e": [web("Record counts per minute from a GMC-300E series meter and download a rolling CSV for hobby experiments."), json("status", "the USB connection state and latest report")],
  "adafruit-mcp2221a": [web("Find I²C devices behind an MCP2221A breakout and read a TMP102 temperature sensor through a web page."), json("status", "the USB connection state and latest report")],
  "enttec-dmx-usb-pro": [web("Receive Art-Net universe 0 over Wi-Fi and output up to 512 DMX channels through an ENTTEC DMX USB Pro."), json("status", "the USB connection state and latest report"), { label: "Art-Net", description: "Receive ArtDMX on UDP port 6454, universe 0." }],
  "axidraw-v3": [web("Preview a simple SVG in the browser and draw its paths with an AxiDraw V3 over USB."), json("status", "the USB connection state and latest report")],
  "celestron-nexstar-130slt": [web("See where an aligned NexStar telescope is pointing on a small equatorial chart in your browser."), json("status", "the USB connection state and latest report")],
  "nikon-d5100": [web("Plan a time-lapse on a Nikon D5100 from a phone. Keep the images on the camera’s SD card."), json("status", "the USB connection state and latest report")],
  "qiyi-smart-cube": bleDevice("Time a solve from the first turn and count received moves until all six faces match.", "GET /timer returns phase, moves and ms. POST /arm resets the timer. The last report includes solved, move and battery."),
  "bosch-ebike-smart-system": [{ label: "Bluetooth LE", description: "The board advertises as an LDI accessory. Use a Smart System bike with Live Data Interface support and the eBike Flow app." }, web("Read the battery percentage and odometer when your eBike wakes up near the Gate."), api("GET /status returns the latest report. The last report has battery in percent and km for the odometer. Missing fields are null. A sleeping bike leaves a cached report until reboot.")],
  "wahoo-kickr-core-2": [...bleDevice("Watch watts and cadence while riding. Trigger a fan webhook after 30 seconds at or above 150 watts.", "The last report contains watts, rpm and delivery. A fan_on webhook is optional."), { label: "Webhooks", description: "Send an optional event to a private HTTP receiver." }],
  "nintendo-wii-nunchuk": [web("Browse photos in your browser with the joystick and C or Z buttons. Photos stay on your computer."), api("GET /status returns the latest report. The last report contains x, y, c, z and cumulative next and back counts.")],
  "ember-mug-2": bleDevice("See drink temperature, the mug’s own setpoint and battery level. The page indicates when the drink is within 1 °C of the target.", "The last report contains celsius, target_C, ready and battery."),
  "blackmagic-atem-mini-pro": [web("Light the selected camera red on program and green on preview. Clear both indicators when the switcher stops responding."), api("GET /status returns the latest report. POST /host with ip while holding BOOT. POST /camera with input=1 through 4. Read camera, live and preview in the last report.")],
  "bose-soundtouch-20": [web("Display track or station information and control speaker volume from a browser or rotary encoder."), api("GET /status returns the latest report. POST /host with ip while holding BOOT. POST /volume with value from 0 to 100. Read title, artist and volume in the last report.")],
  "chauvet-slimpar-56": [web("Set a studio light’s RGB color in the browser or receive Art-Net universe 0 and send the first three channels over DMX."), api("GET /status returns the latest report. POST /rgb with red, green and blue from 0 to 255. The page stores one scene in this browser. Incoming ArtDMX overrides the manual color.")],
  "dfrobot-dfplayer-mini": [web("Play numbered MP3 files from a microSD card for local doorbell sounds and automation events."), api("GET /status returns the latest report. POST /play with track=1 through 2999. A busy player returns 409. POST /stop halts playback. The last report lists track.")],
  "gb01-cat-printer": bleDevice("Print a typed note or a local photo on 58 mm thermal paper from a browser preview.", "POST /begin with size in bytes, a multiple of 48 up to 49152. Use the returned result as token. POST /chunk with token, offset and hex in 384-byte blocks, shorter for the final block. Each 384-dot row is LSB first. POST /finish with token. Check the paper before retrying a timeout."),
  "shelly-blu-door-window": [{ label: "Bluetooth LE", description: "Listen for unencrypted BTHome v2 advertisements from the selected sensor address." }, web("Distinguish a closed, open or tilted window using the contact and its delayed angle report."), api("GET /status returns the latest report. POST /angle with degrees from 1 to 90. The next event uses this threshold. Read position, angle, packet and battery. A battery of -1 means unknown.")],
  "switchbot-blind-tilt": bleDevice("Set the slat angle, stop the motor and recall a favorite position from the browser.", "POST /tilt with value=0 through 100. POST /stop interrupts motion. The last report includes tilt, moving, battery and calibrated."),
  "hilink-ld2450": [web("Draw two zones on a floor plan and track up to three moving targets near a desk or doorway."), api("GET /status returns the latest report. POST /zone with id=0 or 1, x1 and x2 from -6000 to 6000, y1 and y2 from 0 to 6000. Lower bounds must precede upper bounds. The report lists zones, counts and targets as [x, y, speed in cm/s].")],
  "ikea-fornuftig": [web("Set fan speed and count filter usage only while the tachometer reports rotation."), api("GET /status returns the latest report. POST /fan with percent=0 through 100. Hold BOOT and POST /filter to reset filter_hours. The report includes rpm and percent.")],
  "midea-maw12v1qwt": [web("Read the window AC status and request a local temperature or operating mode without the cloud dongle."), api("GET /status returns the latest report. POST /climate with temp=17 through 30 in °C and mode=0 off, 1 auto, 2 cool, 3 dry or 5 fan. Check mode, target_C and room_C in the next report.")],
  "hydreon-rg-15": [...[web("Track rain intensity and totals. Send a local watering pause request when a 24-hour period reaches 5 mm."), api("GET /status returns the latest report. The report contains mm_24h, event_mm, total_mm, mm_per_hour and delivery. GET /history.csv exports five-minute totals. The optional webhook sends pause_irrigation.")], { label: "Webhooks", description: "Send an optional event to a private HTTP receiver." }],
  "ams-as3935": [web("Count lightning reports, electrical disturbances and high noise events separately on a hobby weather station."), api("GET /status returns the latest report. POST /tune with pf from 0 to 120 in steps of 8. The report lists event, distance_km, strikes, noise and disturbers. An unavailable distance is null.")],
  "atlas-ezo-ph": [web("Plot pH readings over several days and mark when you recalibrated the probe."), api("GET /status returns the latest report. The last report contains ph. GET /history.csv exports up to 512 samples at ten-minute intervals in RAM. POST /marker adds a marker without changing probe settings.")],
  "govee-h5054": [web("Identify water alarms by radio ID, give them room names and distinguish test presses from leak reports."), api("GET /status returns the latest report. GET /sensors lists id, event, age_s, battery and leak. Battery -1 means unknown. The last report shows the most recently received event.")],
  "jk-b2a24s20p": bleDevice("See the lowest and highest cell voltage and chart their difference without changing battery settings.", "The report contains cells, min_mV, max_mV, spread_mV, lowest and highest. GET /history.csv exports up to 512 spread readings sampled every 30 seconds in RAM."),
  "shelly-blu-button1": [web("Turn single and double presses into separate local HTTP webhooks and track the last button event."), api("GET /status returns the latest report. POST /hooks with single and double as http://192.168.1.40:8080/path or blank to disable. Hold BOOT. GET /hooks lists configured destinations.")],
  "polar-h10": bleDevice("Show live training heart rate in a browser overlay that clears when updates stop.", "GET /overlay serves the live browser overlay."),
  "senseair-s8": [web("See CO₂ levels in ppm and a simple ventilation indicator from a Senseair S8."), api("GET /status returns the latest report.")],
  "dfrobot-a02yyuw": [web("Measure distance to the water surface and calibrate a rain barrel fill indicator."), api("GET /status returns the latest report. POST /calibrate with empty and full in mm, between 30 and 4500. Defaults are 1000 and 100. Percentage measures height.")],
  "radon-eye-rd200": bleDevice("Log Radon Eye RD200 readings in Bq/m³ and download recent samples as CSV.", "GET /history.csv exports uptime and the latest samples."),
  "bookoo-themis": bleDevice("Plot espresso weight and flow against elapsed shot time on a live chart.", ""),
  "meatmeet-s-pro": bleDevice("Track five probe zones, ambient temperature and battery readings from one MeatMeet station.", ""),
  "anova-precision-cooker": bleDevice("Follow the water bath and target temperatures and receive a browser alert when the target is reached.", ""),
  "xiaomi-kettle-pro": bleDevice("Track the water temperature and get a browser alert as the kettle cools to your tea temperature.", "The token is never accepted or returned over HTTP."),
  "switchbot-curtain-3": bleDevice("Move a calibrated Curtain 3 to a chosen position and check its reported position.", "POST /position with closed=0 through 100. POST /stop requests a stop."),
  "sony-a6700": bleDevice("Trigger the Sony camera shutter from a web button or a hands-free foot pedal.", "POST /shutter sends a single press and release."),
  "gopro-hero11": bleDevice("Start and stop video recording over Open GoPro and query the camera’s encoding status.", "POST /record with on=1 or on=0. Check recording in subsequent status updates."),
  "lego-wedo-2": bleDevice("Choose the hub light color and pulse a WeDo motor from the browser.", "POST /led with color=0 through 10. POST /motor with port=1 or 2 and speed from -60 to 60. Zero stops the motor."),
  "phomemo-m110": bleDevice("Create a text and QR label in your browser and send it directly to the M110.", "POST /begin with size=9600 returns a token in result. POST /chunk with token, offset and hex in 800-byte steps. POST /finish with token ends the job. Use 320 × 240 monochrome pixels, black bits first from the MSB."),
  "yamaha-ydp-143": [web("Visualize active piano keys and their MIDI velocities in the browser."), api("GET /status returns the latest report. GET /keys returns 128 MIDI velocities indexed by note number.")],
  "ikea-obegransad": [web("Draw on the 16 × 16 light panel or send a progress bar over HTTP."), api("GET /status returns the latest report. POST /panel with pixels as 64 hex digits, row-major from the top left, MSB first, or progress=0 through 100.")],
  "roomba-650": [web("Check a Roomba’s battery and request a return to the charging dock over its serial port."), api("GET /status returns the latest report. POST /dock sends the Seek Dock command.")],
  "marantz-sr6004": [web("Select an input and adjust volume on a classic Marantz receiver over RS-232."), api("GET /status returns the latest report. POST /receiver with action=up or down, or source as a supported input code.")],
  "ecowitt-wh51": [web("Track up to eight soil probes by ID using a local CC1101 radio receiver."), api("GET /status returns the latest report. GET /beds lists recent sensors. POST /band with mhz=433, 868 or 915 stores the receiver setting.")],
  "game-boy-camera": [web("Capture Game Boy Camera prints via the link port and save them in a browser."), api("GET /status returns the latest report. GET /photo.bmp downloads the last complete monochrome image until reset.")],
  "xiaomi-mi-flora": bleDevice(
    "Track soil moisture, light, conductivity and temperature in a plant pot.",
  ),
  "aranet4": bluetoothSensor("Listen for Aranet4 broadcasts without pairing.", "CO₂, climate and battery level"),
  "hilink-ld2410c": [
    web("Detect moving and stationary occupants with a 24 GHz radar module."),
    api("Read the latest Hi-Link LD2410C data with GET /status."),
  ],
  "mopeka-pro-check": bluetoothSensor("Listen for Mopeka Pro Check broadcasts without pairing.", "LPG height, temperature and signal quality"),
  "xiaomi-lywsd03mmc": bleDevice(
    "Read temperature, humidity and battery voltage from a Mi Temperature and Humidity Monitor 2 using its live Bluetooth characteristic.",
  ),
  "airthings-wave-plus": bleDevice(
    "Read the short-term radon average, CO₂, humidity and temperature from a Wave Plus every five minutes.",
  ),
  "switchbot-bot": bleDevice(
    "Press a physical button once from a browser or local HTTP client.",
    "POST /press is also available.",
  ),
  "acaia-lunar": bleDevice(
    "Follow espresso weight in grams with a live chart of the latest 120 browser samples.",
  ),
  "niimbot-b1": bleDevice(
    "Print a 40 × 30 mm text label from your browser.",
    "Submit a print job with /begin, /chunk and /finish.",
  ),
  "concept2-pm5": bleDevice(
    "Use a tablet as a second rowing display with elapsed time, distance, stroke rate and pace per 500 metres.",
  ),
  "inkbird-int-12-bw": bleDevice(
    "Follow the temperature of both meat probes over local Wi-Fi.",
  ),
  "etekcity-esf-551": bleDevice(
    "Record the final stable weight in kilograms from a scale.",
  ),
  "bedjet-v3": bleDevice(
    "Check the operating mode and air temperature, then adjust the fan in five-percent steps without the phone app.",
    "POST /fan is also available.",
  ),
  "renogy-wanderer-10a": [
    web("Monitor battery charge, battery voltage, charging current and solar panel power using read-only Modbus requests every five seconds."),
    api("Read the latest Renogy Wanderer 10A data with GET /status."),
  ],
  "hoymiles-hm-600": [
    web("Read AC output, individual panel power and today’s energy from an HM-600-2T using an external 2.4 GHz radio."),
    api("Read the latest Hoymiles HM-600 data with GET /status."),
  ],
  "ikea-mittzon": [
    web("Follow the estimated height of an electric MITTZON desk while using the original handset."),
    api("Read the latest IKEA MITTZON data with GET /status."),
  ],
  "dymo-labelmanager-280": [
    { label: "RAW", description: "Send LabelManager-ready jobs to TCP port 9100." },
    bonjour("the DYMO print queue and setup page"),
    web("Print text or short QR codes on 12 mm D1 tape over Wi-Fi."),
    api("Read the latest DYMO LabelManager 280 data with GET /status. POST /print is also available."),
  ],
  "instax-square-link": bleDevice(
    "Print a square photo from your browser.",
    "Submit a print job with /begin, /chunk and /finish.",
  ),
  "oral-b-io-sense": bleDevice(
    "Follow an iO Sense charger’s session state and estimate brushing time from observed active intervals.",
  ),
  "mitsubishi-msz-ef12": [
    web("Read room temperature, operating mode and diagnostic codes from the indoor unit."),
    api("Read the latest Mitsubishi MSZ-EF12NAB-U2 data with GET /status. POST /target-temperature is also available."),
  ],
  "govee-h5075": bluetoothSensor("Identify H5075 sensors by their scan responses.", "temperature, humidity and battery level"),
  "quicklynks-bm2": bluetoothSensor("Read broadcasts only from the selected BM2.", "voltage and reported charge"),
  ruuvitag: bluetoothSensor("Receive RAWv2 broadcasts from RuuviTags.", "climate, motion and battery readings"),
  "tilt-hydrometer": bluetoothSensor("Identify Tilt and Tilt Pro broadcasts by color.", "specific gravity and temperature"),
  "airusb-scanner": [
    { label: "USB/IP", description: "Connect one computer at a time to the scanner on TCP port 3240." },
    bonjour("the USB/IP service"),
    setupApi("Read board details and nearby networks with GET /config.json."),
  ],
  "rtl-sdr": [
    web("Tune the receiver and watch its live spectrum and waterfall on port 8080."),
    { label: "RTL-TCP", description: "Stream I/Q to Gqrx on Mac or another SDR client on port 1234. Start at 250 kS/s." },
    { label: "USB/IP", description: "Switch to Linux USB/IP mode to attach the stick on port 3240 instead." },
    bonjour("the receiver control page"),
    api("Read /status and /iq on port 8080. POST /tune changes frequency and POST /mode selects the receiver mode."),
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
