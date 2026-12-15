import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";
import { getGates } from "../lib/catalog.mjs";
import { gateFiles, pullRequest } from "../lib/contribution.mjs";
import { parseDraft } from "../lib/draft.mjs";
import { gateSchema } from "../lib/schema.mjs";

test("the catalog includes counter and print request examples", () => {
  const gates = getGates();
  const { restApi } = gates.find(gate => gate.id === "bench-counter");
  assert.match(restApi, /GET \/count/);
  assert.ok(restApi.includes("http://192.168.4.1/count"));
  assert.ok(restApi.includes('{"count":5}'));

  for (const id of ["epson-tmt20ii", "tsc-ttp244-pro", "zebra-zp450"]) {
    const docs = gates.find(gate => gate.id === id).restApi;
    assert.ok(docs.includes("POST /api/print"), id);
    assert.ok(docs.includes("X-OpenGate: 1"), id);
    assert.ok(docs.includes("--data-urlencode 'text="), id);
  }
});

test("Studio retains REST instructions through import, export and review", async () => {
  const gate = gateSchema.strip().parse(getGates().find(g => g.id === "bench-counter"));
  const source = readFileSync("gates/bench-counter/src/main.cpp", "utf8");
  const draft = await parseDraft(JSON.stringify({ gate, source }));
  assert.equal(JSON.parse(gateFiles(draft)["gate.json"]).restApi, gate.restApi);
  assert.ok(pullRequest(draft).body.includes("## REST API\n\n" + gate.restApi));
});

test("every USB printer Gate offers optional binary HTTP printing", () => {
  const printers = getGates().filter(g => g.category === "Printing" && g.technologies.some(t => t.label === "RAW"));
  assert.ok(printers.length >= 8);
  for (const { id, restApi, technologies } of printers) {
    const source = readFileSync(`gates/${id}/src/main.cpp`, "utf8");
    assert.ok(source.includes("PrinterNetwork::offerHttpPrint()"), id);
    assert.ok(restApi.includes("X-OpenGate-Key") && restApi.includes(":8080/api/print/raw"), id);
    assert.ok(technologies.some(t => t.description.includes("POST /api/print/raw")), id);
  }
  assert.ok(!getGates().find(g => g.id === "silhouette-cameo").restApi.includes("/api/print/raw"));
});
