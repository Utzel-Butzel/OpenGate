import Link from "next/link";
import Image from "next/image";
import GateCard from "../components/GateCard";
import { getGates } from "../lib/catalog.mjs";
export default function Home() {
  const gates = getGates();
  return (
    <>
      <section className="hero">
        <div>
          <div className="eyebrow">
            <i /> Programmable hardware adapter
          </div>
          <h1>
            Give hardware
            <br />a <em>second life.</em>
          </h1>
          <p className="lead">
            Bring the equipment you already own onto the network. Pick a Gate,
            flash your adapter, and put your hardware back to work.
          </p>
          <div className="actions">
            <Link className="btn primary" href="/gates">
              Explore the Gates <b>↗</b>
            </Link>
            <Link className="btn" href="/studio">
              Create a Gate
            </Link>
          </div>
        </div>
        <figure>
          <Image
            src="/images/label-station.webp"
            alt="OpenGate with two USB cables plugged in beside a Brother label printer at a packing station"
            width={1440}
            height={960}
            sizes="(max-width: 750px) 90vw, (max-width: 1280px) 43vw, 550px"
            preload
          />
          <figcaption>Brother label printer at a packing station · AI-generated setup</figcaption>
        </figure>
      </section>
      <section className="library">
        <div className="sectionheading">
          <div>
            <div className="eyebrow">Firmware library</div>
            <h2>Start with a Gate.</h2>
          </div>
          <Link href="/gates">Full library ↗</Link>
        </div>
        <div className="grid">
          {gates.slice(0, 2).map((g) => (
            <GateCard key={g.id} gate={g} />
          ))}
        </div>
      </section>
      <section className="callout">
        <div>
          <h2>Have a different device?</h2>
          <p>
            Describe your setup in Gate Studio and work with AI on a firmware
            proposal.
          </p>
        </div>
        <Link className="btn dark" href="/studio">
          Open Gate Studio ↗
        </Link>
      </section>
    </>
  );
}
