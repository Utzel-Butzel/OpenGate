export const site = "https://opengate.polyxo.de";

export function pageMetadata({ path, title, description, image, alt }) {
  const url = new URL(path, site).href;
  const src = new URL(`/social/${image}.jpg`, site).href;
  const heading = path === "/" ? title : title + " · OpenGate";
  return {
    title: { absolute: heading },
    description,
    alternates: { canonical: url },
    openGraph: {
      type: "website",
      siteName: "OpenGate",
      locale: "en_US",
      title: heading,
      description,
      url,
      images: [{ url: src, width: 1200, height: 630, type: "image/jpeg", alt }],
    },
    twitter: {
      card: "summary_large_image",
      title: heading,
      description,
      images: [{ url: src, alt }],
    },
  };
}

export const homeMetadata = pageMetadata({
  path: "/",
  title: "OpenGate — Give hardware a second life",
  description: "Turn an ESP32-S3 into a Wi-Fi adapter for printers, scanners, sensors and more. Choose a Gate and install it right from your browser.",
  image: "home",
  alt: "OpenGate gives a vintage label printer Wi-Fi. Its label reads “I have Wi-Fi now.”",
});

export const libraryMetadata = pageMetadata({
  path: "/gates",
  title: "Gate library",
  description: "Find ESP32-S3 firmware for your device. Check compatible models, see how to wire them and install your Gate from the browser.",
  image: "library",
  alt: "OpenGate library featuring a USB label printer connected to an ESP32-S3 adapter.",
});

export const studioMetadata = pageMetadata({
  path: "/studio",
  title: "Create a new Connector",
  description: "Build a new ESP32-S3 integration with your own AI assistant. Test it on your hardware, then submit it for review or keep it private.",
  image: "studio",
  alt: "Create a new Connector with a custom foot switch counter for a packing bench.",
});

export function gateMetadata(gate) {
  return pageMetadata({
    path: "/gates/" + gate.id,
    title: gate.name,
    description: gate.summary,
    image: "gates/" + gate.id,
    alt: gate.name + " with " + gate.cover.product + " from the OpenGate library.",
  });
}

export function flasherMetadata(gate) {
  if (gate) {
    return pageMetadata({
      path: "/flash?gate=" + gate.id,
      title: "Flash " + gate.name,
      description: "Install " + gate.name + " firmware on an ESP32-S3 over USB using desktop Chrome or Edge. " + gate.summary,
      image: "gates/" + gate.id,
      alt: gate.name + " firmware for the ESP32-S3, featuring " + gate.cover.product + ".",
    });
  }
  return pageMetadata({
    path: "/flash",
    title: "Browser flasher",
    description: "Connect an ESP32-S3 over USB, pick your Gate and flash the firmware in desktop Chrome or Edge. No local toolchain required.",
    image: "flash",
    alt: "OpenGate browser flasher for the ESP32-S3 development board.",
  });
}
