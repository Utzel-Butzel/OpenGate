import { createHash } from "node:crypto";
import { RequestError } from "./studio.mjs";
import { draftSchema, platformConfig, buildInput } from "./draft.mjs";
import { creditSchema } from "./schema.mjs";
import { gateFiles, pullRequest, repository } from "./contribution.mjs";
import { coverImagePath, makeGateCover, photoUrl } from "./gate-cover.mjs";
export const submissionSchema = draftSchema.extend({
  credit: creditSchema.optional(),
  referenceImageUrl: photoUrl.optional(),
});
export { platformConfig };
export function validateReport({ gate, source, report }) {
  if (
    report &&
    report.digest !==
      createHash("sha256").update(buildInput({ gate, source })).digest("hex")
  )
    throw new RequestError(
      400,
      "The test report does not match this revision.",
    );
}
export async function submitGate(input, fetcher = fetch, auth = {}) {
  const { gate, source, report, referenceImageUrl, credit } =
    submissionSchema.parse(input);
  const draft = { gate, source, report, credit };
  validateReport(draft);
  const token = auth.token ?? process.env.GITHUB_TOKEN;
  if (!token)
    throw new RequestError(
      503,
      "The operator needs to configure GITHUB_TOKEN before submitting pull requests.",
    );
  const repo = auth.repo ?? (process.env.GITHUB_REPOSITORY || repository);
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
    .update(
      JSON.stringify({
        gate,
        source,
        referenceImageUrl,
        report,
        credit,
        cover: auth.cover?.reference,
      }),
    )
    .update(auth.cover?.bytes || "")
    .digest("hex")
    .slice(0, 16);
  return createPull({
    draft,
    key,
    github,
    owner: repo.split("/")[0],
    limitBotPulls: auth.limitBotPulls,
    getCover: () =>
      auth.cover ?? makeGateCover(gate, referenceImageUrl, fetcher),
  });
}

// Read the base and open the PR upstream. Community contributions write only to their fork.
export async function createPull({
  draft,
  key,
  github,
  owner,
  getCover,
  limitBotPulls,
  fork,
}) {
  const { gate } = draft;
  const branch = "codex/gate-" + gate.id + "-" + key;
  const { default_branch: base } = await github("");
  const findPull = async () => {
    const q = new URLSearchParams({
      head: owner + ":" + branch,
      base,
      state: "all",
    });
    const list = await github("/pulls?" + q);
    return list[0]?.html_url;
  };
  let url = await findPull();
  if (url) return { url };
  if (limitBotPulls) {
    // All instances see the same GitHub history. Include closed PRs and allow retries above.
    const recent = await github("/pulls?state=all&sort=created&direction=desc&per_page=100");
    const cutoff = Date.now() - 3600000;
    const automated = recent.filter((pr) =>
      pr.user?.type === "Bot" && pr.head?.ref?.startsWith("codex/gate-") &&
      Date.parse(pr.created_at) > cutoff
    );
    if (automated.length >= 12)
      throw new RequestError(429, "Submission limit reached. Try later or use your own GitHub account.");
  }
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
  const write = fork ? await fork() : github;
  const ref = await write("/git/ref/heads/" + branch, undefined, [404]);
  if (ref.status === 404) {
    const parent = await github("/git/commits/" + object.sha);
    const { reference, bytes } = await getCover();
    const imageBlob = await write("/git/blobs", {
      encoding: "base64",
      content: bytes.toString("base64"),
    });
    const files = gateFiles(draft);
    const tree = await write("/git/trees", {
      base_tree: parent.tree.sha,
      tree: [
        ...Object.entries(files).map(([name, content]) => ({
          path: "gates/" + gate.id + "/" + name,
          mode: "100644",
          type: "blob",
          content,
        })),
        {
          path: coverImagePath(gate.id),
          mode: "100644",
          type: "blob",
          sha: imageBlob.sha,
        },
        {
          path: `public/images/gates/${gate.id}/reference.json`,
          mode: "100644",
          type: "blob",
          content: JSON.stringify(reference, null, 2) + "\n",
        },
      ],
    });
    const commit = await write("/git/commits", {
      message: "Add " + gate.name + " Gate",
      tree: tree.sha,
      parents: [object.sha],
    });
    const created = await write(
      "/git/refs",
      { ref: "refs/heads/" + branch, sha: commit.sha },
      [422],
    );
    if (created.status === 422) await write("/git/ref/heads/" + branch);
  }
  const pr = await github(
    "/pulls",
    {
      ...pullRequest(draft),
      head: fork ? owner + ":" + branch : branch,
      base,
      draft: true,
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
