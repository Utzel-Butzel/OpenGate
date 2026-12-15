import { mkdir } from "node:fs/promises";
import opentype from "opentype.js";
import sharp from "sharp";
import { getGates } from "../lib/catalog.mjs";

// Draw Figtree outlines so Linux builds don't depend on system fonts.
const font = (weight) => opentype.loadSync(
  `node_modules/@fontsource/figtree/files/figtree-latin-${weight}-normal.woff`,
);
const bold = font(800);
const medium = font(600);
const ink = "#002e3e";
const blue = "#007ba2";
const sky = "#18bcf2";
function text(value, x, y, size, color = ink, face = bold) {
  const d = face.getPath(value, x, y, size, { tracking: -28 }).toPathData(2);
  return `<path fill="${color}" d="${d}"/>`;
}
const svg = (content) => Buffer.from(
  `<svg xmlns="http://www.w3.org/2000/svg" width="1200" height="630">${content}</svg>`,
);
const brand = `
  <path d="M75 110V70h39v13M88 110V83h15v27m0-14h14v14" stroke="${sky}" stroke-linejoin="round" fill="none" stroke-width="7"/>
  ${text("OpenGate", 132, 105, 42)}
`;
const background = (dotCenter) => svg(`
  <defs>
    <linearGradient id="wash" x1="0%" y1="0%" x2="95%" y2="10%">
      <stop stop-color="#f8fbfd"/><stop offset="1" stop-color="#dff5ff"/>
    </linearGradient>
    <pattern id="dots" width="16" height="16" patternUnits="userSpaceOnUse">
      <circle cx="4" cy="4" r="2" fill="#79d2ef"/>
    </pattern>
  </defs>
  <rect width="1200" height="630" fill="url(#wash)"/>
  <circle cx="${dotCenter}" cy="321" r="432" fill="url(#dots)" opacity=".6"/>
`);

// Freeze the home page's label printer at the end of its print cycle.
const printer = { left: 665, top: 170, width: 480, height: 320 };
const label = `<g transform="translate(${printer.left} ${printer.top}) scale(${printer.width / 1536})" fill="${ink}">
  <circle cx="423" cy="418" r="16"/><circle cx="719" cy="418" r="16"/>
  <path d="M251 531H891 Q915 646 924 904 Q747 923 570 911 T217 906 Q226 646 251 531Z"
        fill="#fffdf5" stroke="${ink}" stroke-width="8" stroke-linejoin="round"/>
  ${text("I HAVE", 396, 676, 114)}
  ${text("WI-FI NOW.", 274, 783, 114)}
  <path d="M339 839h464" stroke="${ink}" stroke-width="38"
        stroke-dasharray="5 6 3 6 10 4 3 3 7 8 4 5 8 3 3 5 4 3 11 5 3 6 6 3"/>
</g>
<g transform="translate(1044 150) rotate(13)" fill="none" stroke="${blue}" stroke-width="11" stroke-linecap="round">
  <path d="M-50 0 Q0 -42 50 0 M-28 23 Q0 0 28 23"/>
  <circle cy="46" r="8" fill="${blue}" stroke="none"/>
</g>`;

const pages = [
  ["library", "Find a Gate", "for your device.", "Explore the firmware library.", "ql-printer-cutout.webp"],
  ["flash", "Browser", "flasher.", "Install firmware on your ESP32-S3.", "gates/opengate-base-v2.webp"],
  ["studio", "Create a new", "Connector", "Create and test a Gate with your AI assistant.", "foot-switch-cutout.webp"],
];

await mkdir("public/social/gates", { recursive: true });
async function render(path, src, overlay, { left, top, width, height }, white) {
  const device = await sharp("public/images/" + src)
    .resize(width, height, { fit: "contain", background: "#ffffff00" })
    .png().toBuffer();
  const canvas = white
    ? sharp({ create: { width: 1200, height: 630, channels: 3, background: "#fff" } })
    : sharp(background(path === "home" ? 1100 : 978));
  await canvas.composite([
    { input: device, left, top, blend: white ? "multiply" : "over" },
    { input: svg(brand + overlay) },
  ]).jpeg({ quality: 91, chromaSubsampling: "4:4:4" }).toFile(`public/social/${path}.jpg`);
}

const slogan = text("Give hardware", 70, 315, 90) + text("a second life", 70, 409, 90, blue);
await render("home", "label-printer-cutout.webp", slogan + label, printer);

const square = { left: 630, top: 35, width: 560, height: 560 };
for (const [id, first, second, caption, src] of pages) {
  const board = id === "flash";
  const size = Math.min(80, 50200 / bold.getAdvanceWidth(first, 100), 50200 / bold.getAdvanceWidth(second, 100));
  const title = text(first, 70, 300, size) + text(second, 70, 390, size, blue);
  const note = text(caption, 72, 507, 25, "#365968", medium);
  await render(id, src, title + note,
    board ? square : { left: 570, top: 139, width: 576, height: 384 }, board);
}

function headline(name) {
  for (let size = 76; size >= 24; size -= 2) {
    const lines = [];
    let line = "";
    const fits = (s) => bold.getAdvanceWidth(s, size) <= 545;
    for (const word of name.split(/\s+/)) {
      if (line && !fits(line + " " + word)) {
        lines.push(line);
        line = "";
      }
      line = line ? line + " " + word : word;
    }
    lines.push(line);
    if (lines.length <= 3 && lines.every(fits))
      return lines.map((s, i) => text(s, 70, 325 + (i - (lines.length - 1) / 2) * size * 1.08, size)).join("");
  }
  return text(name, 70, 325, 53000 / bold.getAdvanceWidth(name, 100));
}
for (const gate of getGates()) {
  const footer = text(gate.category + "   /   ESP32-S3", 72, 537, 30, blue, medium);
  await render("gates/" + gate.id, gate.cover.src.slice("/images/".length),
    headline(gate.name) + footer, square, true);
}
