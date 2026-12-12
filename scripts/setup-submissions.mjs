import { createServer } from "node:http";
import { randomBytes, createPrivateKey } from "node:crypto";
import { existsSync } from "node:fs";
import { writeFile } from "node:fs/promises";
import { repository } from "../lib/contribution.mjs";

const state = randomBytes(32).toString("hex");
const start = "/" + randomBytes(16).toString("hex");
const filename = existsSync(".env.local")
  ? ".env.opengate-app.local"
  : ".env.local";
if (existsSync(filename))
  throw Error(
    "A local App configuration already exists. Review it before registering another App.",
  );
let origin;
let converting = false;
const server = createServer(async (req, res) => {
  res.setHeader("Content-Type", "text/html; charset=utf-8");
  res.setHeader("Cache-Control", "no-store");
  res.setHeader("Referrer-Policy", "no-referrer");
  res.setHeader(
    "Content-Security-Policy",
    "default-src 'none'; frame-ancestors 'none'; form-action https://github.com",
  );
  function reply(status, text) {
    res.writeHead(status);
    res.end(
      "<!doctype html><title>OpenGate setup</title><h1>OpenGate submissions</h1>" +
        text,
    );
  }
  if (req.method !== "GET" || "http://" + req.headers.host !== origin)
    return reply(403, "Invalid request.");
  const url = new URL(req.url, origin);
  if (url.pathname === start) {
    const manifest = {
      name: "OpenGate submissions " + state.slice(0, 6),
      url: "https://github.com/" + repository,
      redirect_url: origin + "/registered",
      public: false,
      // GitHub validates the webhook URL even when delivery is disabled.
      hook_attributes: {
        active: false,
        url: "https://opengate.polyxo.de/api/github/webhook",
      },
      default_permissions: { contents: "write", pull_requests: "write" },
    };
    return reply(
      200,
      `<p>Sign in as the owner of ${repository}. Register a private GitHub App to open draft PRs.</p>
    <p>GitHub will ask you to approve access to repository contents and pull requests. Install the App only on OpenGate.</p>
    <p>The App ID and private key will be saved locally in <code>${filename}</code>. No deployment or repository changes are made here.</p>
    <form method="post" action="https://github.com/settings/apps/new?state=${state}">
    <input type="hidden" name="manifest" value='${JSON.stringify(manifest)}'>
    <button>Continue to GitHub</button></form>`,
    );
  }
  if (
    url.pathname !== "/registered" ||
    url.searchParams.get("state") !== state ||
    converting
  )
    return reply(403, "Invalid or expired setup link.");
  const code = url.searchParams.get("code");
  if (!code || !/^[a-zA-Z0-9_-]+$/.test(code))
    return reply(400, "GitHub registration was not completed.");
  converting = true;
  try {
    const response = await fetch(
      "https://api.github.com/app-manifests/" + code + "/conversions",
      {
        method: "POST",
        headers: { Accept: "application/vnd.github+json" },
        redirect: "error",
        signal: AbortSignal.timeout(20000),
      },
    );
    if (!response.ok) throw Error();
    const app = await response.json();
    if (!Number.isSafeInteger(app.id) || !/^[a-z0-9-]+$/.test(app.slug))
      throw Error();
    const pem = createPrivateKey(app.pem).export({
      format: "pem",
      type: "pkcs8",
    });
    await writeFile(
      filename,
      `OPENGATE_APP_ID=${app.id}\nOPENGATE_APP_PRIVATE_KEY="${pem.replaceAll(
        "\n",
        "\\n",
      )}"\nOPENGATE_PUBLIC_SUBMISSIONS=1\n`,
      { mode: 0o600, flag: "wx" },
    );
    reply(
      200,
      `<p>Saved the private configuration in <code>${filename}</code>. Do not commit it or share it in chat.</p>
    <p><a href="https://github.com/apps/${app.slug}/installations/new">Install the App on OpenGate only</a></p>
    <p>Use the three saved variables in the server environment. For production, configure rate limiting before enabling public submissions. Restart or redeploy to apply changes.</p>`,
    );
    server.close();
  } catch {
    reply(
      500,
      "Registration could not be completed. Check your GitHub Apps before retrying. No existing environment file was overwritten.",
    );
    converting = false;
  }
});
server.listen(0, "127.0.0.1", () => {
  origin = "http://127.0.0.1:" + server.address().port;
  console.log(
    "Open this local setup page within 30 minutes\n" + origin + start,
  );
});
setTimeout(() => server.close(), 1800000).unref();
