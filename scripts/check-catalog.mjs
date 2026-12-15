import { getGates } from "../lib/catalog.mjs";
import { accessSync, readFileSync } from "node:fs";
for (const gate of getGates()) {
  const source = readFileSync(`gates/${gate.id}/${gate.esphome ? "esphome.yaml" : "src/main.cpp"}`, "utf8");
  const servesPage = gate.esphome
    ? /^(web_server|captive_portal):/m.test(source)
    : /text\/html|(?:OpenGateBase|PrinterNetwork|PrinterTextForm|SensorPage)::begin\(|\bWiFiManager\b/.test(source);
  if ((servesPage || gate.technologies.some(t => t.label === "Web app" || t.label === "REST API")) && !gate.restApi)
    throw Error(`${gate.id} needs a local REST API. Document the endpoints in gate.json under restApi.`);
  for (const { file } of gate.examples ?? []) accessSync("public/examples/" + file);
  if (!gate.cover) throw Error(`Missing product cover for ${gate.id}. Run npm run cover -- ${gate.id}`);
  console.log(
    gate.id,
    gate.version,
    gate.manifest ? "flashable" : "source only",
  );
}
