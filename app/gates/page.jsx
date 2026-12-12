import { libraryMetadata } from "../../lib/metadata.mjs";
import { getGates } from "../../lib/catalog.mjs";
import Library from "../../components/Library";
export const metadata = libraryMetadata;
export default function Page() {
  return (
    <>
      <div className="pagehead">
        <div className="eyebrow">Firmware library</div>
        <h1>
          Available Gates<span>.</span>
        </h1>
      </div>
      <Library gates={getGates()} />
    </>
  );
}
