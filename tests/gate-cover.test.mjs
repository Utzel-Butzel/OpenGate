import test from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { buildInput } from "../lib/draft.mjs";
import { readFile } from "node:fs/promises";
import { submitGate } from "../lib/pulls.mjs";
import { makeGateCover } from "../lib/gate-cover.mjs";
import { gateSchema } from "../lib/schema.mjs";

const gate = gateSchema.strip().parse(JSON.parse(await readFile("gates/brother-ql500/gate.json", "utf8")));
gate.id = "new-label-gate";
const source = await readFile("gates/brother-ql500/src/main.cpp", "utf8");
const fixture = await readFile("public/images/gates/brother-ql500-v2.webp");
const reference = { product: "Brother QL-500", referenceUrl: "https://example.org/ql500.jpg" };
const prUrl = "https://github.com/example/repo/pull/42";
process.env.OPENAI_API_KEY = "test";
process.env.GITHUB_TOKEN = "test";
process.env.GITHUB_REPOSITORY = "example/repo";

const compiled = { stage: "compiled", digest: createHash("sha256").update(buildInput({ gate, source })).digest("hex") };
for (const report of [undefined, compiled])
test(`new Gate commit includes source and cover ${report ? "with" : "without"} test report; retry reuses its PR`, async () => {
  let published = false;
  let edits = 0;
  let searches = 0;
  async function fetcher(url, options) {
    const body = options.body && JSON.parse(options.body);
    if (url.endsWith("/responses")) {
      searches++;
      assert.equal(body.tools[0].type, "web_search");
      return Response.json({ output: [{ content: [{ type: "output_text", text: JSON.stringify(reference) }] }] });
    }
    if (url.endsWith("/images/edits")) {
      edits++;
      assert.deepEqual(body.images, [{ image_url: reference.referenceUrl }]);
      assert.equal(body.size, "1024x1024");
      const guide = await readFile("design/gate-cover-prompts.md", "utf8");
      const shared = guide.split("## Shared prompt\n")[1].split("\n## ")[0].trim();
      assert.equal(body.prompt, shared.replace("{{name}}", reference.product));
      return Response.json({ data: [{ b64_json: fixture.toString("base64") }] });
    }
    const route = new URL(url).pathname.replace("/repos/example/repo", "");
    if (!route) return Response.json({ default_branch: "main" });
    if (route === "/pulls" && !body) return Response.json(published ? [{ html_url: prUrl }] : []);
    if (route === "/git/ref/heads/main") return Response.json({ object: { sha: "main" } });
    if (route.startsWith("/contents/") || route.startsWith("/git/ref/heads/codex/"))
      return new Response(null, { status: 404 });
    if (route === "/git/commits/main") return Response.json({ tree: { sha: "base" } });
    if (route === "/git/blobs") {
      assert.deepEqual(Buffer.from(body.content, body.encoding), fixture);
      return Response.json({ sha: "image" });
    }
    if (route === "/git/trees") {
      const byPath = Object.fromEntries(body.tree.map(entry => [entry.path, entry]));
      assert.equal(byPath["gates/new-label-gate/src/main.cpp"].content.trim(), source.trim());
      const result = byPath["gates/new-label-gate/test-report.json"];
      assert.deepEqual(result && JSON.parse(result.content), report);
      assert.equal(byPath["public/images/gates/new-label-gate/cover.webp"].sha, "image");
      assert.deepEqual(JSON.parse(byPath["public/images/gates/new-label-gate/reference.json"].content), reference);
      return Response.json({ sha: "tree" });
    }
    if (route === "/git/commits" || route === "/git/refs") return Response.json({ sha: "commit" });
    if (route === "/pulls" && body) {
      assert.match(body.body, report ? /Compiled .*self-reported/ : /no test report/);
      published = true;
      return Response.json({ html_url: prUrl });
    }
    assert.fail(route);
  }
  assert.deepEqual(await submitGate({ gate, source, report }, fetcher), { url: prUrl });
  assert.deepEqual(await submitGate({ gate, source, report }, fetcher), { url: prUrl });
  assert.equal(searches, 1);
  assert.equal(edits, 1);
});

test("missing references stop generation; a supplied photo bypasses search", async () => {
  await assert.rejects(makeGateCover(gate, undefined, async url => {
    assert.ok(url.endsWith("/responses"));
    return Response.json({ output: [] });
  }), { status: 422 });
  const result = await makeGateCover(gate, reference.referenceUrl, async (url, opts) => {
    assert.ok(url.endsWith("/images/edits"));
    assert.equal(JSON.parse(opts.body).images[0].image_url, reference.referenceUrl);
    return Response.json({ data: [{ b64_json: fixture.toString("base64") }] });
  });
  assert.deepEqual(result.bytes, fixture);
});
