import fs from "node:fs/promises";
import path from "node:path";
import { gateSchema } from "../lib/schema.mjs";
import { getGates } from "../lib/catalog.mjs";
import { makeGateCover, coverImagePath } from "../lib/gate-cover.mjs";

async function run() {
  const [, , id, photo] = process.argv;
  if (!gateSchema.shape.id.safeParse(id).success || process.argv.length > 4)
    throw Error("Usage: npm run cover -- <gate-id> [https://direct-product-photo]");
  const gate = getGates().find(item => item.id === id);
  if (!gate) throw Error(`Unknown Gate: ${id}`);
  if (gate.cover) {
    console.log(`Existing cover: ${gate.cover.src}`);
    return;
  }
  const image = coverImagePath(id);
  const target = path.dirname(image);
  await fs.mkdir(path.dirname(target), { recursive: true });
  const { reference, bytes } = await makeGateCover(gate, photo);
  const staging = await fs.mkdtemp(target + ".tmp-");
  try {
    await fs.writeFile(path.join(staging, "cover.webp"), bytes);
    await fs.writeFile(path.join(staging, "reference.json"), JSON.stringify(reference, null, 2) + "\n");
    await fs.rename(staging, target);
  } finally {
    await fs.rm(staging, { recursive: true, force: true });
  }
  console.log(`Created ${image} from ${reference.referenceUrl}`);
}
run().catch(error => { console.error(error.message); process.exitCode = 1; });
