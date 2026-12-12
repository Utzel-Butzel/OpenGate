import test from "node:test";
import assert from "node:assert/strict";
import { readFile, mkdir, writeFile, mkdtemp, rm } from "node:fs/promises";
import { join, resolve } from "node:path";
import { tmpdir } from "node:os";
import { Client } from "@modelcontextprotocol/sdk/client/index.js";
import { StdioClientTransport } from "@modelcontextprotocol/sdk/client/stdio.js";
import { ElicitRequestSchema } from "@modelcontextprotocol/sdk/types.js";
import { unzipSync } from "fflate";
import { parseDraft, platformConfig } from "../lib/draft.mjs";
import { submitGate } from "../lib/pulls.mjs";

const id = "bench-test";
const port = "/dev/ttyTEST";
const gate = {
  id,
  name: "Bench test",
  category: "Diagnostic",
  summary: "Check the serial interface.",
  hardware: "ESP32-S3",
  version: "0.1.0",
  instructions: "Connect via USB UART.",
  testPlan: "Look for the expected event on every press.",
};
const source =
  '#include <Arduino.h>\nvoid setup(){ Serial.begin(115200); }\nvoid loop(){ Serial.println("test ready"); delay(1000); }';

async function session(t, confirmations = true, env = {}) {
  const home = await mkdtemp(join(tmpdir(), "opengate-test-"));
  const bin = join(home, ".platformio/penv/bin");
  await mkdir(bin, { recursive: true });
  await writeFile(
    join(bin, "pio"),
    `#!/bin/sh
case "$1" in
  device) echo '[{"port":"${port}","description":"Fake board"}]';;
  run) test -f src/main.cpp || exit 1
    if grep -q 'COMPILE_ERROR' src/main.cpp; then exit 2; fi
    if [ "$3" = upload ]; then echo "$5" > "$HOME/flash"; fi;;
  *) exit 3;;
esac`,
    { mode: 0o700 },
  );
  await writeFile(join(bin, "python"), '#!/bin/sh\necho "test ready"\n', {
    mode: 0o700,
  });
  const client = new Client(
    { name: "test", version: "1" },
    { capabilities: confirmations ? { elicitation: { form: {} } } : {} },
  );
  const consent = { allowed: false };
  if (confirmations)
    client.setRequestHandler(ElicitRequestSchema, async () =>
      consent.allowed
        ? { action: "accept", content: { approve: true } }
        : { action: "decline" },
    );
  t.after(async () => {
    await client.close();
    await rm(home, { recursive: true, force: true });
  });
  await client.connect(
    new StdioClientTransport({
      command: process.execPath,
      args: [resolve("public/studio/opengate.cjs")],
      cwd: home,
      env: { HOME: home, USERPROFILE: home, ...env },
    }),
  );
  async function call(name, args = { id }, error = false) {
    const res = await client.callTool({ name, arguments: args });
    assert.equal(
      Boolean(res.isError),
      error,
      name + " " + res.content[0].text.slice(0, 250),
    );
    return error ? res.content[0].text : JSON.parse(res.content[0].text);
  }
  return { call, consent, home };
}

test("Claude extension packages the same self-contained server", async () => {
  const zip = unzipSync(await readFile("public/studio/opengate.mcpb"));
  const manifest = JSON.parse(new TextDecoder().decode(zip["manifest.json"]));
  assert.deepEqual(
    Buffer.from(zip[manifest.server.entry_point]),
    await readFile("public/studio/opengate.cjs"),
  );
});

test("plain drafts, invalid files and stale test reports", async () => {
  assert.deepEqual(
    await parseDraft("```json\n" + JSON.stringify({ gate, source }) + "\n```"),
    { gate, source },
  );
  await assert.rejects(parseDraft("not json"), /JSON/);
  await assert.rejects(
    parseDraft(JSON.stringify({ gate: { ...gate, id: "../bad" }, source })),
    /gate.id/,
  );
  await assert.rejects(
    parseDraft(JSON.stringify({ gate, source, platformConfig })),
    /Draft/,
  );
  const stale = {
    gate,
    source,
    report: { stage: "verified", digest: "0".repeat(64) },
  };
  await assert.rejects(parseDraft(JSON.stringify(stale)), /different build/);
  await assert.rejects(submitGate(stale), { status: 400 });
});

