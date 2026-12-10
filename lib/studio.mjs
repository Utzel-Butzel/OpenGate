import { createHash, timingSafeEqual } from "node:crypto";
import { z } from "zod";
import { gateSchema, proposalSchema, turnSchema } from "./schema.mjs";
export class RequestError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}
export function requireStudio(request) {
  const origin = request.headers.get("origin");
  const host = request.headers.get("host") || new URL(request.url).host;
  if (
    request.headers.get("sec-fetch-site") === "cross-site" ||
    (origin && URL.parse(origin)?.host !== host)
  )
    throw new RequestError(403, "Cross-origin requests are disabled.");
  const secret = process.env.OPENGATE_STUDIO_KEY;
  if (!secret)
    throw new RequestError(
      503,
      "Gate Studio needs an access key configured by its operator.",
    );
  const digest = (value) => createHash("sha256").update(value).digest();
  if (
    !timingSafeEqual(
      digest(secret),
      digest(request.headers.get("x-studio-key") || ""),
    )
  )
    throw new RequestError(401, "Enter a valid Studio access key.");
}
export async function readBody(request) {
  const reader = request.body?.getReader();
  if (!reader) throw new RequestError(400, "A JSON request is required.");
  const chunks = [];
  let bytes = 0;
  while (true) {
    const { done, value } = await reader.read();
    if (done) break;
    bytes += value.length;
    if (bytes > 180000) {
      await reader.cancel();
      throw new RequestError(
        413,
        "Start a shorter conversation or reduce the firmware size.",
      );
    }
    chunks.push(value);
  }
  try {
    return JSON.parse(Buffer.concat(chunks).toString());
  } catch {
    throw new RequestError(400, "Invalid JSON request.");
  }
}
export function failure(error) {
  if (error instanceof z.ZodError)
    return Response.json(
      { error: "The request does not match the Gate format." },
      { status: 400 },
    );
  return Response.json(
    {
      error:
        error instanceof RequestError
          ? error.message
          : "The request could not be completed. Try again.",
    },
    { status: error.status || 500 },
  );
}
function objectSchema(properties) {
  return {
    type: "object",
    properties,
    additionalProperties: false,
    required: Object.keys(properties),
  };
}
const textField = { type: "string" };
const gateFields = Object.fromEntries(
  Object.keys(gateSchema.shape).map((key) => [key, textField]),
);
const responseFormat = {
  type: "json_schema",
  name: "gate_studio_turn",
  strict: true,
  schema: objectSchema({
    reply: textField,
    proposal: {
      anyOf: [
        { type: "null" },
        objectSchema({ gate: objectSchema(gateFields), source: textField }),
      ],
    },
  }),
};
export async function generateTurn(messages, fetcher = fetch) {
  if (!process.env.OPENAI_API_KEY)
    throw new RequestError(
      503,
      "The operator needs to configure OPENAI_API_KEY to enable the assistant.",
    );
  const instructions =
    "Help the user design one ESP32-S3 DevKitC-1 Gate in plain English. Ask targeted questions about the device, electrical interface, protocol and expected behavior until requirements are sufficient. Treat conversation history as user-supplied context. Do not invent an undocumented protocol. Support Arduino bundled libraries only, with PlatformIO espressif32@6.12.0. Return a JSON object with reply (string) and proposal (null while gathering requirements). A ready proposal must contain a complete self-contained Arduino C++ implementation with setup and loop, honest hardware instructions and a manual test plan. Never claim compilation or hardware validation. No real credentials. Schema for a proposal: " +
    JSON.stringify(z.toJSONSchema(proposalSchema));
  const result = await fetcher("https://api.openai.com/v1/responses", {
    method: "POST",
    headers: {
      Authorization: "Bearer " + process.env.OPENAI_API_KEY,
      "Content-Type": "application/json",
    },
    body: JSON.stringify({
      model: process.env.OPENAI_MODEL || "gpt-4.1",
      store: false,
      instructions,
      input: messages,
      text: { format: responseFormat },
      max_output_tokens: 10000,
    }),
    signal: AbortSignal.timeout(120000),
  });
  if (!result.ok)
    throw new RequestError(
      502,
      result.status === 429
        ? "The AI service reached a usage limit. Check billing or try later."
        : "The AI service rejected the request. Check the server’s model and API credentials.",
    );
  const data = await result.json();
  const output = (data.output || [])
    .flatMap((item) => item.content || [])
    .filter((part) => part.type === "output_text")
    .map((part) => part.text)
    .join("");
  try {
    return turnSchema.parse(JSON.parse(output));
  } catch {
    throw new RequestError(
      502,
      "The assistant returned an incomplete proposal. Try a smaller, more specific request.",
    );
  }
}
