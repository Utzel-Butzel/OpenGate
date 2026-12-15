"use client";
import { useState } from "react";
import { contributionGuide } from "../lib/contribution.mjs";
import { parseDraft } from "../lib/draft.mjs";
import styles from "./Studio.module.css";

const assistants = [
  "ChatGPT Desktop",
  "Codex",
  "Claude Desktop",
  "Claude Code",
  "Other chat",
];
const icons = {
  "ChatGPT Desktop": "openai",
  Codex: "codex-color",
  "Claude Desktop": "claude-color",
  "Claude Code": "claudecode-color",
};
function AssistantIcon({ name }) {
  if (icons[name])
    return (
      <img
        alt=""
        width="40"
        height="40"
        src={"/images/assistants/" + icons[name] + ".svg"}
      />
    );
  return (
    <svg
      width="40"
      height="40"
      viewBox="0 0 24 24"
      fill="none"
      stroke="currentColor"
      strokeWidth="1.7"
      strokeLinejoin="round"
      aria-hidden="true"
    >
      <path d="M20 15a4 4 0 0 1-4 4H9l-5 3v-6a5 5 0 0 1-2-4V8a5 5 0 0 1 5-5h10a5 5 0 0 1 5 5v4a4 4 0 0 1-2 3Z" />
      <path strokeLinecap="round" strokeWidth="2.4" d="M8 11h0m4 0h0m4 0h0" />
    </svg>
  );
}
const fallback = `Return a single valid JSON object as a .json file or plain JSON, with no extra fields. Use this exact structure, replacing each placeholder:
{"gate":{"id":"lowercase-slug","name":"Product name","category":"Category","summary":"One sentence about the integration.","hardware":"Exact board, device and wiring requirements.","version":"0.1.0","instructions":"Detailed setup and first use.","testPlan":"Physical checks with expected results."},"source":"Complete Arduino C++ source with escaped newlines"}
If the Gate serves a web page, also implement a local REST API for its data and actions. Add gate.restApi (12–3000 characters) with methods, paths, required headers, JSON responses and a curl example in Markdown. Include an API check in the test plan.
Start the id with a letter, use lowercase ASCII letters, digits and single hyphens, max 64. Name 2–64 characters, category 2–40, summary 12–240, hardware 4–240, instructions 12–4000, testPlan 12–3000, source 65–32000. Use only bundled Arduino libraries on espressif32@6.12.0. Include setup() and loop(). Never claim a test you did not run.`;
const workflow = `Use the OpenGate MCP tools. Read get_sdk_docs, search for similar Gates and follow the workflow. Review the source with me, validate, compile, fix errors and test with my permission if the hardware is connected. Ask before flashing or reading serial data. Export the draft with export_gate and give me its JSON path. If OpenGate tools are unavailable, tell me and use this fallback instead.
`;

export function CopyButton({ value, children, primary }) {
  const [copied, setCopied] = useState("");
  const [manual, setManual] = useState(false);
  async function copy() {
    try {
      await navigator.clipboard.writeText(value);
      setCopied(value);
      setManual(false);
    } catch {
      setManual(true);
    }
  }
  return (
    <>
      <button
        className={"btn " + (primary ? "primary" : "")}
        onClick={copy}
        aria-live="polite"
      >
        {copied === value ? "Copied ✓" : children}
      </button>
      {manual && (
        <label>
          Copy this text manually
          <textarea
            readOnly
            rows={5}
            value={value}
            onFocus={(e) => e.target.select()}
          />
        </label>
      )}
    </>
  );
}

function Setup({ assistant }) {
  const [windows, setWindows] = useState(false);
  const claude = assistant === "Claude Desktop";
  const desktop = assistant === "ChatGPT Desktop";
  const command =
    assistant === "Codex"
      ? "codex mcp add opengate"
      : "claude mcp add --transport stdio --scope user opengate";
  const file = windows
    ? "$HOME\\Downloads\\opengate.cjs"
    : "$HOME/Downloads/opengate.cjs";
  const registration = command + ' -- node "' + file + '"';
  return (
    <details>
      <summary>Set up {assistant} for local testing</summary>
      {claude ? (
        <>
          <p>
            Download the extension. In Claude Desktop, open Settings →
            Extensions → Advanced settings → Install Extension and select the
            .mcpb file.
          </p>
          <a className="btn" href="/studio/opengate.mcpb" download>
            Download Claude extension ↓
          </a>
        </>
      ) : (
        <>
          <p>
            Install{" "}
            <a href="https://nodejs.org/en/download">Node.js 22 or 24</a>. Save
            the server in Downloads and keep it there.
          </p>
          <a className="btn" href="/studio/opengate.cjs" download>
            Download OpenGate MCP ↓
          </a>
          {desktop ? (
            <p>
              In the desktop app on your local Codex host, open Settings → MCP
              servers → Add server. Choose STDIO, name it <b>opengate</b>, set
              the command to <code>node</code> and add the full path to{" "}
              <code>opengate.cjs</code> as one argument. Save and restart. For
              web chats choose Other chat.
            </p>
          ) : (
            <>
              <label>
                Run once in your terminal
                <select
                  value={windows ? "windows" : "unix"}
                  onChange={(e) => setWindows(e.target.value === "windows")}
                >
                  <option value="unix">macOS / Linux</option>
                  <option value="windows">Windows PowerShell</option>
                </select>
              </label>
              <pre>{registration}</pre>
              <CopyButton value={registration}>Copy command</CopyButton>
              <p>Restart {assistant} after registering the server.</p>
            </>
          )}
        </>
      )}
      <p>
        Install{" "}
        <a href="https://docs.platformio.org/en/latest/core/installation/index.html">
          PlatformIO Core
        </a>{" "}
        to compile and test. Ask your assistant to list OpenGate examples to
        check the connection. Flashing and serial access require a client with
        confirmation forms.
      </p>
      <a className="back" href="/studio/SKILL.md" download>
        Download the optional OpenGate skill ↓
      </a>
    </details>
  );
}

