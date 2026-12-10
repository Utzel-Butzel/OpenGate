import Link from "next/link";
import Image from "next/image";

const setupPhotos = {
  "usb-print-bridge": {
    src: "/images/printer-cabling.webp",
    alt: "Two USB cables plugged into the short end of OpenGate, with a label printer in the background",
  },
  "bench-counter": {
    src: "/images/foot-switch.webp",
    alt: "A wired foot switch beside a USB-powered OpenGate on a workbench",
  },
};
export function GateIcon({ category }) {
  return (
    <svg
      className="gateIcon"
      viewBox="0 0 32 32"
      fill="none"
      stroke="currentColor"
      strokeWidth="1.7"
      aria-hidden="true"
    >
      {category === "Printing" ? (
        <>
          <path d="M8 11V4h16v7M8 24H4V12h24v12h-4M9 19h14v9H9z" />
          <path d="M22 15h3" />
        </>
      ) : (
        <>
          <path d="M3 19h6l4-11 5 17 4-9h7" />
          <path d="M4 28h24" />
        </>
      )}
    </svg>
  );
}
export default function GateCard({ gate }) {
  const photo = setupPhotos[gate.id];
  return (
    <article className="card">
      {photo && (
        <Image
          className="gate-photo"
          src={photo.src}
          alt={photo.alt + " (AI-generated example)"}
          width={1440}
          height={960}
          sizes="(max-width: 750px) 88vw, (max-width: 1280px) 42vw, 530px"
        />
      )}
      <div className="cardtop">
        <GateIcon category={gate.category} />
        <span className="tag">{gate.category}</span>
      </div>
      <h3>{gate.name}</h3>
      <p>{gate.summary}</p>
      <div className="cardbottom">
        <small>ESP32-S3 · v{gate.version}</small>
        <Link href={"/gates/" + gate.id}>View Gate ↗</Link>
      </div>
    </article>
  );
}
