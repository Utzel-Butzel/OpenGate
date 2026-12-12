import { cache } from "react";
import { gateMetadata } from "../../../lib/metadata.mjs";
import Link from "next/link";
import { readFile } from "node:fs/promises";
import Markdown from "markdown-to-jsx/react";
import GateCover from "../../../components/GateCover";
import { notFound } from "next/navigation";
import { stages } from "../../../lib/draft.mjs";
import { getGates } from "../../../lib/catalog.mjs";
import { GateIcon } from "../../../components/GateCard";
export function generateStaticParams() {
  return getGates().map(({ id }) => ({ id }));
}
const findGate = cache((id) => {
  const gate = getGates().find((g) => g.id === id);
  if (!gate) notFound();
  return gate;
});

export async function generateMetadata({ params }) {
  return gateMetadata(findGate((await params).id));
}

export default async function Page({ params }) {
  const { id } = await params;
  const g = findGate(id);
  const guide = id === "silhouette-cameo"
    ? await readFile("gates/silhouette-cameo/README.md", "utf8")
    : null;
  return (
    <>
      <div className="gate-heading">
        <div className="pagehead">
          <Link className="back" href="/gates">
            ← Gate library
          </Link>
          <div className="eyebrow">
            {g.category} / v{g.version}
          </div>
          <h1>
            {g.name}
            <span>.</span>
          </h1>
          <p className="lead">{g.summary}</p>
          {g.credit && <p>Contributed by <strong>{g.credit}</strong></p>}
          <div className="actions">
            {g.manifest ? (
              <Link href={"/flash?gate=" + g.id} className="btn primary">
                Flash this Gate ↗
              </Link>
            ) : (
              <span>Firmware build pending</span>
            )}
            {g.improv && g.manifest && (
              <Link href={"/flash?gate=" + g.id + "#wifi"} className="btn">Set up Wi-Fi</Link>
            )}
            <a
              className="btn"
              href={
                g.sourceArchive || "https://github.com/Utzel-Butzel/OpenGate/tree/main/gates/" + id
              }
            >
              {g.sourceArchive ? "Download source ↓" : "View source ↗"}
            </a>
          </div>
        </div>
        <GateCover cover={g.cover} className="gate-detail-cover" />
      </div>
      <section className="panel detail">
        <GateIcon category={g.category} />
        {g.devices && (
          <div>
            <h3>Supported devices</h3>
            <ul>{g.devices.map(({ name }) => <li key={name}>{name}</li>)}</ul>
          </div>
        )}
        <div>
          <h3>Required hardware</h3>
          <p>{g.hardware}</p>
        </div>
        {guide ? (
          <article className="gate-guide">
            <Markdown options={{ disableParsingRawHTML: true, overrides: { h2: "h3" } }}>
              {guide.replace(/^# [^\n]+\n+/, "")}
            </Markdown>
          </article>
        ) : (
          <div>
            <h3>Setup</h3>
            <p>{g.instructions}</p>
          </div>
        )}
        <div>
          <h3>Test on your bench</h3>
          <p>{g.testPlan}</p>
          {g.contributorStage && <p className="note">
            Contributor report · {stages[g.contributorStage]}. This result is self-reported.
          </p>}
        </div>
        {g.sources && (
          <div>
            <h3>Project sources</h3>
            {g.sources.map(({ label, url }) => (
              <p key={url}><a className="back" href={url}>{label} ↗</a></p>
            ))}
            {g.cover && <p><a className="back" href={g.cover.referenceUrl}>Product photo used for the cover · {g.cover.product} ↗</a></p>}
          </div>
        )}
        {id === "brother-hl1110" && (
          <div>
            <h3>Project source</h3>
            <p>MAXXTANG demonstrated Wi-Fi printing with the Brother HL-1110 and an ESP32-S3.
              This Gate uses OpenGate’s USB print bridge and creates its own Wi-Fi network.</p>
            <a className="back" href="https://www.hackster.io/hanjourney/esp32-s3-wi-fi-bridge-for-a-usb-printer-24f6d4">
              ESP32-S3 Wi-Fi Bridge for a USB Printer on Hackster.io ↗
            </a>
          </div>
        )}
        {id === "brother-ptouch-cube" && (
          <div>
            <h3>Test on 12 mm laminated TZe tape</h3>
            <p>Download the sample for the model shown on the adapter’s status page.
              Join OpenGate-CUBE and run the matching command from your Downloads folder.</p>
            {["p710bt", "p910bt"].map(model => (
              <div key={model}>
                <a className="back" href={`/examples/${model}-12mm.bin`} download>
                  PT-{model.toUpperCase()} test label ↓
                </a>
                <pre><code>{`nc -w 2 192.168.4.1 9100 < ${model}-12mm.bin`}</code></pre>
              </div>
            ))}
          </div>
        )}
        {id === "tera-d5100y" && (
          <div>
            <h3>Configure the scanner</h3>
            <p>Scan the setup barcodes for USB Keyboard (PC), United States and Carriage Return.</p>
            <a className="back" href="https://m.media-amazon.com/images/I/C1KAzZOPHcL.pdf">
              D5100Y setup barcodes (PDF) ↗
            </a>
          </div>
        )}
        {g.examples && (
          <div>
            <h3>{guide ? "Pen test files" : "Print a sample from a Mac"}</h3>
            {!guide && (
              <p>Download the file for your printer and media. Join the Gate’s Wi-Fi and run
                the matching command from your Downloads folder.</p>
            )}
            {g.examples.map(({ file, label }) => (
              <div key={file}>
                <a className="back" href={`/examples/${file}`} download>{label} ↓</a>
                {!guide && !file.endsWith(".svg") && (
                  <pre><code>{`nc -w 2 192.168.4.1 9100 < ${file}`}</code></pre>
                )}
              </div>
            ))}
          </div>
        )}
      </section>
    </>
  );
}