function StudioStep({ number, title, children }) {
  return (
    <section className="panel">
      <h2>
        <span>{number}</span> {title}
      </h2>
      {children}
    </section>
  );
}

export function LocalStudio() {
  const [assistant, select] = useState(assistants[0]);
  const [device, describe] = useState("");
  const local = assistant !== "Other chat";
  const prompt = `Help me create an OpenGate integration for an ESP32-S3-DevKitC-1. ${
    device.trim() || "Ask which device I want to connect and what it should do."
  }
Check the exact model, wiring and documented protocol with me before writing code. Never invent device commands or include credentials. Keep my work local until I approve sharing it.
${local ? workflow : ""}${fallback}

${contributionGuide}`;
  return (
    <>
      <StudioStep number={1} title="Choose your assistant">
        <div className={styles.choices} role="group" aria-label="Assistant">
          {assistants.map((name) => (
            <button
              key={name}
              aria-pressed={name === assistant}
              onClick={() => select(name)}
            >
              <AssistantIcon name={name} />
              {name}
            </button>
          ))}
        </div>
        {local ? (
          <Setup key={assistant} assistant={assistant} />
        ) : (
          <p>
            Use any chat, including ChatGPT on the web. It can return a JSON
            draft. Local tools are needed to compile and test on a board.
          </p>
        )}
      </StudioStep>
      <StudioStep number={2} title="Describe your device">
        <textarea
          aria-label="Device and desired behavior"
          rows={4}
          maxLength={4000}
          value={device}
          onChange={(e) => describe(e.target.value)}
          placeholder="I have a USB barcode scanner. I want to send each scan to my phone over Wi-Fi…"
        />
        <div className={styles.row}>
          <CopyButton primary value={prompt}>
            Copy instructions
          </CopyButton>
          <details>
            <summary>Preview prompt</summary>
            <pre>{prompt}</pre>
          </details>
        </div>
      </StudioStep>
    </>
  );
}

export function ImportDraft({ onImport, children }) {
  const [raw, setRaw] = useState("");
  const [error, fail] = useState("");
  const [loading, setLoading] = useState(false);
  async function load(file) {
    setLoading(true);
    fail("");
    try {
      if ((file?.size ?? new Blob([raw]).size) > 180000)
        throw Error("Choose a JSON draft under 180 KB.");
      onImport(await parseDraft(file ? await file.text() : raw));
    } catch (e) {
      fail(e.message);
    } finally {
      setLoading(false);
    }
  }
  return (
    <StudioStep number={3} title="Share your Gate">
      <p>
        Choose the JSON file from your assistant. OpenGate MCP saves it in the
        OpenGate folder in your home directory.
      </p>
      <label className={styles.file}>
        <svg
          width="32"
          height="32"
          viewBox="0 0 24 24"
          fill="none"
          stroke="currentColor"
          strokeWidth="1.7"
          strokeLinecap="round"
          strokeLinejoin="round"
          aria-hidden="true"
        >
          <path d="M12 16V3m-5 5 5-5 5 5M4 14v5a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-5" />
        </svg>
        Choose JSON file
        <input
          type="file"
          accept=".json,application/json"
          disabled={loading}
          onChange={(e) => {
            const file = e.target.files[0];
            e.target.value = "";
            if (file) load(file);
          }}
        />
      </label>
      <details>
        <summary>Paste JSON instead</summary>
        <textarea
          aria-label="Gate JSON"
          rows={6}
          value={raw}
          maxLength={180000}
          onChange={(e) => setRaw(e.target.value)}
        />
        <button
          className="btn primary"
          disabled={!raw.trim() || loading}
          onClick={() => load()}
        >
          Review Gate
        </button>
      </details>
      {error && (
        <p role="alert" className="error">
          {error}
        </p>
      )}
      {children}
      <p>
        Review your files locally before sharing. You can also keep your Gate
        private.
      </p>
    </StudioStep>
  );
}
