# Build a Gate with your own assistant

Open **Studio**. You can describe a device, copy the instructions and import a JSON draft without a Studio key. Your assistant may send source and serial data to its provider. Keep passwords, tokens and sensitive device data out of the conversation.

## First use

1. Choose your assistant. For a browser chat, choose **Other chat** and skip local setup.
2. Expand **Set up**. Claude Desktop can install the downloaded `.mcpb` extension directly. ChatGPT Desktop on a local Codex host, Codex and Claude Code use the standalone `opengate.cjs` with Node.js 22 or 24. Follow the command or settings shown in Studio. Keep the file at the registered path and restart your assistant.
3. For local builds install [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html). The server checks the default PlatformIO virtual environment and then looks for `pio` on PATH. The first build may download a toolchain. Increase your client's tool timeout to five minutes if necessary.
4. Ask the assistant to “use OpenGate to find examples for a USB barcode scanner.” It should be able to search the bundled catalog even without a board. The [OpenGate skill](../mcp/SKILL.md) is already included as server instructions.

## Create and test

Describe the model and expected result in Studio, select **Copy instructions** and paste into your assistant. For example, “I have a USB barcode scanner that sends Enter after each scan. Show the most recent scan on a local web page and print a line on the serial console for each scan.”

Review the wiring and firmware before compiling. The MCP server creates a temporary PlatformIO project with a fixed build configuration. This is a local compiler, not a sandbox. Only build code you trust. Studio accepts a single Arduino source file with bundled libraries. Some catalog examples use extra drivers and need adaptation.

Connect the ESP32-S3 through its USB-to-UART port and close other serial monitors. Tell your assistant which port to use. Check the port and revision in the confirmation form before accepting. Flashing replaces the installed firmware. If your client lacks MCP confirmation forms, export the project and use PlatformIO manually.

After flashing, ask the assistant to listen for a specific line and trigger the device event during the listening window. Serial capture is limited to 8 KiB and 30 seconds at 115200 baud. A match checks that event only. Complete the full physical test plan before confirming hardware verification.

## Save and share

Ask for an export before ending the session. Drafts are held in memory. Each export creates a new folder under `~/OpenGate` with a PlatformIO project and **`<id>.json`** for Studio. Import that file, not the project's `gate.json`, which only contains metadata. For browser chats use **Paste JSON instead**.

Studio validates the draft locally. The optional report records the last completed stage. A SHA-256 digest binds the report to the metadata, firmware and build settings. Contributor reports are self-reported, not independently certified. Changing the draft requires a new report. No serial log is published.

## Contribute a draft pull request

When the Gate is ready the assistant asks whether to keep it private or share it, which submission method to use and whether to credit a public display name. Leave the name blank for no additional credit. A supplied name appears in the PR and in the catalog after acceptance. Review code and metadata for secrets before publishing. Both routes target `Utzel-Butzel/OpenGate`.

### Submit via OpenGate

In **Share your Gate**, import the JSON and choose **Submit via OpenGate**. Check the preview and cover options. Confirm the public contents and select **Submit Gate**. The GitHub App opens a draft PR and returns its number and link. Save the number for follow-up. Anyone can view the PR on GitHub. You do not need a GitHub account.

In an MCP client, `submission_options` checks availability without sending the draft. After confirmation, `submit_to_opengate` sends the current revision, its test status, optional credit and photo information. If automatic covers are enabled, the server can find the photo and generate the cover. Otherwise use `submit_gate` to prepare a local kit, add the cover and reference, then call `submit_to_opengate` with `useKitCover` enabled. If your client cannot request confirmation, use the browser form instead.

### Use my GitHub account

Your account is visible even if you leave the display name blank. Choose **Download PR kit** to get the source, metadata, optional report and credit, proposed PR text and cover instructions. Use **Copy PR instructions** with a coding assistant or follow `CONTRIBUTE.md`. After adding the product cover and running `npm run check:gates`, push the suggested branch to your fork, enter the fork owner and open the prefilled GitHub form. Choose **Create draft pull request** on GitHub.

For assisted publishing, install the [GitHub CLI](https://cli.github.com/) and sign in locally with `gh auth login`. The MCP tool `submit_gate` prepares the kit locally. After review and confirmation, `publish_gate` uses that account to create a fork if necessary, push a dedicated branch and open a draft PR. Never enter credentials in chat.

See [server setup](submission-setup.md) for the GitHub App installation.

The assistant logos are from [Lobe Icons](https://github.com/lobehub/lobe-icons) under the [MIT license](../public/images/assistants/LICENSE).

## Development

Run `npm run mcp:build` after changing the MCP, skill or example catalog. This also runs before `npm run dev` and `npm run build`. The generated downloads live in `public/studio/`. Refresh installed copies to pick up changes.

For a local checkout, register the standalone server directly from the repository root.

```sh
npm run mcp:build
codex mcp add opengate -- node "$PWD/public/studio/opengate.cjs"
# Or for Claude Code
claude mcp add --transport stdio --scope user opengate -- node "$PWD/public/studio/opengate.cjs"
```

Run `npm test` to check imports, packaging, simulated hardware and PR generation. The simulated serial and upload tests use POSIX fixtures. Run `npm run check:gates` before contributing a Gate.
