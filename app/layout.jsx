import Link from "next/link";
import "@fontsource-variable/manrope";
import "@fontsource/ibm-plex-mono/500.css";
import "./style.css";
export const metadata = {
  title: {
    default: "OpenGate — Give hardware a second life",
    template: "%s · OpenGate",
  },
  description:
    "Discover, flash and create firmware for a programmable hardware adapter.",
};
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
              <Link href="/gates">Gate library</Link>
              <Link href="/flash">Flasher</Link>
              <Link href="/studio">Gate Studio</Link>
            </div>
            <a className="repo" href="https://github.com/Utzel-Butzel/OpenGate">
              GitHub ↗
            </a>
          </nav>
        </header>
        <main>{children}</main>
        <footer>
          <Brand />
          <span>Programmable hardware adapter</span>
          <Link href="/gates">Explore Gates ↗</Link>
        </footer>
      </body>
    </html>
  );
}