test(
  "stdio draft through simulated compile, consent, flash, serial and local handoff",
  { skip: process.platform === "win32" },
  async (t) => {
    const { call, consent, home } = await session(t);
    const docs = await call("get_sdk_docs", {});
    assert.equal(docs.platformConfig, platformConfig);
    const examples = await call("search_gates", { query: "brother" });
    assert.ok((await call("get_gate_source", { id: examples[0].id })).source);
    await call(
      "create_gate",
      { gate: { ...gate, id: examples[0].id }, source },
      true,
    );
    await call("create_gate", { gate, source: source + " // COMPILE_ERROR" });
    await call("compile_gate", { id }, true);
    await call("flash_gate", { id, port }, true);
    await call("create_gate", { gate, source });
    assert.ok((await call("validate_gate")).valid);
    assert.equal((await call("compile_gate")).stage, "compiled");
    assert.equal((await call("list_boards", {}))[0].port, port);
    await call("flash_gate", { id, port: "/dev/ttyOTHER" }, true);
    assert.match(await call("flash_gate", { id, port }, true), /cancelled/);
    await assert.rejects(readFile(join(home, "flash")), { code: "ENOENT" });
    consent.allowed = true;
    await call("flash_gate", { id, port });
    assert.equal((await readFile(join(home, "flash"), "utf8")).trim(), port);
    consent.allowed = false;
    await call("read_serial", { id }, true);
    consent.allowed = true;
    assert.match((await call("read_serial")).serial, /test ready/);
    await call("run_tests", { id, expected: "ready" }, true);
    await call("confirm_hardware", { id }, true);
    assert.equal(
      (await call("run_tests", { id, expected: "test ready" })).stage,
      "tested",
    );
    consent.allowed = false;
    await call("confirm_hardware", { id }, true);
    consent.allowed = true;
    await call("confirm_hardware");
    const out = await call("submit_gate");
    assert.equal(out.published, false);
    const json = await readFile(out.file, "utf8");
    assert.equal((await parseDraft(json)).report.stage, "verified");
    assert.equal(
      await readFile(join(out.project, "platformio.ini"), "utf8"),
      platformConfig,
    );
    await assert.rejects(
      parseDraft(json.replace("delay(1000)", "delay(100)")),
      /different build/,
    );
    await call("create_gate", { gate, source });
    await call("read_serial", { id }, true);
    assert.equal((await call("export_gate")).stage, "generated");
  },
);

test(
  "no hardware writes without client confirmation support",
  { skip: process.platform === "win32" },
  async (t) => {
    const { call } = await session(t, false);
    await call("create_gate", { gate, source });
    await call("compile_gate");
    assert.match(
      await call("flash_gate", { id, port }, true),
      /cannot confirm/,
    );
  },
);

test("the assistant offers a PR, prepares local files and waits for explicit approval", async (t) => {
  const { call } = await session(t);
  await call("create_gate", { gate, source });
  const exported = await call("export_gate");
  assert.match(exported.next, /review and possible publication/);
  assert.match(exported.next, /optional public credit/);
  await call("publish_gate", { id }, true);
  const kit = await call("submit_gate");
  assert.equal(kit.published, false);
  assert.match(
    await readFile(join(kit.directory, "PULL_REQUEST.md"), "utf8"),
    /no test report/,
  );
  assert.match(
    await readFile(join(kit.directory, "CONTRIBUTE.md"), "utf8"),
    /Retouch the supplied/,
  );
  assert.match(await call("publish_gate", { id }, true), /cover.webp/);
  const cover = await readFile("public/images/gates/brother-ql500-v2.webp");
  await writeFile(join(kit.images, "cover.webp"), cover);
  const reference = join(kit.images, "reference.json");
  await writeFile(
    reference,
    JSON.stringify({
      product: "Example",
      referenceUrl: "https://example.org/photo.jpg",
    }),
  );
  assert.match(await call("publish_gate", { id }, true), /cancelled/);
  await writeFile(
    join(kit.directory, "gates", id, "src", "main.cpp"),
    "edited",
  );
  assert.match(await call("publish_gate", { id }, true), /Gate changed/);
  await call("create_gate", { gate, source });
  await call("publish_gate", { id }, true);
});

