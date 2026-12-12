import { test } from "node:test";
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { mkdtemp, writeFile, readFile, stat, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { createInterface } from "node:readline";

test("registration checks state and stores the App key locally without overwriting existing settings", { timeout: 10000 }, async (t) => {
  const cwd = await mkdtemp(join(tmpdir(), "opengate-registration-"));
  await writeFile(join(cwd, ".env.local"), "EXISTING=1\n");
  await writeFile(join(cwd, "mock.mjs"), `
    import { generateKeyPairSync } from "node:crypto";
    globalThis.fetch = async (url, options) => {
      if (url !== "https://api.github.com/app-manifests/offline/conversions" || options.method !== "POST") throw Error();
      const { privateKey } = generateKeyPairSync("rsa", { modulusLength: 2048 });
      return Response.json({ id: 123, slug: "test-app", pem: privateKey.export({ type: "pkcs8", format: "pem" }) });
    };`);
  const script = fileURLToPath(new URL("../scripts/setup-submissions.mjs", import.meta.url));
  const child = spawn(process.execPath, ["--import", "./mock.mjs", script], {
    cwd,
    stdio: ["ignore", "pipe", "inherit"],
  });
  t.after(async () => {
    child.kill();
    await rm(cwd, { force: true, recursive: true });
  });
  const lines = createInterface({ input: child.stdout })[Symbol.asyncIterator]();
  await lines.next();
  const start = (await lines.next()).value;
  const html = await (await fetch(start)).text();
  const manifest = JSON.parse(html.match(/name="manifest" value='([^']+)'/)[1]);
  assert.equal(manifest.url, "https://github.com/Utzel-Butzel/OpenGate");
  assert.equal(manifest.hook_attributes.active, false);
  assert.equal(new URL(manifest.hook_attributes.url).origin, "https://opengate.polyxo.de");
  assert.equal(manifest.public, false);
  assert.deepEqual(manifest.default_permissions, { contents: "write", pull_requests: "write" });
  const callback = new URL(manifest.redirect_url);
  assert.equal(callback.origin, new URL(start).origin);
  callback.searchParams.set("code", "offline");
  assert.equal((await fetch(callback)).status, 403);
  callback.searchParams.set("state", html.match(/new\?state=([a-f0-9]+)/)[1]);
  const result = await fetch(callback);
  assert.equal(result.status, 200);
  const success = await result.text();
  assert.match(success, /github.com\/apps\/test-app\/installations\/new/);
  assert.doesNotMatch(success, /PRIVATE KEY/);
  assert.equal(await readFile(join(cwd, ".env.local"), "utf8"), "EXISTING=1\n");
  const file = join(cwd, ".env.opengate-app.local");
  if (process.platform !== "win32") assert.equal((await stat(file)).mode & 0o777, 0o600);
  const env = await readFile(file, "utf8");
  assert.match(env, /OPENGATE_APP_ID=123\nOPENGATE_APP_PRIVATE_KEY="-----BEGIN PRIVATE KEY-----/);
  assert.match(env, /OPENGATE_PUBLIC_SUBMISSIONS=1/);
});
