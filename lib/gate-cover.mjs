import { readFile } from "node:fs/promises";
import { z } from "zod";
import { RequestError } from "./studio.mjs";

export const photoUrl = z.url({ protocol: /^https$/ }).max(4000);
export const coverMetadata = z.strictObject({
  product: z.string().trim().min(2).max(240),
  referenceUrl: photoUrl,
});

export function coverImagePath(id) {
  return `public/images/gates/${id}/cover.webp`;
}

export async function sharedCoverPrompt() {
  const guide = await readFile("design/gate-cover-prompts.md", "utf8");
  const prompt = guide.split("## Shared prompt\n")[1]?.split("\n## ")[0].trim();
  if (!prompt?.includes("{{name}}")) throw new Error("Missing shared Gate cover prompt");
  return prompt;
}

async function findPhoto(gate, fetcher, headers) {
  const response = await fetcher("https://api.openai.com/v1/responses", {
    method: "POST",
    headers,
    body: JSON.stringify({
      model: process.env.OPENAI_MODEL || "gpt-4.1",
      tools: [{ type: "web_search" }],
      tool_choice: "required",
      store: false,
      instructions: "Find a real catalog photograph of the physical product this Gate connects to. Prefer an exact-model manufacturer photograph. For an explicitly generic peripheral choose a representative real product and identify it as an example. For a base firmware use the supported board. Return a direct public HTTPS image URL from a search result or page you inspected. Never construct or guess a URL. If the device is ambiguous or you cannot verify a matching image, return null for referenceUrl.",
      input: JSON.stringify({ name: gate.name, hardware: gate.hardware, purpose: gate.summary }),
      text: { format: { type: "json_schema", name: "product_photo", strict: true, schema: {
        type: "object", additionalProperties: false, required: ["product", "referenceUrl"],
        properties: { product: { type: "string" }, referenceUrl: { type: ["string", "null"] } },
      } } },
    }),
    signal: AbortSignal.timeout(60000),
  });
  if (!response.ok) throw new RequestError(502, "Product photo search failed. Enter a direct product photo URL or retry.");
  const data = await response.json();
  const output = (data.output || []).flatMap(item => item.content || [])
    .filter(part => part.type === "output_text").map(part => part.text).join("");
  try {
    return coverMetadata.parse(JSON.parse(output));
  } catch {
    throw new RequestError(422, "A matching product photo could not be found. Enter a direct HTTPS product photo URL and try again.");
  }
}

export async function makeGateCover(gate, referenceUrl, fetcher = fetch) {
  if (!process.env.OPENAI_API_KEY) throw new RequestError(503, "Configure OPENAI_API_KEY to create the Gate cover.");
  const headers = { Authorization: "Bearer " + process.env.OPENAI_API_KEY, "Content-Type": "application/json" };
  const reference = referenceUrl
    ? coverMetadata.parse({ product: gate.name, referenceUrl })
    : await findPhoto(gate, fetcher, headers);
  const prompt = await sharedCoverPrompt();
  const response = await fetcher("https://api.openai.com/v1/images/edits", {
    method: "POST",
    headers,
    body: JSON.stringify({
      model: "gpt-image-2", images: [{ image_url: reference.referenceUrl }],
      prompt: prompt.replaceAll("{{name}}", () => reference.product),
      size: "1024x1024", background: "opaque", output_format: "webp", quality: "high",
    }),
    signal: AbortSignal.timeout(240000),
  });
  if (!response.ok) throw new RequestError(502, "Cover generation failed. Check image model access and the product photo URL, then retry.");
  const result = await response.json();
  const encoded = result.data?.[0]?.b64_json;
  const bytes = typeof encoded === "string" ? Buffer.from(encoded, "base64") : Buffer.alloc(0);
  if (bytes.toString("ascii", 0, 4) !== "RIFF" || bytes.toString("ascii", 8, 12) !== "WEBP")
    throw new RequestError(502, "The image service returned an invalid WebP. Retry cover generation.");
  return { reference, bytes };
}
