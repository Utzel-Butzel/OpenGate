import { build } from "esbuild";
import { strToU8, zipSync } from "fflate";
import { mkdir, readFile, writeFile } from "node:fs/promises";
import { sharedCoverPrompt } from "../lib/gate-cover.mjs";
import { getGates } from "../lib/catalog.mjs";

const output = "public/studio";
await mkdir(output, { recursive: true });
const skill = await readFile("mcp/SKILL.md", "utf8");
const catalog = await Promise.all(
  getGates().map(
    async ({ id, name, category, summary, hardware, devices, sources, restApi }) => {
      const base = "gates/" + id + "/";
      const source = await readFile(base + "src/main.cpp", "utf8").catch(
        (error) => {
          if (error.code !== "ENOENT") throw error;
          return readFile(base + "esphome.yaml", "utf8");
        },
      );
      return {
        id,
        name,
        category,
        summary,
        hardware,
        restApi,
        models: devices?.map((d) => d.name),
        sources,
        source,
      };
    },
  ),
);

const result = await build({
  entryPoints: ["mcp/server.mjs"],
  bundle: true,
  platform: "node",
  format: "cjs",
  target: "node22",
  write: false,
  minify: true,
  define: {
    OPENGATE_CATALOG: JSON.stringify(catalog),
    OPENGATE_COVER_PROMPT: JSON.stringify(await sharedCoverPrompt()),
    OPENGATE_SKILL: JSON.stringify(skill),
  },
});
const server = result.outputFiles[0].contents;
const manifest = {
  manifest_version: "0.3",
  name: "opengate",
  display_name: "OpenGate",
  version: "0.3.0",
  description: "Build and test ESP32-S3 Gates locally with PlatformIO.",
  author: { name: "OpenGate" },
  server: {
    type: "node",
    entry_point: "server/opengate.cjs",
    mcp_config: { command: "node", args: ["${__dirname}/server/opengate.cjs"] },
  },
};
await writeFile(output + "/opengate.cjs", server);
await writeFile(
  output + "/opengate.mcpb",
  zipSync({
    "manifest.json": strToU8(JSON.stringify(manifest)),
    "server/opengate.cjs": server,
  }),
);
await writeFile(output + "/SKILL.md", skill);
