import fs from "node:fs";
import path from "node:path";
import { gateSchema } from "./schema.mjs";
export function getGates() {
  return fs
    .readdirSync("gates", { withFileTypes: true })
    .filter((entry) => entry.isDirectory())
    .map(({ name }) => {
      const folder = path.join("gates", name);
      const gate = gateSchema.parse(
        JSON.parse(fs.readFileSync(path.join(folder, "gate.json"), "utf8")),
      );
      if (gate.id !== name) throw Error("Gate folder and id differ: " + name);
      for (const file of ["src/main.cpp", "platformio.ini"])
        fs.accessSync(path.join(folder, file));
      const base = "/firmware/" + gate.id + "/" + gate.version;
      const manifest = fs.existsSync("public" + base + "/manifest.json")
        ? base + "/manifest.json"
        : null;
      if (manifest) {
        const data = JSON.parse(fs.readFileSync("public" + manifest, "utf8"));
        if (
          data.version !== gate.version ||
          data.builds?.[0]?.chipFamily !== "ESP32-S3"
        )
          throw Error("Invalid manifest: " + name);
        for (const part of data.builds[0].parts)
          fs.accessSync(path.join("public" + base, part.path));
      }
      return { ...gate, manifest };
    })
    .sort((a, b) => a.name.localeCompare(b.name));
}
