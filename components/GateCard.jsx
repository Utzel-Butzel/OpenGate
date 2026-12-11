import Link from "next/link";
import GateCover from "./GateCover";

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
export default function GateCard({ gate, title = gate.name, cover = gate.cover }) {
  return (
    <article className="card">
      <GateCover
        cover={cover}
        sizes="(max-width: 750px) 88vw, (max-width: 1023px) 42vw, (max-width: 1280px) 21vw, 245px"
      />
      <div className="cardtop">
        <GateIcon category={gate.category} />
        <span className="tag">{gate.category}</span>
      </div>
      <h3>{title}</h3>
      <p>{gate.summary}</p>
      <div className="cardbottom">
        <small>ESP32-S3 · v{gate.version}</small>
        <Link href={"/gates/" + gate.id} aria-label={title === gate.name ? `View ${gate.name}` : `View ${gate.name} for ${title}`}>
          {title === gate.name ? "View Gate" : gate.name} ↗
        </Link>
      </div>
    </article>
  );
}
