import fs from "node:fs";
import { createHash } from "node:crypto";
import { buildInput, reportSchema, platformConfig } from "./draft.mjs";
import path from "node:path";
import { gateSchema, creditSchema } from "./schema.mjs";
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
      const esphome = fs.existsSync(path.join(folder, "esphome.yaml"));
      const sourceFiles = esphome
        ? ["esphome.yaml", "requirements.txt"]
        : ["src/main.cpp", "platformio.ini"];
      for (const file of sourceFiles)
        fs.accessSync(path.join(folder, file));
      const contributorFile = path.join(folder, "contributor.json");
      const credit = fs.existsSync(contributorFile)
        ? creditSchema.parse(JSON.parse(fs.readFileSync(contributorFile, "utf8")).name)
        : undefined;
      const reportFile = path.join(folder, "test-report.json");
      let contributorStage;
      if (fs.existsSync(reportFile) && !esphome &&
          fs.readFileSync(path.join(folder, "platformio.ini"), "utf8") === platformConfig) {
        const report = reportSchema.parse(JSON.parse(fs.readFileSync(reportFile, "utf8")));
        const source = fs.readFileSync(path.join(folder, "src/main.cpp"), "utf8");
        if (report.digest === createHash("sha256").update(buildInput({ gate, source })).digest("hex"))
          contributorStage = report.stage;
      }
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
      return { ...gate, credit, contributorStage, devices, manifest, sourceArchive, cover, esphome };
    })
    .sort((a, b) => a.name.localeCompare(b.name));
}
