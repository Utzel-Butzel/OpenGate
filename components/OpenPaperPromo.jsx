import Image from "next/image";
import Arrow from "./Arrow";
import styles from "./OpenPaperPromo.module.css";

const campaign = "utm_source=opengate&utm_medium=referral&utm_campaign=openpaper";
const product = "https://paperlesspaper.de/en/openpaper-l";
const apiGuide = "https://docs.paperlesspaper.de/api-guide/getting-started";

export default function OpenPaperPromo() {
  return (
    <aside className={styles.promo} aria-labelledby="openpaper-heading">
      <a
        className={styles.frame}
        href={`${product}?${campaign}&utm_content=homepage_frame`}
        rel="sponsored"
      >
        <Image
          src="/images/partners/openpaper-weather.svg"
          width={560}
          height={667}
          unoptimized
          alt="Explore OpenPaper by paperlesspaper, shown with a weather dashboard"
        />
      </a>
      <div>
        <span className="eyebrow">Another open-source project from our team</span>
        <h2 id="openpaper-heading">What if your picture frame had an API?</h2>
        <p className={styles.description}>
          Meet OpenPaper, a wireless e‑paper frame for your photos and dashboards.
          Connect Home Assistant or build your own integration with our open API.
        </p>
        <div className={styles.actions}>
          <a
            className="btn primary"
            href={`${product}?${campaign}&utm_content=homepage_cta`}
            rel="sponsored"
          >
            Explore OpenPaper <Arrow />
          </a>
          <a className={styles.docs} href={`${apiGuide}?${campaign}&utm_content=homepage_api`}>
            See the API docs <Arrow external />
          </a>
        </div>
        <small>Every frame sold helps us build and share more open-source projects.</small>
      </div>
    </aside>
  );
}
