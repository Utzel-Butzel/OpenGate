import { cache } from "react";
import { gateMetadata } from "../../../lib/metadata.mjs";
import Link from "next/link";
import { readFile } from "node:fs/promises";
import GateMarkdown from "../../../components/GateMarkdown";
import Arrow from "../../../components/Arrow";
import GateCover from "../../../components/GateCover";
import { notFound } from "next/navigation";
import { stages } from "../../../lib/draft.mjs";
import { getGates } from "../../../lib/catalog.mjs";
import { repository } from "../../../lib/contribution.mjs";
import { deviceConnections } from "../../../lib/gate-connections.mjs";
import { GateSidebar } from "../../../components/GateTechnologies";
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
          <p className="lead"><GateMarkdown inline>{g.summary}</GateMarkdown></p>
          {g.credit && <p>Contributed by <strong>{g.credit}</strong></p>}
          <div className="actions">
            {g.manifest ? (
              <Link href={"/flash?gate=" + g.id} className="btn primary">
                Flash this Gate <Arrow />
              </Link>
            ) : (
              <span>Firmware build pending</span>
            )}
            <a className="btn" href={`https://github.com/${repository}/tree/main/gates/${id}`}>
              View source <Arrow external />
            </a>
          </div>
        </div>
        <GateCover cover={g.cover} className="gate-detail-cover" loading="eager" />
      </div>
      <div className="gate-layout">
        <GateSidebar connection={deviceConnections[id]} technologies={g.technologies} />
        <section className="panel detail">
          {g.devices && (
            <div>
              <h3>Supported devices</h3>
              <ul>{g.devices.map(({ name }) => <li key={name}>{name}</li>)}</ul>
            </div>
          )}
          <div>
            <h3>Required hardware</h3>
            <GateMarkdown>{g.hardware}</GateMarkdown>
          </div>
          {guide ? (
            <article>
              <GateMarkdown>{guide.replace(/^# [^\n]+\n+/, "")}</GateMarkdown>
            </article>
          ) : (
            <div>
              <h3>Setup</h3>
              <GateMarkdown>{g.instructions}</GateMarkdown>
            </div>
          )}
          {g.restApi && (
            <div id="rest-api">
              <h3>REST API</h3>
              <GateMarkdown>{g.restApi}</GateMarkdown>
            </div>
          )}
          <div>
            <h3>Test on your bench</h3>
            <GateMarkdown>{g.testPlan}</GateMarkdown>
            {g.contributorStage && <p className="note">
              Contributor report · {stages[g.contributorStage]}. This result is self-reported.
            </p>}
          </div>
          {g.sources && (
            <div>
              <h3>Project sources</h3>
              {g.sources.map(({ label, url }) => (
                <p key={url}><a className="back" href={url}>{label} <Arrow external /></a></p>
              ))}
              {g.cover && <p><a className="back" href={g.cover.referenceUrl}>Product photo used for the cover · {g.cover.product} <Arrow external /></a></p>}
            </div>
          )}
          {id === "brother-hl1110" && (
            <div>
              <h3>Project source</h3>
              <p>MAXXTANG demonstrated Wi-Fi printing with the Brother HL-1110 and an ESP32-S3.
                This Gate uses OpenGate’s USB print bridge and creates its own Wi-Fi network.</p>
              <a className="back" href="https://www.hackster.io/hanjourney/esp32-s3-wi-fi-bridge-for-a-usb-printer-24f6d4">
                ESP32-S3 Wi-Fi Bridge for a USB Printer on Hackster.io <Arrow external />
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
                D5100Y setup barcodes (PDF) <Arrow external />
              </a>
            </div>
          )}
          {g.examples && (
            <div>
              <h3>{g.category === "Plotting" ? "Pen test files" : g.category === "Printing" ? "Print a sample from a Mac" : "Downloads"}</h3>
              {g.category === "Printing" && (
                <p>Download the file for your printer and media. Join the Gate’s Wi-Fi and run
                  the matching command from your Downloads folder.</p>
              )}
              {g.examples.map(({ file, label }) => (
                <div key={file}>
                  <a className="back" href={`/examples/${file}`} download>{label} ↓</a>
                  {g.category === "Printing" && !file.endsWith(".svg") && (
                    <pre><code>{`nc -w 2 192.168.4.1 9100 < ${file}`}</code></pre>
                  )}
                </div>
              ))}
            </div>
          )}
        </section>
      </div>
    </>
  );
}
