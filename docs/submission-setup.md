# Enable direct submissions

OpenGate accepts a Gate from the browser or a local MCP client and opens a **draft pull request** in `Utzel-Butzel/OpenGate`. The app installation is the PR author. Contributors need no GitHub account. The personal GitHub route works without this setup. Both methods create public contributions.

## One-time setup for the repository owner

1. From the repository root run `npm run setup:submissions`. Open the printed local link within 30 minutes while signed in as the GitHub account that owns OpenGate.
2. Select **Continue to GitHub** and review the private app registration. Approve only read and write access to contents and pull requests. The [GitHub App manifest flow](https://docs.github.com/en/apps/sharing-github-apps/registering-a-github-app-from-a-manifest) returns the app credentials to the local helper. It writes them to a new `.env.local` with owner-only permissions. If that file exists, it uses `.env.opengate-app.local` instead. Merge the new variables into your existing `.env.local` in that case. Keep both files out of source control.
3. Follow the returned installation link. Select **Only select repositories** and grant access to **OpenGate**. If the callback is interrupted, check [your GitHub Apps](https://github.com/settings/apps) before creating another one.
4. Restart the website for local use. For production, review the limits below, set the three variables below in the server's production environment and deploy. Keep the private key in secret storage. Never put it in a client bundle or a chat.
5. Check `GET /api/submissions` for `enabled`, `autoCover` and the target repository. This reports local configuration only. A real submission requires a working App installation and creates a draft PR.

### Existing app or manual setup

Use an installed [GitHub App](https://docs.github.com/en/apps/creating-github-apps/authenticating-with-a-github-app/generating-an-installation-access-token-for-a-github-app) with the permissions above. The server discovers the installation and requests a repository-scoped token. The public route never uses the operator's personal GitHub token.

| Server variable | Value |
| --- | --- |
| `OPENGATE_APP_ID` | Numeric GitHub App ID |
| `OPENGATE_APP_PRIVATE_KEY` | PEM private key, with real newlines or literal backslash-n separators |
| `OPENGATE_PUBLIC_SUBMISSIONS` | Set to `1` to enable, unset or set to `0` to stop accepting submissions |
| `OPENAI_API_KEY` | Optional. Enables server-side photo search and cover generation. Without it a prepared cover is required. |

The local MCP server uses `https://opengate.polyxo.de`. For a local test set `OPENGATE_STUDIO_URL=http://127.0.0.1:3281` in its launch environment. This only changes the submission service. Never point it at an untrusted host.

## Operations

- The public API validates the fixed Gate format, size, cover and optional test report. It never builds or runs submitted firmware. Review source, photo match and physical test claims before merging. Treat new branches as untrusted, including in CI.
- Requests accept a JSON body up to 3 MB. Prepared WebP covers require a public HTTPS photo reference, an identified product and a 1024 × 1024 still image up to 2 MB. Uploaded covers are decoded and re-encoded to strip metadata.
- Duplicate in-flight requests share work within one process. A content-derived branch lets retries find an existing PR. The in-memory limit of 12 attempts per hour per instance and 3 per client IP on Vercel is a backstop. Before creating a new PR the app also checks the latest 100 PRs for 12 automated submissions in the last hour across instances. Concurrent requests can overlap. Use edge rate limiting for stricter controls and cap spending before enabling image generation.
- The API returns a PR link only after finding or opening a PR. It never merges or releases firmware. If the app is unavailable, the user keeps the draft and can select a personal PR explicitly.
