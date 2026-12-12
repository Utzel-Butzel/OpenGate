import test from "node:test";
import assert from "node:assert/strict";
import { getGates } from "../lib/catalog.mjs";
import { site, homeMetadata, libraryMetadata, flasherMetadata, studioMetadata, gateMetadata } from "../lib/metadata.mjs";

test("each shareable page has a canonical URL, large card and dedicated artwork", () => {
  const pages = [homeMetadata, libraryMetadata, flasherMetadata(), studioMetadata];
  for (const gate of getGates()) {
    const details = gateMetadata(gate);
    pages.push(details);
    if (gate.manifest) {
      const flash = flasherMetadata(gate);
      assert.equal(flash.openGraph.url, site + "/flash?gate=" + gate.id);
      assert.equal(flash.openGraph.images[0].url, details.openGraph.images[0].url);
    }
  }
  assert.equal(new Set(pages.map(p => p.openGraph.images[0].url)).size, pages.length);
  for (const { title, description, alternates, openGraph, twitter } of pages) {
    assert.equal(openGraph.url, alternates.canonical);
    assert.equal(new URL(openGraph.url).origin, site);
    assert.equal(openGraph.title, title.absolute);
    assert.equal(openGraph.description, description);
    assert.equal(twitter.card, "summary_large_image");
    const [image] = openGraph.images;
    assert.equal(new URL(image.url).origin, site);
    assert.equal(image.url, twitter.images[0].url);
    assert.ok(image.alt && image.width === 1200 && image.height === 630);
  }
});
