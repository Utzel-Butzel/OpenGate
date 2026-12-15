import test from "node:test";
import assert from "node:assert/strict";
import { getGates } from "../lib/catalog.mjs";
import { deviceConnections } from "../lib/gate-connections.mjs";
import { technologyIcons } from "../components/technology-icons.mjs";

const gates = getGates();
const services = id => gates.find(gate => gate.id === id).technologies;

test("each Gate describes the device side of the connection", () => {
  for (const { id } of gates) {
    const connection = deviceConnections[id];
    assert.ok(connection, id);
    assert.ok(technologyIcons[connection.label], id);
    assert.ok(connection.description.trim(), id);
  }
  assert.equal(deviceConnections["hp-laserjet-p2015"].label, "USB");
  assert.equal(deviceConnections["bench-counter"].label, "GPIO");
  assert.match(deviceConnections["bench-counter"].description, /GPIO4 and GND/);
  assert.equal(deviceConnections["victron-smartshunt"].label, "Bluetooth LE");
  assert.equal(deviceConnections["opengate-base"].label, "ESP32-S3");
});

test("each Gate lists distinct technologies with icons and explanations", () => {
  for (const gate of gates) {
    const labels = gate.technologies.map(t => t.label);
    assert.ok(labels.length, gate.id);
    assert.equal(new Set(labels).size, labels.length, gate.id);
    assert.equal(labels.includes("REST API"), Boolean(gate.restApi), gate.id);
    for (const { label, description } of gate.technologies) {
      assert.ok(technologyIcons[label], `${gate.id} needs an icon for ${label}`);
      assert.ok(description.trim(), `${gate.id} needs a description for ${label}`);
    }
  }
});

test("the pedal exposes its count in a browser and over HTTP", () => {
  const counter = services("bench-counter");
  assert.deepEqual(counter.map(t => t.label), ["Wi-Fi", "Web app", "REST API"]);
  assert.match(counter.find(t => t.label === "REST API").description, /GET \/count/);
});

test("driverless printing depends on the connected model", () => {
  for (const label of ["IPP", "AirPrint"]) {
    assert.ok(services("hp-laserjet-p2015").some(t => t.label === label && !t.qualifier));
    assert.match(services("usb-print-bridge").find(t => t.label === label).qualifier, /P2015/);
    assert.ok(!services("brother-hl1110").some(t => t.label === label));
  }
});

test("a setup portal is distinct from a web app", () => {
  const meter = services("sml-meter");
  assert.ok(meter.some(t => t.label === "MQTT"));
  assert.ok(!meter.some(t => t.label === "Web app"));
  assert.match(meter.find(t => t.label === "REST API").qualifier, /setup only/i);
});
