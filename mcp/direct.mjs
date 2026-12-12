import { pullNumber, repository } from "../lib/contribution.mjs";

export function endpoint() {
  const url = new URL(
    "/api/submissions",
    process.env.OPENGATE_STUDIO_URL || "https://opengate.polyxo.de",
  );
  if (
    url.username ||
    url.password ||
    (url.protocol !== "https:" &&
      !(
        url.protocol === "http:" &&
        ["localhost", "127.0.0.1", "[::1]"].includes(url.hostname)
      ))
  )
    throw Error(
      "Set OPENGATE_STUDIO_URL to HTTPS or a local development server.",
    );
  return url;
}

export async function directRequest(draft, signal) {
  const response = await fetch(endpoint(), {
    method: draft ? "POST" : "GET",
    headers: { "Content-Type": "application/json" },
    body: draft && JSON.stringify({ ...draft, confirmed: true }),
    redirect: "error",
    signal: AbortSignal.any([
      signal,
      AbortSignal.timeout(draft ? 360000 : 15000),
    ]),
  });
  const result = await response.json().catch(() => ({}));
  if (!response.ok)
    throw Error(
      result.error ||
        "OpenGate submission service unavailable. Keep the export and use Gate Studio or your GitHub account.",
    );
  if (!draft) {
    if (result.repository !== repository)
      throw Error("Check the OpenGate service configuration.");
    return {
      enabled: result.enabled === true,
      autoCover: result.autoCover === true,
      repository,
    };
  }
  const number = pullNumber(result.url);
  if (!number)
    throw Error(
      "OpenGate did not return a valid pull request. Check GitHub before retrying.",
    );
  return { published: true, url: result.url, pullNumber: number };
}
