import Link from "next/link";
import Image from "next/image";
import Arrow from "../components/Arrow";
import { Icon as TechnologyIcon } from "../components/GateTechnologies";
import LabelPrinter from "../components/LabelPrinter";
import usbPrinter from "../public/images/usb-printer-cutout.webp";
import qlPrinter from "../public/images/ql-printer-cutout.webp";
import wifiPrinting from "../public/images/wifi-usb-printing.webp";

const connections = [
  ["USB", "Wi-Fi"],
  ["Bluetooth LE", "Wi-Fi"],
  ["GPIO", "Wi-Fi"],
  ["GPIO", "Bluetooth LE"],
];

function ConnectionLabel({ label }) {
  return (
    <span>
      <TechnologyIcon label={label} />
      {label === "Bluetooth LE" ? (
        <>
          <span className="bluetooth-name">Bluetooth LE</span>
          <abbr title="Bluetooth Low Energy">BLE</abbr>
        </>
      ) : label}
    </span>
  );
}

const useCases = [
  {
    title: "Give a USB printer Wi-Fi",
    device: "usb-printer",
    speech: "Thanks for not throwing me away!",
    image: usbPrinter,
    alt: "An OpenGate adapter beside a laser printer with a page in the output tray",
    description: "Plug the printer into the board’s powered USB host port. Add it as a network printer on your computer, then print over Wi-Fi with its usual driver.",
    href: "/gates/usb-print-bridge",
    link: "Check printer compatibility",
  },
  {
    title: "Count boxes with a foot switch",
    device: "foot-switch",
    speech: "Every step counts now!",
    image: "/images/foot-switch-cutout.webp",
    alt: "A foot pedal connected to OpenGate beside a sealed parcel",
    description: "Wire a foot switch to the board and open the counter in a browser. Tap the pedal as you seal each box. The total goes up by one, even if you hold the pedal down.",
    href: "/gates/bench-counter",
    link: "Set up a bench counter",
  },
  {
    title: "Print labels at the packing station",
    device: "label-printer",
    speech: "Who’s obsolete now?",
    image: qlPrinter,
    alt: "A Brother label printer connected to OpenGate printing a barcode label",
    description: "Keep a Brother QL printer next to your parcels. Send a label from your desk over Wi-Fi and pick it up as you pack. Try a sample on a 62 mm roll first.",
    href: "/gates/brother-ql500",
    link: "Find your Brother QL model",
  },
];

export default function Home() {
  return (
    <>
      <section className="hero">
        <div>
          <h1>
            Give hardware
            <br />a <em>second life</em>
          </h1>
          <p className="lead">
            Bring the equipment you already own onto the network.
          </p>
          <div className="actions">
            <Link className="btn primary" href="/gates">
              Explore the Gates <Arrow />
            </Link>
          </div>
        </div>
        <LabelPrinter />
      </section>
      <section className="use-cases" aria-labelledby="use-cases-heading">
        <h2 id="use-cases-heading">What can you do with OpenGate?</h2>
        <div className="use-case-grid">
          {useCases.map(({ title, device, speech, image, alt, description, href, link }) => (
            <article key={href}>
              <figure data-device={device}>
                <figcaption className="speech-bubble">
                  <svg aria-hidden="true" viewBox="0 0 180 56" preserveAspectRatio="none">
                    <path d="M90 1 C151 1 179 6 179 28 S148 55 86 55 Q73 66 63 73 Q68 62 68 54 C22 53 1 47 1 28 C1 8 26 1 90 1Z" />
                  </svg>
                  {speech}
                </figcaption>
                <Image
                  src={image}
                  alt={alt + " (AI-generated illustration)"}
                  width={1200}
                  height={800}
                  sizes="(max-width: 750px) 74vw, (max-width: 1280px) 25vw, 302px"
                />
              </figure>
              <h3>{title}</h3>
              <p>{description}</p>
              <Link href={href}>{link} <Arrow /></Link>
            </article>
          ))}
        </div>
      </section>
      <ul className="connection-strip" aria-label="Connection options">
        {connections.map(([from, to]) => (
          <li key={from + to}>
            <ConnectionLabel label={from} />
            <svg viewBox="0 0 24 24" role="img" aria-label="to" fill="none"
              stroke="currentColor" strokeWidth="2.2" strokeLinecap="round" strokeLinejoin="round">
              <path d="M5 12h14m-6-6 6 6-6 6" />
            </svg>
            <ConnectionLabel label={to} />
          </li>
        ))}
      </ul>
      <section className="getting-started" aria-labelledby="setup-heading">
        <div className="setup-board">
          <h2 id="setup-heading">What you need</h2>
          <p>
            An <strong>ESP32-S3-DevKitC-1</strong> costs around <strong>€10</strong>.
            That little board is the adapter. The case in the photos is optional.
          </p>
          <Image
            src="/images/gates/opengate-base-v2.webp"
            alt="ESP32-S3-DevKitC-1 board with two USB ports"
            width={1024}
            height={1024}
            sizes="240px"
          />
        </div>
        <ol className="setup-steps">
          <li>
            <h3>Choose a Gate</h3>
            <p>
              Find your device in the <Link href="/gates">Library</Link>. Each Gate is
              a program for the board. Its guide lists the cables and connections
              your device needs.
            </p>
          </li>
          <li>
            <h3>Install it from your browser</h3>
            <p>
              Connect the board’s USB-to-UART port to your computer with a USB data
              cable. Open the <Link href="/flash">Flasher</Link> in desktop Chrome
              or Edge, select your Gate and click <strong>Connect &amp; flash</strong>.
            </p>
          </li>
          <li>
            <h3>Connect your device</h3>
            <p>Connect one USB port to power and the other to your printer.</p>
          </li>
        </ol>
      </section>
      <aside className="openpaper-promo" aria-label="Advertisement by paperlesspaper">
        <a href="https://paperlesspaper.de/en/openpaper-l" rel="sponsored">
          <Image
            src="/images/partners/openpaper-l.svg"
            width={840}
            height={264}
            unoptimized
            alt="Get a frame. Support Open Source. Explore OpenPaper, the open-source e-paper frame by paperlesspaper."
          />
        </a>
      </aside>
      <Image
        className="printer-connection"
        src={wifiPrinting}
        alt="A laptop sends a print job over Wi-Fi to an ESP32-S3 connected by USB to a vintage printer (AI-generated illustration)"
        sizes="(max-width: 1280px) 90vw, 1152px"
      />
    </>
  );
}
