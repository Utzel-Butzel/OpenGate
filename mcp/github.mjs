import { execFile } from "node:child_process";
import { createHash } from "node:crypto";
import { lstat, readFile, realpath } from "node:fs/promises";
import { join, relative } from "node:path";
import { imageSize } from "image-size";
import { coverMetadata } from "../lib/gate-cover.mjs";
import { createPull } from "../lib/pulls.mjs";
import { gateFiles, repository } from "../lib/contribution.mjs";

// gh owns the GitHub session. No token is requested or returned to the assistant.
function request(path, body, allow = [], signal) {
  return new Promise((resolve, reject) => {
    const args = ["api", "--hostname", "github.com", "--include", path];
    if (body) args.push("--method", "POST", "--input", "-");
    const child = execFile(
      "gh",
      args,
      { timeout: 30000, signal, maxBuffer: 4194304 },
      (error, stdout) => {
        const status = Number(stdout.match(/^HTTP\/\S+ (\d+)/)?.[1]);
        if (allow.includes(status)) return resolve({ status });
        if (error || !(status >= 200 && status < 300))
          return reject(
            Error(
              "GitHub request failed" +
                (status ? " (HTTP " + status + ")" : "") +
                ". Check gh auth status and repository access. If the fork is new, retry shortly.",
            ),
          );
        try {
          resolve(JSON.parse(stdout.replace(/^[\s\S]*?\r?\n\r?\n/, "")));
        } catch {
          reject(Error("Unexpected response from GitHub CLI."));
        }
      },
    );
    child.stdin.on("error", () => {}); // execFile reports a missing/closed CLI above.
    child.stdin.end(body ? JSON.stringify(body) : undefined);
  });
}

async function readKitFile(root, path, limit) {
  const file = join(root, path);
  const info = await lstat(file);
  if (
    !info.isFile() ||
    info.size > limit ||
    relative(await realpath(root), await realpath(file)) !== path
  )
    throw Error("Invalid file in PR kit: " + path);
  return readFile(file);
}

export async function kitCover({ directory, draft }) {
  const { id } = draft.gate;
  const images = join("public", "images", "gates", id);
  for (const [file, text] of Object.entries(gateFiles(draft))) {
    const content = await readKitFile(
      directory,
      join("gates", id, file),
      180000,
    );
    if (content.toString() !== text)
      throw Error("Gate changed. Recreate the draft and prepare a fresh kit.");
  }
  const bytes = await readKitFile(
    directory,
    join(images, "cover.webp"),
    4194304,
  );
  const { type, width, height } = imageSize(bytes);
  if (type !== "webp" || width !== 1024 || height !== 1024)
    throw Error("Add a 1024 × 1024 WebP cover.");
  const reference = coverMetadata.parse(
    JSON.parse(
      await readKitFile(directory, join(images, "reference.json"), 20000),
    ),
  );
  const photo = new URL(reference.referenceUrl);
  if (photo.username || photo.password)
    throw Error("Remove credentials from the photo URL.");
  return { reference, bytes };
}

export async function publishKit(
  { directory, draft },
  approve,
  signal,
  api = request,
) {
  const { id } = draft.gate;
  const { reference, bytes } = await kitCover({ directory, draft });
  const key = createHash("sha256")
    .update(JSON.stringify({ draft, reference }))
    .update(bytes)
    .digest("hex")
    .slice(0, 16);
  await approve(
    "Publish " +
      id +
      " v" +
      draft.gate.version +
      " to " +
      repository +
      " as a draft pull request using your GitHub CLI account? Your account is visible and the files may become public. " +
      (draft.credit
        ? "Public credit: " + draft.credit + ". "
        : "No additional name. ") +
      "This may create a fork and branch. Confirm you reviewed the source, metadata, report and product cover in " +
      directory +
      " and ran npm run check:gates.",
    signal,
  );

  const { login } = await api("user", undefined, [], signal);
  const repo = (name) => (path, body, allow) =>
    api("repos/" + name + path, body, allow, signal);
  const github = repo(repository);
  const fork = async () => {
    const target = repo(login + "/OpenGate");
    let info = await target("", undefined, [404]);
    if (info.status === 404) {
      await github("/forks", { default_branch_only: true });
      info = await target("");
    }
    if (info.parent?.full_name?.toLowerCase() !== repository.toLowerCase())
      throw Error(
        "Your OpenGate repository is not a fork of " + repository + ".",
      );
    return target;
  };
  return createPull({
    draft,
    key,
    github,
    owner: login,
    fork:
      login.toLowerCase() === repository.split("/")[0].toLowerCase()
        ? undefined
        : fork,
    getCover: () => ({ reference, bytes }),
  });
}
