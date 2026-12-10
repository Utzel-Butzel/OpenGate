import { getGates } from "../lib/catalog.mjs";
for (const gate of getGates())
  console.log(
    gate.id,
    gate.version,
    gate.manifest ? "flashable" : "source only",
  );
