import { McpServer } from "@modelcontextprotocol/sdk/server/mcp.js";
import { StdioServerTransport } from "@modelcontextprotocol/sdk/server/stdio.js";
import { z } from "zod";
import { createHash } from "node:crypto";
import { mkdir, mkdtemp, writeFile } from "node:fs/promises";
import { homedir } from "node:os";
import { join, dirname } from "node:path";
import {
  invitation,
  prepareKit,
  pullRequest,
  repository,
} from "../lib/contribution.mjs";
import { directRequest, endpoint } from "./direct.mjs";
import { photoUrl } from "../lib/gate-cover.mjs";
import { kitCover, publishKit } from "./github.mjs";
import { gateSchema, proposalSchema, creditSchema } from "../lib/schema.mjs";
import { buildInput, platformConfig } from "../lib/draft.mjs";
import {
  buildProject,
  listBoards,
  readSerial,
  writeProject,
} from "./platform.mjs";

const catalog = OPENGATE_CATALOG;
const server = new McpServer(
  { name: "opengate", version: "0.3.0" },
  { instructions: OPENGATE_SKILL },
);
const drafts = new Map();
const id = gateSchema.shape.id;
const credit = creditSchema
  .optional()
  .describe(
    "Only a public display name explicitly chosen by the user. Omit for no credit.",
  );
const port = z
  .string()
  .max(200)
  .describe("Exact port selected by the user from list_boards");
const seconds = z.number().int().min(1).max(30).default(8);
let busy = false;

function tool(name, description, inputSchema, action) {
  server.registerTool(
    name,
    { description, inputSchema },
    async (args, { signal }) => {
      const reply = (result, isError = false) => ({
        content: [{ type: "text", text: JSON.stringify(result) }],
        isError,
      });
      if (busy)
        return reply(
          "Wait for the current OpenGate operation to finish.",
          true,
        );
      busy = true;
      try {
        return reply(await action(args, signal));
      } catch (error) {
        return reply(error.message, true);
      } finally {
        busy = false;
      }
    },
  );
}

function current(id) {
  const draft = drafts.get(id);
  if (!draft)
    throw Error(
      "Call create_gate with a complete draft in this session first.",
    );
  return draft;
}

async function approve(message, signal) {
  if (!server.server.getClientCapabilities()?.elicitation)
    throw Error(
      "This client cannot confirm this action. Use the local export to continue manually.",
    );
  const answer = await server.server.elicitInput(
    {
      mode: "form",
      message,
      requestedSchema: {
        type: "object",
        properties: {
          approve: { type: "boolean", title: "I confirm", default: false },
        },
        required: ["approve"],
      },
    },
    { signal },
  );
  if (answer.action !== "accept" || answer.content?.approve !== true)
    throw Error("Not approved. Operation cancelled.");
}

async function checkPort(port, signal) {
  if (!(await listBoards(signal)).some((board) => board.port === port))
    throw Error("Port unavailable. Select a connected board from list_boards.");
}

