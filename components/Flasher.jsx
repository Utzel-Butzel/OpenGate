"use client";
import { useState, useEffect, useRef } from "react";
import Image from "next/image";
import GateCover from "./GateCover";
import styles from "./Flasher.module.css";
import ImprovSetup from "./ImprovSetup";

export default function Flasher({ gates, initial }) {
  const [id, setId] = useState(
    gates.find((g) => g.id === initial)?.id || gates[0]?.id || "",
  );
  const [status, setStatus] = useState("Loading the installer…");
  const wifi = useRef(null);
  const gate = gates.find((g) => g.id === id);

  useEffect(() => {
    function showWifi() {
      if (location.hash === "#wifi" && wifi.current) {
        wifi.current.open = true;
        wifi.current.scrollIntoView();
      }
    }
    showWifi();
    window.addEventListener("hashchange", showWifi);
    return () => window.removeEventListener("hashchange", showWifi);
  }, []);

  useEffect(() => {
    if (!window.isSecureContext || !("serial" in navigator)) {
      setStatus(
        "Open this page in desktop Chrome or Edge over HTTPS or localhost to access a serial port.",
      );
      return;
    }
    import("esp-web-tools/dist/web/install-button.js")
      .then(() => setStatus(""))
      .catch(() =>
        setStatus("The installer could not load. Reload this page to retry."),
      );
  }, []);

  if (!gate) return <p>No packaged firmware is available yet.</p>;

  return (
    <>
      <ol className={styles.steps} aria-label="Firmware installation">
        <li>
          <div className={styles.picture}>
            <GateCover
              className={styles.product}
              cover={gate.cover || gate.devices?.[0]?.cover}
              sizes="260px"
              loading="eager"
            />
          </div>
          <div className={styles.body}>
            <h2>Choose your Gate</h2>
            <select
              aria-label="Gate"
              value={id}
              onChange={(e) => setId(e.target.value)}
            >
              {gates.map((g) => (
                <option key={g.id} value={g.id}>
                  {g.name} · v{g.version}
                </option>
              ))}
            </select>
            <details>
              <summary>Required hardware</summary>
              <p>{gate.hardware}</p>
              {gate.devices && <p>{gate.devices.map(device => device.name).join(" · ")}</p>}
              <p>{gate.summary}</p>
            </details>
          </div>
        </li>
        <li>
          <div className={styles.picture}>
            <Image
              src="/images/flash/uart.svg"
              loading="eager"
              width={380}
              height={216}
              alt="On the ESP32-S3-DevKitC-1, use the socket marked UART next to BOOT. Leave the USB socket free."
            />
          </div>
          <div className={styles.body}>
            <h2>Connect via USB</h2>
            <p>
              Connect your computer to the port marked <strong>UART</strong> on
              the board with a <strong>USB data cable</strong>.
            </p>
            <details>
              <summary>Board not found?</summary>
              <p>Close any serial monitor. Try another data cable or USB port.</p>
              <p>If flashing won’t start, hold BOOT, tap RESET, then release BOOT and retry.</p>
            </details>
          </div>
        </li>
        <li>
          <div className={styles.picture}>
            <Image
              src="/images/flash/port.svg"
              loading="eager"
              width={380}
              height={216}
              alt="Example browser dialog with USB Serial selected and the pointer on Connect."
            />
          </div>
          <div className={styles.body}>
            <h2>Flash the board</h2>
            <p>
              Select the board’s port, click <strong>Connect</strong>, then
              confirm <strong>Install</strong>. Keep the board plugged in.
            </p>
            {status ? (
              <div role="status">{status}</div>
            ) : (
              <esp-web-install-button key={id} manifest={gate.manifest}>
                <button className="btn primary" slot="activate">
                  Connect &amp; flash
                  <svg width="17" height="17" viewBox="0 0 20 20" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">
                    <path d="M3 10h14m-6-6 6 6-6 6" />
                  </svg>
                </button>
              </esp-web-install-button>
            )}
            <small>Replaces the current firmware on this board.</small>
          </div>
        </li>
      </ol>
      <section className={styles.after} key={id}>
        <h2>After flashing</h2>
        {gate.improv && (
          <details id="wifi" ref={wifi}>
            <summary>
              <svg width="24" height="24" viewBox="0 0 24 24" aria-hidden="true">
                <path d="M2 8a16 16 0 0 1 20 0M5 12a11 11 0 0 1 14 0M8 16a6.5 6.5 0 0 1 8 0"/>
                <circle cx="12" cy="19" r="1"/>
              </svg>
              Set up Wi-Fi
            </summary>
            <ImprovSetup gate={gate} />
          </details>
        )}
        <details>
          <summary>
            <svg width="24" height="24" viewBox="0 0 24 24" aria-hidden="true">
              <path d="M12 6Q7 3 2 5v14q5-2 10 1 5-3 10-1V5q-5-2-10 1v14"/>
            </svg>
            {gate.name} setup
          </summary>
          <p>{gate.instructions}</p>
        </details>
      </section>
    </>
  );
}
