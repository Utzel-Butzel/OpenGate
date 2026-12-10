import Link from "next/link";
import { notFound } from "next/navigation";
import { getGates } from "../../../lib/catalog.mjs";
import { GateIcon } from "../../../components/GateCard";
export function generateStaticParams() {
  return getGates().map(({ id }) => ({ id }));
}
export default async function Page({ params }) {
  const { id } = await params;
  const g = getGates().find((g) => g.id === id);
  if (!g) notFound();
  return (
    <>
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
        <div className="actions">
          {g.manifest ? (
            <Link href={"/flash?gate=" + g.id} className="btn primary">
              Flash this Gate ↗
            </Link>
          ) : (
            <span>Firmware build pending</span>
          )}
          <a
            className="btn"
            href={
              "https://github.com/Utzel-Butzel/OpenGate/tree/main/gates/" + id
            }
          >
            View source ↗
          </a>
        </div>
      </div>
      <section className="panel detail">
        <GateIcon category={g.category} />
        {[
          ["Required hardware", g.hardware],
          ["Setup", g.instructions],
          ["Test on your bench", g.testPlan],
        ].map(([label, body]) => (
          <div key={label}>
            <h3>{label}</h3>
            <p>{body}</p>
          </div>
        ))}
      </section>
    </>
  );
}
