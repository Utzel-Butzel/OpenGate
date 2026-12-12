import { test } from "node:test";
import assert from "node:assert/strict";
import { generateKeyPairSync, verify } from "node:crypto";
import { readFile } from "node:fs/promises";
import { receiveSubmission, submissionOptions } from "../lib/submissions.mjs";
import { pullNumber, repository } from "../lib/contribution.mjs";
import { gateSchema } from "../lib/schema.mjs";
import { failure } from "../lib/studio.mjs";

const { privateKey, publicKey } = generateKeyPairSync("rsa", {
  modulusLength: 2048,
});
const draft = {
  gate: gateSchema
    .strip()
    .parse(JSON.parse(await readFile("gates/brother-ql500/gate.json"))),
  source:
    "#include <Arduino.h>\nvoid setup(){ Serial.begin(115200); }\nvoid loop(){ delay(10); }",
  confirmed: true,
};
draft.gate.id = "submission-test";
const cover = {
  reference: {
    product: "Sample printer",
    referenceUrl: "https://example.org/product.jpg",
  },
  webp: (await readFile("public/images/gates/brother-ql500-v2.webp")).toString(
    "base64",
  ),
};
const request = (data, headers = {}) =>
  new Request("https://opengate.polyxo.de/api/submissions", {
    method: "POST",
    headers: { "Content-Type": "application/json", ...headers },
    body: JSON.stringify(data),
  });
process.env.OPENGATE_APP_ID = "123";
process.env.OPENGATE_APP_PRIVATE_KEY = privateKey
  .export({ format: "pem", type: "pkcs8" })
  .toString()
  .replaceAll("\n", "\\n");
process.env.GITHUB_TOKEN = "never-use-this";
delete process.env.OPENAI_API_KEY;

test("direct publishing is opt-in and rejects malformed or unconfirmed payloads before GitHub", async () => {
  delete process.env.OPENGATE_PUBLIC_SUBMISSIONS;
  assert.equal(submissionOptions().enabled, false);
  const post = async (req) =>
    receiveSubmission(req, () =>
      assert.fail("Unexpected external request"),
    ).catch((e) => failure(e).status);
  assert.equal(await post(request(draft)), 503);
  process.env.OPENGATE_PUBLIC_SUBMISSIONS = "1";
  assert.deepEqual(submissionOptions(), {
    enabled: true,
    autoCover: false,
    repository,
  });
  assert.equal(
    await post(request(draft, { origin: "https://other.example" })),
    403,
  );
  assert.equal(await post(request({ ...draft, confirmed: false })), 400);
  assert.equal(await post(request({ ...draft, credit: "@other" })), 400);
  assert.equal(await post(request({ ...draft, repo: "other/repo" })), 400);
  assert.equal(
    await post(
      request({
        ...draft,
        report: { stage: "verified", digest: "0".repeat(64) },
      }),
    ),
    400,
  );
  assert.equal(await post(request(draft)), 422);
  assert.equal(
    await post(request({ ...draft, cover: { ...cover, webp: "YWJjZA==" } })),
    422,
  );
});
test("receipt numbers only come from OpenGate PR links", () => {
  const prefix = "https://github.com/" + repository + "/pull/";
  assert.equal(pullNumber(prefix + "42"), 42);
  for (const url of [null, prefix + "0", prefix + "../issues/42", "https://github.com/other/repo/pull/42"])
    assert.equal(pullNumber(url), null);
});
test("App JWT and scoped token produce one draft with credit and a matching cover", async () => {
  process.env.OPENGATE_PUBLIC_SUBMISSIONS = "1";
  let atCapacity = true;
  let commits = 0,
    auths = 0;
  const api = async (url, { headers, body }) => {
    const route = new URL(url).pathname;
    const data = body && JSON.parse(body);
    if (route.endsWith("/installation") || route.endsWith("/access_tokens")) {
      const [header, payload, sig] = headers.Authorization.slice(7).split(".");
      assert.ok(
        verify(
          "RSA-SHA256",
          Buffer.from(header + "." + payload),
          publicKey,
          Buffer.from(sig, "base64url"),
        ),
      );
      assert.equal(JSON.parse(Buffer.from(payload, "base64url")).iss, "123");
      if (route === "/repos/" + repository + "/installation")
        return Response.json({ id: 42 });
      assert.equal(route, "/app/installations/42/access_tokens");
      assert.deepEqual(data, {
        repositories: ["OpenGate"],
        permissions: { contents: "write", pull_requests: "write" },
      });
      auths++;
      return Response.json({ token: "scoped" });
    }
    assert.equal(headers.Authorization, "Bearer scoped");
    assert.ok(route.startsWith("/repos/" + repository));
    const path = route.slice(("/repos/" + repository).length);
    if (!path) return Response.json({ default_branch: "main" });
    if (path === "/pulls" && !body) {
      if (atCapacity && new URL(url).searchParams.has("sort"))
        return Response.json(Array(12).fill({
          user: { type: "Bot" }, head: { ref: "codex/gate-example" },
          created_at: new Date().toISOString(),
        }));
      return Response.json([]);
    }
    if (path === "/git/ref/heads/main")
      return Response.json({ object: { sha: "base" } });
    if (
      path.startsWith("/contents/") ||
      path.startsWith("/git/ref/heads/codex/")
    )
      return new Response(null, { status: 404 });
    if (path === "/git/commits/base")
      return Response.json({ tree: { sha: "tree" } });
    if (path === "/git/blobs") return Response.json({ sha: "image" });
    if (path === "/git/trees") {
      const files = Object.fromEntries(data.tree.map((f) => [f.path, f]));
      assert.equal(
        JSON.parse(files["gates/submission-test/contributor.json"].content)
          .name,
        "Alex",
      );
      assert.deepEqual(
        JSON.parse(
          files["public/images/gates/submission-test/reference.json"].content,
        ),
        cover.reference,
      );
      assert.equal(
        files["public/images/gates/submission-test/cover.webp"].sha,
        "image",
      );
      return Response.json({ sha: "tree" });
    }
    if (path === "/git/commits") {
      commits++;
      return Response.json({ sha: "commit" });
    }
    if (path === "/git/refs") return Response.json({});
    if (path === "/pulls") {
      assert.equal(data.draft, true);
      assert.match(data.body, /Alex/);
      return Response.json({
        html_url: "https://github.com/" + repository + "/pull/42",
      });
    }
    assert.fail(route);
  };
  const submit = () =>
    receiveSubmission(request({ ...draft, credit: "Alex", cover }), api);
  await assert.rejects(submit(), { status: 429 });
  assert.equal(commits, 0);
  atCapacity = false;
  auths = 0;
  const [a, b] = await Promise.all([submit(), submit()]);
  assert.equal(a.url, "https://github.com/" + repository + "/pull/42");
  assert.deepEqual(a, b);
  assert.equal(auths, 1);
  assert.equal(commits, 1);
});
