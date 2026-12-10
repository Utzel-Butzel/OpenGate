import { getGates } from "../../lib/catalog.mjs";
import Flasher from "../../components/Flasher";
export const metadata = { title: "Browser flasher" };
export default async function Page({ searchParams }) {
  const { gate } = await searchParams;
  return (
    <>
      <div className="pagehead">
        <div className="eyebrow">Firmware installation</div>
        <h1>
          Browser flasher<span>.</span>
        </h1>
        <p className="lead">
          Connect your ESP32-S3 by USB and install a Gate directly from your
          browser.
        </p>
      </div>
      <Flasher gates={getGates().filter((g) => g.manifest)} initial={gate} />
    </>
  );
}
