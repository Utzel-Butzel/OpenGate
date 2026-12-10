import Link from "next/link";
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
  return (
    <article className="card">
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
