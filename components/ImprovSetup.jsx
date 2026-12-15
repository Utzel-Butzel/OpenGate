"use client";
import { useEffect, useRef, useState } from "react";
import { ImprovSerial } from "@improv-wifi/serial-sdk/dist/serial.js";
import { ImprovBluetoothLE } from "@improv-wifi/ble-sdk/dist/ble.js";
import { IMPROV_BLE_SERVICE, hasGetWifiNetworksCapability } from "@improv-wifi/ble-sdk/dist/const.js";
import styles from "./Flasher.module.css";

// SDK debug traces include raw RPC payloads containing the Wi-Fi password.
const logger = { log() {}, debug() {}, error() {} };

// The SDK scans automatically during initialize(), before BOOT authorization.
// Defer that RPC until the user explicitly requests a scan on an authorized board.
class GateBluetooth extends ImprovBluetoothLE {
  async scanWifiNetworks() {}

  async scan() {
    await super.scanWifiNetworks();
    return this.wifiNetworks.map(({ ssid, rssi, security }) => ({
      name: ssid, rssi, secured: !security.includes("NO"),
    }));
  }
}

function visibleNetworks(results) {
  const strongest = new Map();
  for (const network of results) {
    if (!network.name || !network.name.trim()) continue;
    const previous = strongest.get(network.name);
    if (!previous || network.rssi > previous.rssi) strongest.set(network.name, network);
  }
  return [...strongest.values()].sort((a, b) => b.rssi - a.rssi);
}

function untilAborted(operation, signal) {
  return new Promise((resolve, reject) => {
    const stop = () => reject(signal.reason);
    if (signal.aborted) return stop();
    signal.addEventListener("abort", stop, { once: true });
    Promise.resolve(operation).then(resolve, reject).finally(() => signal.removeEventListener("abort", stop));
  });
}

export default function ImprovSetup({ gate }) {
  const [available, setAvailable] = useState(null);
  const [method, setMethod] = useState("usb");

  useEffect(() => {
    const usb = window.isSecureContext && !!navigator.serial;
    const ble = window.isSecureContext && !!navigator.bluetooth;
    setAvailable({ usb, ble });
    setMethod(usb ? "usb" : "ble");
  }, []);

  if (!available) return null;
  if (!available.usb && !available.ble) {
    return <p>Open this page over HTTPS or localhost in a browser with Web Serial or Web Bluetooth support.</p>;
  }

  return (
    <div>
      <div className={styles.transport} role="group" aria-label="Connect to the ESP32">
        <button type="button" aria-pressed={method === "usb"} disabled={!available.usb} onClick={() => setMethod("usb")}>
          <svg width="20" height="20" viewBox="0 0 24 24" aria-hidden="true">
            <path d="M12 19V3m-3 3 3-3 3 3M12 16l-6-4V9m6 5 6-4V8" />
            <circle cx="6" cy="8" r="1.5" /><circle cx="12" cy="20" r="1.5" />
            <rect x="16.5" y="5" width="3" height="3" />
          </svg>
          USB
        </button>
        <button type="button" aria-pressed={method === "ble"} disabled={!available.ble} onClick={() => setMethod("ble")}>
          <svg width="20" height="20" viewBox="0 0 24 24" aria-hidden="true">
            <path d="M5 6l13 12-6 4V2l6 4L5 18" />
          </svg>
          Bluetooth
        </button>
      </div>
      {(!available.usb || !available.ble) && (
        <p>This browser doesn’t support {!available.usb ? "Web Serial" : "Web Bluetooth"}.</p>
      )}
      <WifiSetupForm key={method} gate={gate} ble={method === "ble"} />
    </div>
  );
}

