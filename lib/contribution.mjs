import { platformConfig, stages } from "./draft.mjs";

export const repository = "Utzel-Butzel/OpenGate";
export function pullNumber(url) {
  const prefix = "https://github.com/" + repository + "/pull/";
  if (typeof url !== "string" || !url.startsWith(prefix)) return null;
  const id = url.slice(prefix.length);
  return /^[1-9]\d*$/.test(id) && Number.isSafeInteger(Number(id))
    ? Number(id)
    : null;
}

export const invitation =
  "Would you like to submit your Gate for review and possible publication, or keep it private?";
export const contributionGuide = `When the Gate is ready, ask outside the JSON file in the user's language: “${invitation}” If they decline, stop. Ask how to submit (via OpenGate without a GitHub account, or from their own GitHub account) and whether to credit a public display name or leave it blank. Never infer a name. The personal route requires repository access and shows the GitHub account. Show the source, setup and test status and check for secrets. With MCP, follow get_sdk_docs and use submit_to_opengate for direct sharing or submit_gate for a personal GitHub PR. Otherwise guide them to Share your Gate in Studio. Never send or publish without explicit permission. Never ask for tokens.`;

export function pullRequest({ gate, report, credit }) {
  return {
    title: "Add " + gate.name + " Gate",
    body: [
      "## Proposed Gate",
      gate.summary,
      ...(credit ? ["## Contributor", credit] : []),
      "## Hardware",
      gate.hardware,
      "## Setup",
      gate.instructions,
      ...(gate.restApi ? ["## REST API", gate.restApi] : []),
      "## Contributor test status",
      report
        ? stages[report.stage] + " (self-reported, pending independent review)"
        : "Generated, no test report.",
      "## Manual test plan",
      gate.testPlan,
      "Review the source and verify the build and physical device before publishing flashable firmware.",
    ].join("\n\n"),
  };
}
export function gateFiles({ gate, source, report, credit }) {
  return {
    "gate.json": JSON.stringify(gate, null, 2) + "\n",
    "src/main.cpp": source.trim() + "\n",
    "platformio.ini": platformConfig,
    ...(credit && {
      "contributor.json": JSON.stringify({ name: credit }, null, 2) + "\n",
    }),
    ...(report && {
      "test-report.json": JSON.stringify(report, null, 2) + "\n",
    }),
  };
}

export function prepareKit(draft, coverPrompt) {
  const { id } = draft.gate;
  const { title, body } = pullRequest(draft);
  const files = Object.fromEntries(
    Object.entries(gateFiles(draft)).map(([name, data]) => [
      "gates/" + id + "/" + name,
      data,
    ]),
  );
  const images = "public/images/gates/" + id;
  return {
    ...files,
    "PULL_REQUEST.md": "# " + title + "\n\n" + body + "\n",
    "CONTRIBUTE.md": `# Share this Gate

Target: https://github.com/${repository}
Suggested branch: codex/gate-${id}

1. Review the files under gates/${id}/ for credentials and verify the test plan. Never claim tests you did not run.
2. Find an exact product photo, preferably from the manufacturer. For a generic Gate, identify a representative product. Use the photo as input to the prompt below, replacing {{name}} with the product. In Codex use built-in ImageGen. Compare the angle and hardware with the photo.
3. Save a 1024 × 1024 WebP at ${images}/cover.webp and write ${images}/reference.json with "product" and "referenceUrl" (a direct HTTPS photo URL).
4. Copy only gates/${id}/ and ${images}/ into a fresh branch of OpenGate. Run npm ci and npm run check:gates. Show the changes and PULL_REQUEST.md to the contributor.
5. After explicit approval, push the branch to the contributor's fork and open a draft pull request to ${repository} using the prepared title and body. Do not commit the helper documents.

## Cover prompt

${coverPrompt}
`,
  };
}
