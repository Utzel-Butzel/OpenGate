"use client";
import { useState } from "react";
export default function Studio({ aiReady, prReady }) {
  const [key, setKey] = useState(""),
    [turns, setTurns] = useState([]),
    [input, setInput] = useState(""),
    [proposal, setProposal] = useState(null),
    [photo, setPhoto] = useState(""),
    [url, setUrl] = useState(""),
    [busy, setBusy] = useState(""),
    [error, setError] = useState("");
  async function post(path, body) {
    const response = await fetch(path, {
      method: "POST",
      headers: { "Content-Type": "application/json", "x-studio-key": key },
      body: JSON.stringify(body),
    });
    const result = await response.json();
    if (!response.ok) throw Error(result.error || "Request failed.");
    return result;
  }
  async function send(e) {
    e.preventDefault();
    if (!input.trim() || busy) return;
    setBusy("Thinking…");
    setError("");
    const message = { role: "user", content: input.trim() };
    try {
      const messages = [
        ...turns.map((t) => ({
          role: t.role,
          content: t.proposal
            ? JSON.stringify({ reply: t.content, proposal: t.proposal })
            : t.content,
        })),
        message,
      ];
      const result = await post("/api/studio", { messages });
      setTurns([
        ...turns,
        message,
        { role: "assistant", content: result.reply, proposal: result.proposal },
      ]);
      if (result.proposal?.gate.id !== proposal?.gate.id) setPhoto("");
      setProposal(result.proposal);
      setUrl("");
      setInput("");
    } catch (e) {
      setError(e.message);
    } finally {
      setBusy("");
    }
  }
  async function publish() {
    setBusy("Preparing the product cover and pull request…");
    setError("");
    try {
      setUrl((await post("/api/pulls", { ...proposal, referenceImageUrl: photo.trim() || undefined })).url);
    } catch (e) {
      setError(e.message);
    } finally {
      setBusy("");
    }
  }
  return (
    <section className="split studio">
      <div className="panel">
        <div className="eyebrow">Design conversation</div>
        <h2>What would you like to connect?</h2>
        {!aiReady && (
          <div className="note">
            Studio setup required. The server operator must configure an OpenAI
            API key and a Studio access key to start a conversation.
          </div>
        )}
        {aiReady && (
          <label>
            Studio access key
            <input
              type="password"
              autoComplete="off"
              value={key}
              onChange={(e) => setKey(e.target.value)}
            />
          </label>
        )}
        <div aria-live="polite">
          {turns.map((t, i) => (
            <div key={i} className={"bubble " + t.role}>
              <strong>{t.role === "user" ? "You" : "Gate assistant"}</strong>
              <p>{t.content}</p>
            </div>
          ))}
        </div>
        <form onSubmit={send}>
          <label>
            Message
            <textarea
              rows={4}
              maxLength={4000}
              value={input}
              onChange={(e) => setInput(e.target.value)}
              placeholder="I have an ESP32-S3 and a foot switch. I want to…"
            />
          </label>
          <button
            className="btn primary"
            disabled={!aiReady || !key || !input.trim() || Boolean(busy)}
          >
            Send message ↗
          </button>
        </form>
        {busy && <p role="status">{busy}</p>}
        {error && (
          <p role="alert" className="error">
            {error}
          </p>
        )}
      </div>
      <aside className="side">
        <h3>Your proposal</h3>
        {!proposal ? (
          <p>
            When the hardware and behavior are clear, your firmware, wiring
            instructions and test plan will appear here for review.
          </p>
        ) : (
          <>
            <h2>{proposal.gate.name}</h2>
            <p>{proposal.gate.summary}</p>
            <p>
              <strong>Hardware</strong>
              <br />
              {proposal.gate.hardware}
            </p>
            <p>
              <strong>Setup</strong>
              <br />
              {proposal.gate.instructions}
            </p>
            <p>
              <strong>Test plan</strong>
              <br />
              {proposal.gate.testPlan}
            </p>
            <details>
              <summary>Review source and metadata</summary>
              <pre>{JSON.stringify(proposal.gate, null, 2)}</pre>
              <pre>{proposal.source}</pre>
            </details>
            {!url && (
              <label>
                Product photo URL (optional)
                <input type="url" placeholder="https://…" value={photo}
                  maxLength={4000} disabled={Boolean(busy)} onChange={(e) => setPhoto(e.target.value)} />
              </label>
            )}
            <p>Studio uses your photo or finds a matching product photo online.
              It generates a square cover and includes it with the firmware in the pull request.</p>
            {url ? (
              <a href={url} className="btn primary">
                View pull request ↗
              </a>
            ) : (
              <button
                disabled={Boolean(busy) || !prReady}
                onClick={publish}
                className="btn primary"
              >
                Submit pull request ↗
              </button>
            )}
            {!prReady && (
              <p>GitHub credentials are required on the server to submit.</p>
            )}
          </>
        )}
      </aside>
    </section>
  );
}
