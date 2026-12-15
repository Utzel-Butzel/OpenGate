"use client";

import { usePathname } from "next/navigation";

const taglines = {
  "/": "See? You were right to keep that cable.",
  "/gates": "Your junk drawer, now with a search bar.",
  "/flash": "Cancelling retirement… Please don’t unplug.",
  "/studio": "“I might need this someday.” Welcome to someday.",
  "/gates/airusb-scanner": "First scan over Wi-Fi? The receipt for the scanner you just returned.",
  "/gates/apc-br1000g": "When the power goes out, guess who’s still working.",
  "/gates/bench-counter": "One small step for you. One more shift for an old pedal.",
  "/gates/benq-screenbar-halo": "Turns out the old lamp had a bright future.",
  "/gates/brother-hl1110": "Your old printer can finally work from home.",
  "/gates/brother-ptouch-cube": "Go ahead. Label the junk drawer “Inventory”.",
  "/gates/brother-ql500": "The label maker has filed an objection to “obsolete”.",
  "/gates/epson-tmt20ii": "New receipt printer × 0. Total $0.00. Would you like a receipt?",
  "/gates/esp3d-3d-printer": "The old printer is printing its own upgrade bracket.",
  "/gates/esp3d-cnc": "Still cutting corners. Exactly where the drawing says.",
  "/gates/esp3d-sand-table": "Years later, still drawing the line at retirement.",
  "/gates/ftdi-friend": "Old serial devices have plenty to say. Slowly.",
  "/gates/hp-laserjet-p2015": "It waited years for AirPrint. Now it’s waiting for paper.",
  "/gates/ikea-vindriktning": "Back to measuring dust instead of collecting it.",
  "/gates/neewer-bp66": "Your old video lights just got renewed for another season.",
  "/gates/nibe-f-series": "The old heat pump is warming up to Home Assistant.",
  "/gates/opengate-base": "Tiny board seeks old hardware for a long-term connection.",
  "/gates/roland-f20": "The piano’s back on tour. First stop, the living room.",
  "/gates/silhouette-cameo": "Guess who made the cut again.",
  "/gates/sml-meter": "The old meter has been keeping a very detailed diary.",
  "/gates/tera-d5100y": "That first beep means “Where have you been?”",
  "/gates/tfa-airco2ntrol-mini": "Your old CO₂ monitor still knows when a meeting needs to end.",
  "/gates/tsc-ttp244-pro": "Please relabel “Old stock” as “Experienced staff”.",
  "/gates/usb-gnss": "After years in a drawer, it still knows exactly where it is.",
  "/gates/usb-microphone": "Is this thing still on? It is now.",
  "/gates/usb-parcel-scale": "Years on the shelf and still pulling its weight.",
  "/gates/usb-print-bridge": "Your printer just got Wi-Fi. It still wants cyan.",
  "/gates/usb-rfid-nfc": "The old reader just clocked itself back in.",
  "/gates/usb-temper": "Your old thermometer is cool again. 18 °C, to be precise.",
  "/gates/usb-webcam": "Look who’s back. In exactly the same resolution.",
  "/gates/victron-smartsolar": "Another day in the sun for the old charge controller.",
  "/gates/zebra-zp450": "Shipping destination changed from “Recycling” to “Back to work”.",
};

export default function FooterTagline() {
  const pathname = usePathname();
  return (
    <span className="footer-tagline">
      {taglines[pathname] ?? "That box of old cables is starting to look like a good investment."}
    </span>
  );
}
