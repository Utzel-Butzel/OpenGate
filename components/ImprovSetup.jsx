"use client";
import { useEffect, useRef, useState } from "react";
import { ImprovSerial } from "@improv-wifi/serial-sdk/dist/serial.js";
import { ImprovBluetoothLE } from "@improv-wifi/ble-sdk/dist/ble.js";
import { IMPROV_BLE_SERVICE } from "@improv-wifi/ble-sdk/dist/const.js";

// SDK debug traces include raw RPC payloads containing the Wi-Fi password.
const logger = { log() {}, debug() {}, error() {} };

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
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState("");
  const [url, setUrl] = useState("");
  const active = useRef(null);
  useEffect(() => {
    setAvailable({
      usb: window.isSecureContext && !!navigator.serial,
      ble: window.isSecureContext && !!navigator.bluetooth,
    });
    return () => active.current?.abort();
  }, []);

  async function submit(event) {
    event.preventDefault();
    if (active.current) return;
    const form = event.currentTarget;
    const ssid = form.elements.ssid.value;
    const password = form.elements.password.value;
    const bytes = new TextEncoder();
    if (!ssid || bytes.encode(ssid).length > 32 || bytes.encode(password).length > 64) {
      setMessage("Enter a network name of 1–32 bytes and a password of up to 64 bytes.");
      return;
    }
    const ble = !available.usb || event.nativeEvent.submitter?.value === "ble";
    const controller = new AbortController();
    const { signal } = controller;
    active.current = controller;
    setBusy(true);
    setMessage("Select your Gate in the device picker.");
    setUrl("");
    let port, device, client, opened, timer;
    try {
      if (ble) {
        device = await navigator.bluetooth.requestDevice({ filters: [{ services: [IMPROV_BLE_SERVICE] }] });
      } else {
        port = await navigator.serial.requestPort();
      }
      signal.throwIfAborted();
      timer = setTimeout(() => controller.abort(new Error("Wi-Fi setup timed out. Check the Gate and retry.")), 90000);
      setMessage("Connecting to the Gate…");
      if (device) {
        client = new ImprovBluetoothLE(device, logger);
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
      if (ble && client.currentState !== 2) {
        setMessage("Press BOOT on the running Gate to authorize Wi-Fi setup.");
        await untilAborted(new Promise(resolve => {
          client.addEventListener("state-changed", () => {
            if (client.currentState === 2) resolve();
          }, { signal });
        }), signal);
      }
      setMessage("The Gate is joining your Wi-Fi network…");
      await untilAborted(client.provision(ssid, password, 45000), signal);
      if (ble && client.currentState !== 4) throw new Error("The Gate could not join the network.");
      form.elements.password.value = "";
      setMessage("The Gate is connected to Wi-Fi.");
      if (/^https?:\/\//i.test(client.nextUrl || "")) setUrl(client.nextUrl);
    } catch (error) {
      if (error?.name === "NotFoundError") setMessage("Device selection canceled.");
      else if (error?.name === "AbortError") setMessage("Wi-Fi setup canceled.");
      else
        setMessage(error?.message || "Wi-Fi setup failed. Check the network name and password, then retry.");
    } finally {
      clearTimeout(timer);
      controller.abort();
      try {
        await client?.close();
      } finally {
        if (opened) await port.close().catch(() => {});
        active.current = null;
        setBusy(false);
      }
    }
  }

  return (
    <div>
      <p>Use a 2.4 GHz network. For USB, keep UART connected and close the installer or serial monitor.</p>
      {gate.id === "airusb-scanner" || gate.id === "victron-smartsolar" ? (
        <p>For Bluetooth, wait until Wi-Fi is offline. Press BOOT when prompted.</p>
      ) : (
        <p>For Bluetooth, press BOOT on the running board before selecting it.</p>
      )}
      {available && (available.usb || available.ble) ? (
        <form onSubmit={submit}>
          <label>Network name<input name="ssid" required maxLength={32} disabled={busy} autoCapitalize="none" spellCheck={false} /></label>
          <label>Wi-Fi password<input name="password" type="password" maxLength={64} disabled={busy} autoComplete="off" /></label>
          <div className="actions">
            {available.usb && <button className="btn" type="submit" value="usb" disabled={busy}>Set up over USB</button>}
            {available.ble && <button className="btn" type="submit" value="ble" disabled={busy}>Set up over Bluetooth</button>}
            {busy && <button className="btn" type="button" onClick={() => active.current?.abort()}>Cancel</button>}
          </div>
        </form>
      ) : available && <p>Open this page over HTTPS or localhost in a browser with Web Serial or Web Bluetooth support.</p>}
      <p role="status">{message} {url && <a href={url}>Open device page</a>}</p>
    </div>
  );
}