tool(
  "get_sdk_docs",
  "Read the Gate Studio contract, workflow and build settings.",
  {},
  () => ({
    workflow: OPENGATE_SKILL,
    schema: z.toJSONSchema(proposalSchema),
    platformConfig,
  }),
);
tool(
  "search_gates",
  "Find examples in the bundled OpenGate catalog.",
  { query: z.string().max(100).default("") },
  ({ query }) =>
    catalog
      .map(({ source, ...gate }) => gate)
      .filter((gate) =>
        JSON.stringify(gate).toLowerCase().includes(query.trim().toLowerCase()),
      ),
);
tool(
  "get_gate_source",
  "Read a catalog entry point. Shared libraries may be needed by examples.",
  { id },
  ({ id }) => {
    const gate = catalog.find((g) => g.id === id);
    if (!gate) throw Error("No matching catalog Gate.");
    return gate;
  },
);
tool(
  "create_gate",
  "Create or replace a session draft. Any previous test result is cleared. Export before closing.",
  proposalSchema.shape,
  (args) => {
    const proposal = proposalSchema.parse(args);
    const id = proposal.gate.id;
    if (catalog.some((gate) => gate.id === id))
      throw Error("Gate ID already exists. Choose another ID.");
    drafts.set(id, { proposal });
    return { id, stage: "generated" };
  },
);
tool(
  "validate_gate",
  "Check the Gate schema and Arduino entry points without compiling.",
  { id },
  ({ id }) => {
    const { source } = proposalSchema.parse(current(id).proposal);
    for (const name of ["setup", "loop"]) {
      if (!new RegExp("void\\s+" + name + "\\s*\\(").test(source))
        throw Error("Missing Arduino " + name + "().");
    }
    return { valid: true, platformConfig };
  },
);
tool(
  "compile_gate",
  "Compile reviewed Arduino code locally with PlatformIO. May install toolchains.",
  { id },
  async ({ id }, signal) => {
    const draft = current(id);
    draft.stage = draft.port = undefined;
    const log = await buildProject(draft.proposal, null, signal);
    draft.stage = "compiled";
    return { stage: draft.stage, log };
  },
);
tool(
  "list_boards",
  "List serial ports. Have the user identify the ESP32-S3.",
  {},
  (_, signal) => listBoards(signal),
);
tool(
  "flash_gate",
  "Rebuild and replace the selected ESP32-S3 firmware after interactive approval.",
  { id, port },
  async ({ id, port }, signal) => {
    const draft = current(id);
    if (!draft.stage) throw Error("Compile this revision first.");
    await checkPort(port, signal);
    await approve(
      "Replace the firmware on " +
        port +
        " with " +
        id +
        " v" +
        draft.proposal.gate.version +
        "? Only confirm after reviewing the source.",
      signal,
    );
    for (const other of drafts.values())
      if (other.port === port) other.port = undefined;
    draft.stage = "compiled";
    draft.port = undefined;
    const log = await buildProject(draft.proposal, port, signal);
    draft.port = port;
    return { flashed: true, log };
  },
);
async function listen({ id, seconds }, signal) {
  const { port } = current(id);
  if (!port) throw Error("Flash the current revision first.");
  await checkPort(port, signal);
  await approve(
    "Share up to 8 KB of serial output from " +
      port +
      " with your assistant for " +
      seconds +
      " seconds? Check for sensitive data first.",
    signal,
  );
  return readSerial(port, seconds, signal);
}
tool(
  "read_serial",
  "Read bounded 115200 baud diagnostics from the flashed board after approval.",
  { id, seconds },
  async (args, signal) => ({ serial: await listen(args, signal) }),
);
tool(
  "run_tests",
  "Look for one exact expected device event line on the flashed board.",
  {
    id,
    seconds,
    expected: z
      .string()
      .trim()
      .min(3)
      .max(256)
      .regex(/^[^\r\n]+$/),
  },
  async (args, signal) => {
    const draft = current(args.id);
    if (draft.stage) draft.stage = "compiled";
    const serial = await listen(args, signal);
    if (!serial.split(/\r?\n/).some((line) => line.trim() === args.expected))
      throw Error(
        "Expected serial event not observed. Check the board with read_serial.",
      );
    draft.stage = "tested";
    return { stage: draft.stage, matched: args.expected };
  },
);
tool(
  "confirm_hardware",
  "Ask the device owner to attest that the full manual test plan passed after a serial test.",
  { id },
  async ({ id }, signal) => {
    const draft = current(id);
    if (draft.stage !== "tested" || !draft.port)
      throw Error("Pass run_tests first.");
    await approve(
      "Did you complete the entire test plan for " +
        id +
        " on real hardware and observe every expected result?\n\n" +
        draft.proposal.gate.testPlan,
      signal,
    );
    draft.stage = "verified";
    return { stage: draft.stage };
  },
);
function revision({ proposal, stage }) {
  const report = stage && {
    stage,
    digest: createHash("sha256").update(buildInput(proposal)).digest("hex"),
  };
  return { ...proposal, report };
}
async function exportGate({ id }) {
  const { proposal, stage } = current(id);
  const root = join(homedir(), "OpenGate");
  await mkdir(root, { recursive: true, mode: 0o700 });
  const dir = await mkdtemp(join(root, id + "-"));
  await writeProject(dir, proposal);
  const file = join(dir, id + ".json");
  await writeFile(file, JSON.stringify(revision(current(id)), null, 2) + "\n");
  return {
    file,
    project: dir,
    stage: stage || "generated",
    published: false,
    next:
      "Ask in the user's language: " +
      invitation +
      " Ask whether to submit via OpenGate (no account) or their own GitHub account, then ask for optional public credit. Use submission_options to check availability. Do not send anything if declined.",
  };
}
tool(
  "export_gate",
  "Save a new standalone PlatformIO project and Studio JSON under ~/OpenGate.",
  { id },
  exportGate,
);
tool(
  "submit_gate",
  "Prepare a local PR kit with optional public credit for GitHub or preparing a product cover. Does not publish.",
  { id, credit },
  async ({ id, credit }) => {
    const currentDraft = current(id);
    const out = await exportGate({ id });
    const directory = join(out.project, "contribution");
    const draft = { ...revision(currentDraft), credit };
    for (const [name, text] of Object.entries(
      prepareKit(draft, OPENGATE_COVER_PROMPT),
    )) {
      const file = join(directory, name);
      await mkdir(dirname(file), { recursive: true });
      await writeFile(file, text);
    }
    const images = join(directory, "public", "images", "gates", id);
    await mkdir(images, { recursive: true });
    currentDraft.kit = { directory, draft, stage: currentDraft.stage };
    return {
      ...out,
      directory,
      images,
      repository,
      ...pullRequest(draft),
      next: "Follow CONTRIBUTE.md to add cover.webp and reference.json, run the catalog checks in a clean checkout and review the files. Use publish_gate for a personal GitHub PR or submit_to_opengate with useKitCover for direct submission. Ask before publishing.",
    };
  },
);
tool(
  "submission_options",
  "Check direct submission availability without transmitting the draft.",
  {},
  (_, signal) => directRequest(null, signal),
);
tool(
  "submit_to_opengate",
  "Submit a draft PR via OpenGate without a GitHub account. Requires interactive confirmation. No local tokens.",
  {
    id,
    credit,
    referenceImageUrl: photoUrl.optional(),
    useKitCover: z.boolean().default(false),
  },
  async ({ id, credit, referenceImageUrl, useKitCover }, signal) => {
    const currentDraft = current(id);
    const draft = { ...revision(currentDraft), credit, referenceImageUrl };
    if (useKitCover) {
      const { kit, stage } = currentDraft;
      if (!kit || kit.stage !== stage)
        throw Error("Prepare a kit for this revision with submit_gate first.");
      if (referenceImageUrl)
        throw Error("Use the kit cover or a photo URL, not both.");
      const { reference, bytes } = await kitCover(kit);
      if (bytes.length > 2097152)
        throw Error("Use a WebP under 2 MB for direct submission.");
      draft.cover = { reference, webp: bytes.toString("base64") };
    }
    await approve(
      "Send " +
        id +
        " v" +
        draft.gate.version +
        " to " +
        endpoint().origin +
        " to create a draft PR in " +
        repository +
        "? The source, setup, test status, cover and reference may become public. " +
        (credit
          ? "Public credit: " + credit + ". "
          : "No public display name. ") +
        (useKitCover
          ? "Use the reviewed local cover. "
          : "OpenGate will use its image provider to prepare a cover. ") +
        "Confirm you reviewed these files and removed secrets.",
      signal,
    );
    return directRequest(draft, signal);
  },
);
tool(
  "publish_gate",
  "Publish the prepared Gate as a draft PR via GitHub CLI. Requires cover, review and interactive approval.",
  { id },
  async ({ id }, signal) => {
    const { kit, stage } = current(id);
    if (!kit || kit.stage !== stage)
      throw Error(
        "Run submit_gate for the current revision and test status first.",
      );
    const { url } = await publishKit(kit, approve, signal);
    return { published: true, url };
  },
);

server.connect(new StdioServerTransport()).catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
