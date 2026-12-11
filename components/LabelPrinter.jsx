"use client";

import Image from "next/image";
import { useEffect, useRef, useState } from "react";
import styles from "./LabelPrinter.module.css";

const slotCurve = "M100 505 Q571 587 1042 505 V1600 H100";

export default function LabelPrinter() {
  const printer = useRef(null);
  const [loaded, setLoaded] = useState(false);
  const [printing, setPrinting] = useState(false);

  useEffect(() => {
    if (!loaded) return;
    const observer = new IntersectionObserver(([entry]) => {
      setPrinting(entry.isIntersecting);
    });
    observer.observe(printer.current);
    return () => observer.disconnect();
  }, [loaded]);

  return (
    <figure ref={printer} className={styles.printer} data-printing={printing}>
      <Image
        src="/images/label-printer-cutout.webp"
        alt="A smiling vintage label printer connected to OpenGate prints “I HAVE WI-FI NOW.”"
        width={1536}
        height={1024}
        sizes="(max-width: 750px) 90vw, (max-width: 1280px) 43vw, 550px"
        preload
        onLoad={() => setLoaded(true)}
      />
      {/* Match the paper opening and indicator to the illustration's pixel coordinates. */}
      <svg
        className={styles.overlay}
        viewBox="0 0 1536 1024"
        preserveAspectRatio="xMidYMin meet"
        aria-hidden="true"
      >
        <defs>
          {/* One curve shapes both the inked slot and the edge where the paper emerges. */}
          <clipPath id="slot-width">
            <rect x="167" y="460" width="808" height="140" />
          </clipPath>
          <clipPath id="printer-slot">
            <path className={styles.slot} d={slotCurve} />
          </clipPath>
        </defs>
        {/* Mask the illustrated controls and place the working pair beside the paper. */}
        <rect x="848" y="376" width="166" height="70" rx="12" fill="#feedd2" />
        <g transform="translate(949 688)">
          <rect x="23" y="-19" width="65" height="38" rx="6" fill="currentColor" />
          <rect x="27" y="-15" width="56" height="27" rx="3" fill="#f57b22" stroke="#fff4dd" strokeWidth="2" />
          <path d="M31 5V-10H71" fill="none" stroke="white" strokeWidth="2.5" strokeLinecap="round" />
          <circle r="12" fill="#388744" stroke="currentColor" strokeWidth="4" />
          <g className={styles.led}>
            <circle r="10" fill="#a5ff48" />
            <path d="M-21 0h-11 M-15-15l-9-9 M0-21v-12 M-15 15l-9 9 M0 21v12"
              stroke="currentColor" strokeWidth="5" strokeLinecap="round" />
          </g>
          <circle cx="-3" cy="-3" r="2.5" fill="white" />
        </g>
        <g className={styles.eyes} fill="currentColor">
          <circle cx="423" cy="418" r="15" />
          <circle cx="719" cy="418" r="15" />
        </g>
        {/* Cover the straight printed outline, retaining the casing seams at each end. */}
        <rect x="148" y="479" width="846" height="101" fill="#feedd2" />
        <path d="M146 546H169 M973 545H996" stroke="currentColor" strokeWidth="7" />
        <path
          className={styles.frame}
          d="M170 474 Q571 534 972 474 Q988 472 988 488 V542 Q988 556 972 558 Q571 618 170 558 Q154 556 154 542 V488 Q154 472 170 474Z"
          fill="#feedd2" stroke="currentColor" strokeWidth="5"
        />
        <g clipPath="url(#slot-width)">
          <path className={styles.slot} d={slotCurve} fill="none" stroke="currentColor" strokeWidth="36" />
        </g>
        <g clipPath="url(#printer-slot)">
          <g className={styles.feed}>
            <path
              d="M251 531H891 Q915 646 924 904 Q747 923 570 911 T217 906 Q226 646 251 531Z"
              fill="#fffdf5" stroke="currentColor" strokeWidth="8" strokeLinejoin="round"
            />
            <g fill="currentColor" textAnchor="middle">
              <text x="571" y="676" textLength="359" lengthAdjust="spacingAndGlyphs">I HAVE</text>
              <text x="571" y="780" textLength="598" lengthAdjust="spacingAndGlyphs">WI-FI NOW.</text>
              <path d="M339 839h464" stroke="currentColor" strokeWidth="38"
                strokeDasharray="5 6 3 6 10 4 3 3 7 8 4 5 8 3 3 5 4 3 11 5 3 6 6 3" />
            </g>
          </g>
        </g>
      </svg>
    </figure>
  );
}
