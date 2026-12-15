import Image from "next/image";
import Link from "next/link";
import Arrow from "../components/Arrow";
import FooterTagline from "../components/FooterTagline";
import "@fontsource-variable/figtree";
import "./style.css";
import { homeMetadata, site } from "../lib/metadata.mjs";

export const metadata = { metadataBase: new URL(site), ...homeMetadata };

export function Brand() {
  return (
    <span className="brand">
      <svg aria-hidden="true" viewBox="0 0 36 36">
        <path
          d="M5 30V6h23v8M13 30V14h9v16M22 30h9V18"
          fill="none"
          stroke="currentColor"
          strokeWidth="4"
          strokeLinejoin="round"
        />
      </svg>
      OpenGate
    </span>
  );
}
export default function Layout({ children }) {
  return (
    <html lang="en">
      <body>
        <header>
          <nav>
            <Link href="/" aria-label="OpenGate home">
              <Brand />
            </Link>
            <div className="links">
              <Link href="/gates">Library</Link>
              <Link href="/flash">Flasher</Link>
              <Link href="/studio">Studio</Link>
            </div>
            <a className="repo" href="https://github.com/Utzel-Butzel/OpenGate">
              <svg aria-hidden="true" width="24" height="24" viewBox="0 0 24 24" fill="currentColor">
                <path d="M10.226 17.284c-2.965-.36-5.054-2.493-5.054-5.256 0-1.123.404-2.336 1.078-3.144-.292-.741-.247-2.314.09-2.965.898-.112 2.111.36 2.83 1.01.853-.269 1.752-.404 2.853-.404 1.1 0 1.999.135 2.807.382.696-.629 1.932-1.1 2.83-.988.315.606.36 2.179.067 2.942.72.854 1.101 2 1.101 3.167 0 2.763-2.089 4.852-5.098 5.234.763.494 1.28 1.572 1.28 2.807v2.336c0 .674.561 1.056 1.235.786 4.066-1.55 7.255-5.615 7.255-10.646C23.5 6.188 18.334 1 11.978 1 5.62 1 .5 6.188.5 12.545c0 4.986 3.167 9.12 7.435 10.669.606.225 1.19-.18 1.19-.786V20.63a2.9 2.9 0 0 1-1.078.224c-1.483 0-2.359-.808-2.987-2.313-.247-.607-.517-.966-1.034-1.033-.27-.023-.359-.135-.359-.27 0-.27.45-.471.898-.471.652 0 1.213.404 1.797 1.235.45.651.921.943 1.483.943.561 0 .92-.202 1.437-.719.382-.381.674-.718.944-.943" />
              </svg>
              View on GitHub
            </a>
          </nav>
        </header>
        <main>{children}</main>
        <footer>
          <section className="partners" aria-labelledby="partners-heading">
            <h2 id="partners-heading">Brought to you by</h2>
            <div className="partner-logos">
              <a href="https://wirewire.de/">
                <Image src="/images/partners/wirewire.svg" alt="wirewire" width={148} height={28} />
              </a>
              <a href="https://polyxo.de/">
                <Image src="/images/partners/polyxo.svg" alt="Polyxo" width={126} height={36} />
              </a>
              <a href="https://paperlesspaper.de/">
                <Image src="/images/partners/paperlesspaper.svg" alt="paperlesspaper" width={101} height={30} />
              </a>
            </div>
          </section>
          <div className="footer-links">
            <Brand />
            <FooterTagline />
            <Link href="/gates">Explore Gates <Arrow /></Link>
          </div>
        </footer>
      </body>
    </html>
  );
}