function WifiSetupForm({ gate, ble }) {
  const transport = ble ? "Bluetooth" : "USB";
  const [action, setAction] = useState(null);
  const [scan, setScan] = useState(null);
  const [manual, setManual] = useState(true);
  const [ssid, setSsid] = useState("");
  const [message, setMessage] = useState("");
  const [url, setUrl] = useState("");
  const passwordInput = useRef(null);
  const active = useRef(null);
  const busy = action !== null;
  const selected = manual ? null : scan.networks.find(network => network.name === ssid);

  useEffect(() => () => active.current?.abort(), []);

  function chooseNetwork(name, enterManually = manual) {
    setSsid(name);
    setManual(enterManually);
    setMessage("");
    setUrl("");
  }

  function submit(event) {
    event.preventDefault();
    const password = passwordInput.current?.value ?? "";
    const bytes = new TextEncoder();
    if (!ssid || bytes.encode(ssid).length > 32 || bytes.encode(password).length > 64) {
      setMessage("Enter a network name of 1–32 bytes and a password of up to 64 bytes.");
      return;
    }
    run("connect", password);
  }

  async function run(operation, password) {
    if (active.current) return;
    const scanning = operation === "scan";
    const controller = new AbortController();
    const { signal } = controller;
    active.current = controller;
    setAction(operation);
    setMessage(scan ? "Connecting to the Gate…" : "Select your Gate in the device picker.");
    setUrl("");
    let port, device, client, opened, timer;
    try {
      if (ble) {
        device = scan?.device ?? await navigator.bluetooth.requestDevice({ filters: [{ services: [IMPROV_BLE_SERVICE] }] });
      } else {
        // Reopen the exact board used for discovery without holding its UART between steps.
        port = scan?.port ?? await navigator.serial.requestPort();
      }
      signal.throwIfAborted();
      timer = setTimeout(() => controller.abort(new Error("Wi-Fi setup timed out. Check the Gate and retry.")), 90000);
      setMessage("Connecting to the Gate…");
      if (device) {
        client = new GateBluetooth(device, logger);
      } else {
        await port.open({ baudRate: 115200 });
        opened = true;
        client = new ImprovSerial(port, logger);
      }
      signal.throwIfAborted();
      client.addEventListener("disconnect", () => {
        if (!ble || client.currentState !== 4)
          controller.abort(new Error("The Gate disconnected. Reconnect and retry."));
      }, { signal });
      const initialized = client.initialize(15000);
      // A pending GATT connection can finish after the form has been closed.
      if (ble) initialized.finally(() => {
        if (signal.aborted) client.close();
      }).catch(() => {});
      await untilAborted(initialized, signal);
      if (scanning && ble && !hasGetWifiNetworksCapability(client.capabilities)) {
        setScan({ device, networks: [], unsupported: true });
        setManual(true);
        setMessage("This firmware can’t scan over Bluetooth. Flash the latest version, enter the name manually or scan via USB.");
        return;
      }
      if (ble && client.currentState !== 2) {
        setMessage("Press BOOT on the running Gate to authorize Wi-Fi setup.");
        await untilAborted(new Promise(resolve => {
          client.addEventListener("state-changed", () => {
            if (client.currentState === 2) resolve();
          }, { signal });
        }), signal);
      }
      if (scanning) {
        setMessage("The ESP32 is scanning for nearby Wi-Fi networks…");
        clearTimeout(timer);
        timer = setTimeout(() => controller.abort(new Error("Scan timed out.")), 30000);
        const networks = visibleNetworks(await untilAborted(client.scan(), signal));
        setScan({ port, device, networks });
        setManual(!networks.length);
        if (networks.length && !networks.some(network => network.name === ssid)) setSsid("");
        setMessage(networks.length
          ? `Found ${networks.length} ${networks.length === 1 ? "network" : "networks"}.`
          : "No networks found. Scan again or enter the network name manually.");
        return;
      }
      setMessage("The Gate is joining your Wi-Fi network…");
      await untilAborted(client.provision(ssid, password, 45000), signal);
      if (ble && client.currentState !== 4) throw new Error("The Gate could not join the network.");
      if (passwordInput.current) passwordInput.current.value = "";
      setMessage("The Gate is connected to Wi-Fi.");
      if (/^https?:\/\//i.test(client.nextUrl || "")) setUrl(client.nextUrl);
    } catch (error) {
      if (error?.name === "NotFoundError") setMessage("Device selection canceled.");
      else if (error?.name === "AbortError") setMessage(scanning ? "Scan canceled." : "Wi-Fi setup canceled.");
      else if (scanning) {
        setScan(null);
        setManual(true);
        setMessage(ble
          ? "Couldn’t scan over Bluetooth. Press BOOT on the running board and retry, or enter the network name manually."
          : "Couldn’t scan over USB. Check the UART connection and close the installer, or enter the network name manually.");
      } else if (ble && error?.name === "NetworkError") {
        setMessage("Couldn’t reconnect to the board. Press BOOT and try again.");
      } else {
        setMessage(error?.message || "Wi-Fi setup failed. Check the network name and password, then retry.");
      }
    } finally {
      clearTimeout(timer);
      controller.abort();
      try {
        await client?.close();
      } finally {
        if (opened) await port.close().catch(() => {});
        active.current = null;
        setAction(null);
      }
    }
  }

  return (
    <>
      <p>
        {ble ? (gate.esphome
          ? "Wait until the board is offline, then select it and press BOOT when prompted."
          : "Press BOOT on the running ESP32, then select it within one minute.")
          : "Connect the ESP32’s UART port via USB and close the installer or serial monitor."}
        {" "}Use a 2.4 GHz network.
      </p>
      <form onSubmit={submit}>
        <div className={styles.networkRow}>
          <label>
            {manual ? "Network name" : "Available networks"}
            {manual ? (
              <input name="ssid" required maxLength={32} disabled={busy} autoCapitalize="none"
                spellCheck={false} value={ssid} onChange={event => chooseNetwork(event.target.value)} />
            ) : (
              <select name="ssid" required disabled={busy} value={ssid}
                onChange={event => chooseNetwork(event.target.value)}>
                <option value="" disabled>Choose a network</option>
                {scan.networks.map(network => (
                  <option key={network.name} value={network.name}>
                    {network.name} · {network.secured ? "Secured" : "Open"} · {network.rssi} dBm
                  </option>
                ))}
              </select>
            )}
          </label>
          {!scan?.unsupported && (
            <button className="btn" type="button" disabled={busy} onClick={() => run("scan")}>
              {action === "scan" ? "Scanning…" : scan ? "Scan again" : `Scan via ${transport}`}
            </button>
          )}
        </div>
        {scan && (
          <div className={styles.networkOptions}>
            {scan.networks.length > 0 && (
              <button type="button" disabled={busy} onClick={() => chooseNetwork("", !manual)}>
                {manual ? "Choose from list" : "Enter manually"}
              </button>
            )}
            <button type="button" disabled={busy} onClick={() => {
              if (passwordInput.current) passwordInput.current.value = "";
              setScan(null);
              chooseNetwork("", true);
            }}>Change board</button>
          </div>
        )}
        {selected?.secured !== false && (
          <label>Wi-Fi password<input key={manual ? "manual" : `network-${ssid}`} ref={passwordInput} name="password"
            type="password" maxLength={64} disabled={busy} autoComplete="off" /></label>
        )}
        <div className="actions">
          <button className="btn primary" type="submit" disabled={busy}>Set up over {transport}</button>
          {busy && <button className="btn" type="button" onClick={() => active.current?.abort()}>Cancel</button>}
        </div>
      </form>
      <p role="status">{message} {url && <a href={url}>Open device page</a>}</p>
    </>
  );
}
