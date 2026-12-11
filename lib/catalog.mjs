import fs from "node:fs";
import path from "node:path";
import { gateSchema } from "./schema.mjs";
import { z } from "zod";
import { coverImagePath, coverMetadata } from "./gate-cover.mjs";
const catalogGateSchema = gateSchema.extend({
  devices: z.array(z.union([
    z.string().trim().min(1),
    z.strictObject({ name: z.string().trim().min(1), cover: gateSchema.shape.id }),
  ])).min(1).optional(),
  improv: z.boolean().optional(),
  examples: z.array(z.strictObject({
    label: z.string().trim().min(1),
    file: z.string().regex(/^[a-z0-9][a-z0-9-]*\.[a-z0-9]+$/),
  })).min(1).optional(),
  sources: z.array(z.strictObject({
    label: z.string().trim().min(1),
    url: z.url({ protocol: /^https$/ }),
  })).min(1).optional(),
});
function readCover(image, metadata) {
  const { product, referenceUrl } = coverMetadata.parse(JSON.parse(fs.readFileSync(metadata, "utf8")));
  fs.accessSync(image);
  return { src: image.slice("public".length), product, referenceUrl };
}
export function getGates() {
  return fs
    .readdirSync("gates", { withFileTypes: true })
    .filter((entry) => entry.isDirectory())
    .map(({ name }) => {
      const folder = path.join("gates", name);
      const gate = catalogGateSchema.parse(
        JSON.parse(fs.readFileSync(path.join(folder, "gate.json"), "utf8")),
      );
      if (gate.id !== name) throw Error("Gate folder and id differ: " + name);
      const sourceFiles = fs.existsSync(path.join(folder, "esphome.yaml"))
        ? ["esphome.yaml", "requirements.txt"]
        : ["src/main.cpp", "platformio.ini"];
      for (const file of sourceFiles)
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
      const localSource = base + "/source.zip";
      const sourceArchive = fs.existsSync("public" + localSource) ? localSource : null;
      const infoPath = path.join(path.dirname(coverImagePath(name)), "reference.json");
      let cover = null;
      if (fs.existsSync(infoPath)) {
        const image = [coverImagePath(name), `public/images/gates/${name}-v2.webp`]
          .find(file => fs.existsSync(file));
        if (image) cover = readCover(image, infoPath);
      }
      const devices = gate.devices?.map(device => {
        if (typeof device === "string") return { name: device, cover };
        const image = coverImagePath(`${name}/${device.cover}`);
        return { name: device.name, cover: readCover(image, path.join(path.dirname(image), "reference.json")) };
      });
      return { ...gate, devices, manifest, sourceArchive, cover };
    })
    .sort((a, b) => a.name.localeCompare(b.name));
}
