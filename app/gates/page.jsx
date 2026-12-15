import { libraryMetadata } from "../../lib/metadata.mjs";
import { getGates } from "../../lib/catalog.mjs";
import Library from "../../components/Library";
export const metadata = libraryMetadata;
export default function Page() {
  const gates = getGates().map(({ id, name, category, summary, hardware, cover, devices, technologies }) => ({
    id, name, category, summary, hardware, cover, devices,
    technologies: technologies.map(({ label, qualifier }) => ({ label, qualifier })),
  }));
  return (
    <>
      <div className="pagehead">
        <h1>Supported devices</h1>
      </div>
      <Library gates={gates} />
    </>
  );
}
