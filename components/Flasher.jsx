"use client";
import { useState, useEffect } from "react";
export default function Flasher({ gates, initial }) {
  const [id, setId] = useState(
    gates.find((g) => g.id === initial)?.id || gates[0]?.id || "",
  );
  const [status, setStatus] = useState("Loading the installer…");
  const gate = gates.find((g) => g.id === id);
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
  return (
    <section className="split">
      <div className="panel">
        <div className="eyebrow">Install firmware</div>
        <h2>Choose your Gate</h2>
        {gate ? (
          <>
            <label>
              Gate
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
            </label>
            <p>{gate.summary}</p>
            <div className="note">{gate.hardware}</div>
            <p>
              Installation replaces the current firmware on the selected board.
            </p>
            {status ? (
              <div role="status">{status}</div>
            ) : (
              <esp-web-install-button key={id} manifest={gate.manifest}>
                <button className="btn primary" slot="activate">
                  Connect &amp; flash ↗
                </button>
              </esp-web-install-button>
            )}
          </>
        ) : (
          <p>No packaged firmware is available yet.</p>
        )}
      </div>
      <aside className="side">
        <h3>Before you connect</h3>
        <ol>
          <li>Use a desktop browser with Web Serial support.</li>
          <li>
            Connect the board’s USB-to-UART port with a data cable. Close any
            serial monitor.
          </li>
          <li>
            Select the board’s serial port in the browser, then confirm
            installation.
          </li>
        </ol>
        {gate && (
          <>
            <h3>After flashing</h3>
            <p>{gate.instructions}</p>
          </>
        )}
      </aside>
    </section>
  );
}
