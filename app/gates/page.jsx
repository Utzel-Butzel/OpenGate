import { getGates } from "../../lib/catalog.mjs";
import Library from "../../components/Library";
export const metadata = { title: "Gate library" };
export default function Page() {
  return (
    <>
      <div className="pagehead">
        <div className="eyebrow">Firmware library</div>
        <h1>
          Available Gates<span>.</span>
        </h1>
        <p className="lead">
          Find firmware for your hardware. Each Gate includes source code, setup
          instructions and a test plan.
        </p>
      </div>
      <Library gates={getGates()} />
    </>
  );
}
