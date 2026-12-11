import { getGates } from "../../lib/catalog.mjs";
import Flasher from "../../components/Flasher";
import styles from "../../components/Flasher.module.css";

export const metadata = { title: "Browser flasher" };

export default async function Page({ searchParams }) {
  const { gate } = await searchParams;
  return (
    <>
      <div className={`pagehead ${styles.heading}`}>
        <div>
          <div className="eyebrow">ESP32-S3</div>
          <h1>
            Browser flasher<span>.</span>
          </h1>
        </div>
        <p>
          <svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" aria-hidden="true">
            <rect x="4" y="4" width="16" height="13" rx="2" />
            <path d="M1 20h22" />
          </svg>
          Use Chrome or Edge on desktop.
        </p>
      </div>
      <Flasher gates={getGates().filter((g) => g.manifest)} initial={gate} />
    </>
  );
}
