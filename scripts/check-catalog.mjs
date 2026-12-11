import { getGates } from "../lib/catalog.mjs";
import { accessSync } from "node:fs";
for (const gate of getGates()) {
  for (const { file } of gate.examples ?? []) accessSync("public/examples/" + file);
  if (!gate.cover) throw Error(`Missing product cover for ${gate.id}. Run npm run cover -- ${gate.id}`);
  console.log(
    gate.id,
    gate.version,
    gate.manifest ? "flashable" : "source only",
  );
}
