import { createHash, timingSafeEqual } from "node:crypto";
import { z } from "zod";
export class RequestError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}
export function requireSameOrigin(request) {
  const origin = request.headers.get("origin");
  const host = request.headers.get("host") || new URL(request.url).host;
  if (
    request.headers.get("sec-fetch-site") === "cross-site" ||
    (origin && URL.parse(origin)?.host !== host)
  )
    throw new RequestError(403, "Cross-origin requests are disabled.");
}
export function requireStudio(request) {
  requireSameOrigin(request);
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
export async function readBody(request, limit = 180000) {
  const reader = request.body?.getReader();
  if (!reader) throw new RequestError(400, "A JSON request is required.");
  const chunks = [];
  let bytes = 0;
  while (true) {
    const { done, value } = await reader.read();
    if (done) break;
    bytes += value.length;
    if (bytes > limit) {
      await reader.cancel();
      throw new RequestError(413, "Reduce the size of the Gate submission.");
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
