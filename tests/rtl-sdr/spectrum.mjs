import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import { runInNewContext } from "node:vm";

// Run the actual browser FFT with complex tones on either side of the center.
const page = readFileSync("gates/rtl-sdr/components/rtl_radio/page.h", "utf8");
const script = page.split("<script>")[1].split("</script>")[0];
const fft = runInNewContext(script.slice(script.indexOf("const n=512"), script.indexOf("function draw")) + "spectrum");
for (const offset of [-120, 0, 64]) {
  const iq = Uint8Array.from({ length: 1024 }, (_, i) =>
    Math.round(127.5 + 110 * Math.cos(2 * Math.PI * offset * (i >> 1) / 512 - (i % 2) * Math.PI / 2)));
  const bins = fft(iq);
  assert.equal(bins.indexOf(Math.max(...bins)), 256 + offset);
}
console.log("Browser spectrum tests passed.");
