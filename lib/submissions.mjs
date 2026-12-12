import { createHash, sign } from "node:crypto";
import sharp from "sharp";
import { z } from "zod";
import { repository } from "./contribution.mjs";
import { coverMetadata } from "./gate-cover.mjs";
import { submissionSchema, submitGate, validateReport } from "./pulls.mjs";
import { RequestError, requireSameOrigin, readBody } from "./studio.mjs";

export function submissionOptions() {
  const enabled =
    process.env.OPENGATE_PUBLIC_SUBMISSIONS === "1" &&
    Boolean(
      process.env.OPENGATE_APP_ID && process.env.OPENGATE_APP_PRIVATE_KEY,
    );
  return {
    enabled,
    autoCover: enabled && Boolean(process.env.OPENAI_API_KEY),
    repository,
  };
}

async function appToken(fetcher) {
  const now = Math.floor(Date.now() / 1000);
  const encode = (obj) =>
    Buffer.from(JSON.stringify(obj)).toString("base64url");
  const payload =
    encode({ alg: "RS256", typ: "JWT" }) +
    "." +
    encode({ iss: process.env.OPENGATE_APP_ID, iat: now - 60, exp: now + 540 });
  const signature = sign(
    "RSA-SHA256",
    Buffer.from(payload),
    process.env.OPENGATE_APP_PRIVATE_KEY.replaceAll("\\n", "\n"),
  ).toString("base64url");
  async function github(path, body) {
    const response = await fetcher("https://api.github.com" + path, {
      method: body ? "POST" : "GET",
      headers: {
        Authorization: "Bearer " + payload + "." + signature,
        Accept: "application/vnd.github+json",
        "Content-Type": "application/json",
      },
      body: body && JSON.stringify(body),
      cache: "no-store",
      redirect: "error",
      signal: AbortSignal.timeout(15000),
    });
    if (!response.ok)
      throw new RequestError(
        503,
        "The OpenGate GitHub App is unavailable. Try again later or use your own GitHub account.",
      );
    return response.json();
  }
  const { id } = await github("/repos/" + repository + "/installation");
  if (!Number.isSafeInteger(id))
    throw new RequestError(503, "Invalid GitHub App installation.");
  const { token } = await github(
    "/app/installations/" + id + "/access_tokens",
    {
      repositories: [repository.split("/")[1]],
      permissions: { contents: "write", pull_requests: "write" },
    },
  );
  if (!token)
    throw new RequestError(503, "The OpenGate GitHub App could not sign in.");
  return token;
}

const publicSchema = submissionSchema.extend({
  confirmed: z.literal(true),
  cover: z
    .strictObject({
      reference: coverMetadata,
      webp: z.string().max(2800000).base64(),
    })
    .optional(),
});

async function checkedCover(cover) {
  try {
    const input = sharp(Buffer.from(cover.webp, "base64"), {
      limitInputPixels: 1024 * 1024,
    });
    const { format, width, height, pages } = await input.metadata();
    if (format !== "webp" || width !== 1024 || height !== 1024 || pages > 1)
      throw Error();
    // Decode the entire image and remove embedded metadata before publication.
    const bytes = await input.webp({ lossless: true }).toBuffer();
    return { reference: cover.reference, bytes };
  } catch {
    throw new RequestError(
      422,
      "Choose a valid, single-frame 1024 × 1024 WebP cover under 2 MB.",
    );
  }
}

// Per-process backstop. Also apply a shared rate limit at the deployment edge.
const counters = new Map();
function limit(request) {
  const now = Date.now();
  for (const [key, entry] of counters)
    if (entry.expires <= now) counters.delete(key);
  const client = process.env.VERCEL ? request.headers.get("x-real-ip") : null;
  for (const [key, count] of [
    ["all", 12],
    ...(client ? [["ip:" + client, 3]] : []),
  ]) {
    const entry = counters.get(key) || { used: 0, expires: now + 3600000 };
    if (entry.used >= count)
      throw new RequestError(
        429,
        "Submission limit reached. Try later or use your own GitHub account.",
      );
    entry.used++;
    counters.set(key, entry);
  }
}
const processing = new Map();

export async function receiveSubmission(request, fetcher = fetch) {
  requireSameOrigin(request);
  const options = submissionOptions();
  if (!options.enabled)
    throw new RequestError(
      503,
      "Direct submissions are not enabled here. Choose the GitHub option instead.",
    );
  if (
    request.headers.get("content-type")?.split(";")[0].trim() !==
    "application/json"
  )
    throw new RequestError(415, "Send a JSON submission.");
  const { confirmed, cover, ...draft } = publicSchema.parse(
    await readBody(request, 3000000),
  );
  validateReport(draft);
  if (
    !/\bvoid\s+setup\s*\(/.test(draft.source) ||
    !/\bvoid\s+loop\s*\(/.test(draft.source)
  )
    throw new RequestError(422, "The Arduino source needs setup() and loop().");
  if (cover && draft.referenceImageUrl)
    throw new RequestError(
      400,
      "Supply either a cover or a product photo URL.",
    );
  if (!cover && !options.autoCover)
    throw new RequestError(
      422,
      "A prepared cover and its product reference are required.",
    );
  const url = cover?.reference.referenceUrl || draft.referenceImageUrl;
  if (url && (new URL(url).username || new URL(url).password))
    throw new RequestError(422, "Remove credentials from the photo URL.");
  const key = createHash("sha256")
    .update(JSON.stringify({ draft, cover }))
    .digest("hex");
  if (processing.has(key)) return processing.get(key);
  limit(request);
  const job = (async () => {
    const image = cover && (await checkedCover(cover));
    const token = await appToken(fetcher);
    return submitGate(draft, fetcher, {
      token,
      repo: repository,
      limitBotPulls: true,
      cover: image,
    });
  })();
  processing.set(key, job);
  try {
    return await job;
  } finally {
    processing.delete(key);
  }
}
