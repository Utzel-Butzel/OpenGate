## Adding a Gate

Create a matching product cover in the same change as every new Gate. Find a clear photograph of the exact device, preferably from the manufacturer. For a generic Gate, use an identified representative product. Use the shared prompt in `design/gate-cover-prompts.md` with the product name and the photo as an image input. With Codex, use the built-in ImageGen tool and check the result against the photograph. Preserve the reference angle and visible hardware details.

Save the square 1024 × 1024 WebP in `public/images/gates/<id>/cover.webp`. Record the product name and direct HTTPS photo URL as `product` and `referenceUrl` in `public/images/gates/<id>/reference.json`. Gate Studio performs these steps on submission. For command-line authoring, `npm run cover -- <id> [photo-url]` uses the same prompt and writes both files. Run `npm run check:gates` before finishing.

<!-- BEGIN:nextjs-agent-rules -->

## This is NOT the Next.js you know

This version has breaking changes — APIs, conventions, and file structure may all differ from your training data. Read the relevant guide in `node_modules/next/dist/docs/` (resolved from this file's directory; in monorepos the `next` package may not be visible from the repo root) before writing any code. Heed deprecation notices.

This block is written and re-added by `next dev` — verify at `node_modules/next/dist/server/lib/generate-agent-files.js`. Removing it from a diff only re-creates the uncommitted change; committing it with your work keeps the tree clean.

<!-- END:nextjs-agent-rules -->

<!-- BEGIN:nextjs-agent-upgrade -->

## Next.js upgrade reminders

Upgrade reminders emitted by this project's installed Next.js CLI during `next dev` or `next build` are part of the `experimental.agentUpgrade` workflow. Follow these reminders' instructions while respecting user instructions declining upgrades.

<!-- END:nextjs-agent-upgrade -->
