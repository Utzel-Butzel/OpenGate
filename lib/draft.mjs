import { z } from "zod";
import { gateSchema, proposalSchema } from "./schema.mjs";

export const platformConfig =
  "[env:opengate-s3]\nplatform = espressif32@6.12.0\nboard = esp32-s3-devkitc-1\nframework = arduino\nmonitor_speed = 115200\n";

export const stages = {
  generated: "Generated",
  compiled: "Compiled",
  tested: "Device tested",
  verified: "Hardware verified by author",
};
export const reportSchema = z.strictObject({
  stage: z.enum(["compiled", "tested", "verified"]),
  digest: z.string().regex(/^[a-f0-9]{64}$/),
});
export const draftSchema = proposalSchema.extend({
  report: reportSchema.optional(),
});

// The digest detects a stale report after an edit. It is not a signature.
export function buildInput({ gate, source }) {
  return JSON.stringify([
    gateSchema.strip().parse(gate),
    platformConfig,
    source.trim(),
  ]);
}

export async function parseDraft(text) {
  let json;
  try {
    json = JSON.parse(
      text
        .trim()
        .replace(/^```(?:json)?\s*/i, "")
        .replace(/\s*```$/, ""),
    );
  } catch {
    throw Error("Paste one complete JSON object or choose a Gate JSON file.");
  }
  const parsed = draftSchema.safeParse(json);
  if (!parsed.success) {
    const issue = parsed.error.issues[0];
    throw Error((issue.path.join(".") || "Draft") + " — " + issue.message);
  }
  const draft = parsed.data;
  if (draft.report) {
    const bytes = new TextEncoder().encode(buildInput(draft));
    const hash = await crypto.subtle.digest("SHA-256", bytes);
    const digest = Array.from(new Uint8Array(hash), (b) =>
      b.toString(16).padStart(2, "0"),
    ).join("");
    if (digest !== draft.report.digest)
      throw Error(
        "This test report belongs to a different build. Re-export the Gate or remove its report.",
      );
  }
  return draft;
}
