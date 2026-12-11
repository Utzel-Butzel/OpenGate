import Link from "next/link";
import Image from "next/image";
import LabelPrinter from "../components/LabelPrinter";
import usbPrinter from "../public/images/usb-printer-cutout.webp";
import qlPrinter from "../public/images/ql-printer-cutout.webp";

const useCases = [
  {
    title: "Give a USB printer Wi-Fi",
    image: usbPrinter,
    alt: "An OpenGate adapter beside a laser printer with a page in the output tray",
    description: "Plug the printer into the board’s powered USB host port. Add it as a network printer on your computer, then print over Wi-Fi with its usual driver.",
    href: "/gates/usb-print-bridge",
    link: "Check printer compatibility",
  },
  {
    title: "Count boxes with a foot switch",
    image: "/images/foot-switch-cutout.webp",
    alt: "A foot pedal connected to OpenGate beside a sealed parcel",
    description: "Wire a foot switch to the board and open the counter in a browser. Tap the pedal as you seal each box. The total goes up by one, even if you hold the pedal down.",
    href: "/gates/bench-counter",
    link: "Set up a bench counter",
  },
  {
    title: "Print labels at the packing station",
    image: qlPrinter,
    alt: "A Brother label printer connected to OpenGate printing a barcode label",
    description: "Keep a Brother QL printer next to your parcels. Send a label from your desk over Wi-Fi and pick it up as you pack. Try a sample on a 62 mm roll first.",
    href: "/gates/brother-ql500",
    link: "Find your Brother QL model",
  },
];

function Arrow() {
  return (
    <svg className="link-arrow" viewBox="0 0 16 16" width="16" height="16" aria-hidden="true">
      <path className="arrow-shaft" d="M2 8h11" />
      <path className="arrow-tip" d="m5 3 5 5-5 5" />
    </svg>
  );
}

export default function Home() {
  return (
    <>
      <section className="hero">
        <div>
          <h1>
            Give hardware
            <br />a <em>second life.</em>
          </h1>
          <p className="lead">
            Bring the equipment you already own onto the network.
          </p>
          <div className="actions">
            <Link className="btn explore-gates" href="/gates">
              Explore the Gates <Arrow />
            </Link>
          </div>
        </div>
        <LabelPrinter />
      </section>
      <section className="use-cases" aria-labelledby="use-cases-heading">
        <h2 id="use-cases-heading">What can you do with OpenGate?</h2>
        <div className="use-case-grid">
          {useCases.map(({ title, image, alt, description, href, link }) => (
            <article key={href}>
              <Image
                src={image}
                alt={alt + " (AI-generated illustration)"}
                width={1200}
                height={800}
                sizes="(max-width: 750px) 74vw, (max-width: 1280px) 25vw, 302px"
              />
              <h3>{title}</h3>
              <p>{description}</p>
              <Link href={href}>{link} <Arrow /></Link>
            </article>
          ))}
        </div>
      </section>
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
    </>
  );
}