test("approved PR uses only the contributor fork for Git writes and opens a draft upstream", async (t) => {
  const { publishKit } = await import("../mcp/github.mjs");
  const { call } = await session(t);
  await call("create_gate", { gate, source });
  const kit = await call("submit_gate");
  await writeFile(
    join(kit.images, "cover.webp"),
    await readFile("public/images/gates/brother-ql500-v2.webp"),
  );
  await writeFile(
    join(kit.images, "reference.json"),
    JSON.stringify({
      product: "Example",
      referenceUrl: "https://example.org/photo.jpg",
    }),
  );
  let approved = false,
    forked = false,
    published = false;
  const url = "https://github.com/Utzel-Butzel/OpenGate/pull/42";
  const api = async (path, body) => {
    assert.ok(approved);
    if (path === "user") return { login: "reader" };
    const upstream = "repos/Utzel-Butzel/OpenGate";
    const fork = "repos/reader/OpenGate";
    if (path === upstream) return { default_branch: "main" };
    if (path.startsWith(upstream + "/pulls?"))
      return published ? [{ html_url: url }] : [];
    if (path === upstream + "/git/ref/heads/main")
      return { object: { sha: "main" } };
    if (path.startsWith(upstream + "/contents/")) return { status: 404 };
    if (path === fork)
      return forked
        ? { parent: { full_name: "Utzel-Butzel/OpenGate" } }
        : { status: 404 };
    if (path === upstream + "/forks") {
      forked = true;
      return {};
    }
    if (path.startsWith(fork + "/git/ref/heads/")) return { status: 404 };
    if (path === upstream + "/git/commits/main")
      return { tree: { sha: "base" } };
    if (path === fork + "/git/blobs") return { sha: "cover" };
    if (path === fork + "/git/trees") {
      assert.equal(body.tree.length, 5);
      assert.ok(
        body.tree.every(
          (file) =>
            file.path.startsWith("gates/bench-test/") ||
            file.path.startsWith("public/images/gates/bench-test/"),
        ),
      );
      return { sha: "tree" };
    }
    if (path === fork + "/git/commits") return { sha: "commit" };
    if (path === fork + "/git/refs") return {};
    if (path === upstream + "/pulls") {
      assert.equal(body.draft, true);
      assert.match(body.head, /^reader:codex\/gate-bench-test-/);
      assert.equal(body.base, "main");
      published = true;
      return { html_url: url };
    }
    assert.fail(path);
  };
  const submit = () =>
    publishKit(
      { directory: kit.directory, draft: { gate, source } },
      async () => {
        approved = true;
      },
      undefined,
      api,
    );
  assert.deepEqual(await submit(), { url });
  assert.equal(published, true);
  assert.deepEqual(await submit(), { url });
});

test("MCP direct sharing sends data only after confirmation and preserves the chosen credit", async (t) => {
  const { createServer } = await import("node:http");
  const posts = [];
  const server = createServer(async (req, res) => {
    res.setHeader("Content-Type", "application/json");
    if (req.method === "GET")
      return res.end(
        JSON.stringify({
          enabled: true,
          autoCover: true,
          repository: "Utzel-Butzel/OpenGate",
        }),
      );
    let raw = "";
    for await (const part of req) raw += part;
    posts.push(JSON.parse(raw));
    res.end(
      JSON.stringify({
        url: "https://github.com/Utzel-Butzel/OpenGate/pull/42",
      }),
    );
  });
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  t.after(() => server.close());
  const { call, consent } = await session(t, true, {
    OPENGATE_STUDIO_URL: "http://127.0.0.1:" + server.address().port,
  });
  await call("create_gate", { gate, source });
  assert.equal((await call("submission_options", {})).enabled, true);
  await call("submit_to_opengate", { id }, true);
  assert.equal(posts.length, 0);
  consent.allowed = true;
  const result = await call("submit_to_opengate", { id, credit: "Jürgen" });
  assert.equal(result.published, true);
  assert.equal(result.pullNumber, 42);
  assert.deepEqual(posts, [
    { gate, source, credit: "Jürgen", confirmed: true },
  ]);
  const kit = await call("submit_gate", { id, credit: "Jürgen" });
  assert.match(kit.body, /Jürgen/);
  assert.deepEqual(
    JSON.parse(
      await readFile(join(kit.directory, "gates", id, "contributor.json")),
    ),
    { name: "Jürgen" },
  );
});
