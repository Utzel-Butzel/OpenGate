import { createHash } from "node:crypto";
import { RequestError } from "./studio.mjs";
import { proposalSchema } from "./schema.mjs";
import { coverImagePath, makeGateCover, photoUrl } from "./gate-cover.mjs";
const submissionSchema = proposalSchema.extend({ referenceImageUrl: photoUrl.optional() });
export const platformConfig =
  "[env:opengate-s3]\nplatform = espressif32@6.12.0\nboard = esp32-s3-devkitc-1\nframework = arduino\nmonitor_speed = 115200\n";
export async function submitGate(input, fetcher = fetch) {
  const { gate, source, referenceImageUrl } = submissionSchema.parse(input);
  const token = process.env.GITHUB_TOKEN;
  if (!token)
    throw new RequestError(
      503,
      "The operator needs to configure GITHUB_TOKEN before submitting pull requests.",
    );
  const repo = process.env.GITHUB_REPOSITORY || "Utzel-Butzel/OpenGate";
  if (!/^[\w.-]+\/[\w.-]+$/.test(repo))
    throw new RequestError(503, "Check the configured GitHub repository.");
  async function github(path, body, allow = []) {
    const res = await fetcher("https://api.github.com/repos/" + repo + path, {
      method: body ? "POST" : "GET",
      headers: {
        Authorization: "Bearer " + token,
        Accept: "application/vnd.github+json",
        "Content-Type": "application/json",
      },
      body: body ? JSON.stringify(body) : undefined,
      cache: "no-store",
      signal: AbortSignal.timeout(20000),
    });
    if (allow.includes(res.status)) return { status: res.status };
    if (!res.ok)
      throw new RequestError(
        502,
        "GitHub could not complete this operation (HTTP " +
          res.status +
          "). Check repository access and retry.",
      );
    return res.json();
  }
  const key = createHash("sha256")
    .update(JSON.stringify({ gate, source, referenceImageUrl }))
    .digest("hex")
    .slice(0, 16);
  const branch = "codex/gate-" + gate.id + "-" + key;
  const { default_branch: base } = await github("");
  const findPull = async () => {
    const q = new URLSearchParams({
      head: repo.split("/")[0] + ":" + branch,
      base,
      state: "all",
    });
    const list = await github("/pulls?" + q);
    return list[0]?.html_url;
  };
  let url = await findPull();
  if (url) return { url };
  const { object } = await github("/git/ref/heads/" + encodeURIComponent(base));
  const exists = await github(
    "/contents/gates/" + gate.id + "?ref=" + object.sha,
    undefined,
    [404],
  );
  if (exists.status !== 404)
    throw new RequestError(
      409,
      "This Gate ID already exists. Ask the assistant to give the new Gate a unique ID.",
    );
  const ref = await github("/git/ref/heads/" + branch, undefined, [404]);
  if (ref.status === 404) {
    const parent = await github("/git/commits/" + object.sha);
    const { reference, bytes } = await makeGateCover(gate, referenceImageUrl, fetcher);
    const imageBlob = await github("/git/blobs", { encoding: "base64", content: bytes.toString("base64") });
    const files = {
      "gate.json": JSON.stringify(gate, null, 2) + "\n",
      "src/main.cpp": source.trim() + "\n",
      "platformio.ini": platformConfig,
    };
    const tree = await github("/git/trees", {
      base_tree: parent.tree.sha,
      tree: [
        ...Object.entries(files).map(([name, content]) => ({
          path: "gates/" + gate.id + "/" + name,
          mode: "100644", type: "blob", content,
        })),
        { path: coverImagePath(gate.id), mode: "100644", type: "blob", sha: imageBlob.sha },
        { path: `public/images/gates/${gate.id}/reference.json`, mode: "100644", type: "blob",
          content: JSON.stringify(reference, null, 2) + "\n" },
      ],
    });
    const commit = await github("/git/commits", {
      message: "Add " + gate.name + " Gate",
      tree: tree.sha,
      parents: [object.sha],
    });
    const created = await github(
      "/git/refs",
      { ref: "refs/heads/" + branch, sha: commit.sha },
      [422],
    );
    if (created.status === 422) await github("/git/ref/heads/" + branch);
  }
  const pr = await github(
    "/pulls",
    {
      title: "Add " + gate.name + " Gate",
      head: branch,
      base,
      body: [
        "## Proposed Gate",
        gate.summary,
        "## Hardware",
        gate.hardware,
        "## Manual test plan",
        gate.testPlan,
        "Review the source and verify the build and physical device before publishing flashable firmware.",
      ].join("\n\n"),
    },
    [422],
  );
  url = pr.html_url || (await findPull());
  if (!url)
    throw new RequestError(
      502,
      "GitHub could not open this pull request. Check the branch and repository settings.",
    );
  return { url };
}
