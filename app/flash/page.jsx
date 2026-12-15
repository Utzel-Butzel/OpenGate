import { cache } from "react";
import { flasherMetadata } from "../../lib/metadata.mjs";
import { getGates } from "../../lib/catalog.mjs";
import Flasher from "../../components/Flasher";
import styles from "../../components/Flasher.module.css";

const flashableGates = cache(() => getGates().filter((g) => g.manifest));

export async function generateMetadata({ searchParams }) {
  const { gate } = await searchParams;
  return flasherMetadata(gate && flashableGates().find((g) => g.id === gate));
}

export default async function Page({ searchParams }) {
  const { gate } = await searchParams;
  return (
    <>
      <div className={`pagehead ${styles.heading}`}>
        <h1>Browser flasher</h1>
        <p>
          <svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" aria-hidden="true">
            <rect x="4" y="4" width="16" height="13" rx="2" />
            <path d="M1 20h22" />
          </svg>
          Use Chrome or Edge on desktop.
        </p>
      </div>
      <Flasher gates={flashableGates()} initial={gate} />
      <section className={styles.accordion} aria-labelledby="faq-heading">
        <h2 id="faq-heading">FAQ</h2>
        <details>
          <summary>Which device do I need?</summary>
          <p>
            You’ll flash an <strong>ESP32-S3-DevKitC-1</strong> board. Your printer,
            scanner or other device keeps its original firmware. Check
            <strong> Required hardware</strong> in step 1 for the board version
            and accessories your Gate needs.
          </p>
        </details>
        <details>
          <summary>Which device do I select in the browser?</summary>
          <p>
            Select the board’s serial port. It may appear as <strong>USB Serial</strong>.
            If several ports are listed, unplug the board before starting the
            installation, then plug it back in. Choose the port that reappears.
          </p>
        </details>
        <details>
          <summary>Why isn’t my USB device getting 5 V?</summary>
          <p>
            <strong>USB Power Switch</strong> requires an open USB-OTG jumper.
            Bridging it bypasses the switch. Follow the Gate’s wiring guide
            before connecting a load.
          </p>
          <p>
            For other Gates, some ESP32-S3 boards only supply <strong>5 V (VBUS)</strong> on the
            USB host port after you bridge two small pads with solder. Look for
            a jumper marked <strong>USB-OTG</strong>, often on the back of the board.
          </p>
          <p>
            Check your board’s schematic to confirm which pads enable USB host
            power. The <strong>IN-OUT</strong> jumper may control the 5 V header
            pin instead. Disconnect all cables before soldering. Afterward, use
            the USB-to-UART port to connect the board to your computer.
          </p>
        </details>
        <details>
          <summary>Can I use the same board for another Gate?</summary>
          <p>
            Yes. Choose a different Gate in step 1 and flash the board again.
            The new Gate replaces the one currently installed.
          </p>
        </details>
      </section>
    </>
  );
}
