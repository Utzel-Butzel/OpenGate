# Contributing to OpenGate

[Gate Studio](https://opengate.polyxo.de/studio) works with [your own assistant](docs/local-studio.md). Keep your Gate private, submit through the OpenGate GitHub App without an account, or open a draft PR from your own GitHub fork. Both Studio and MCP support optional public credit and ask for confirmation before sharing. [Enable direct submissions](docs/submission-setup.md) with `npm run setup:submissions`.

## Add a Gate in the repository

Start with [OpenGate Base](gates/opengate-base/) and the [catalog schema](lib/catalog.mjs). Create `gates/<id>/gate.json` with the exact hardware, wiring, first-use instructions and a repeatable test. Add `platformio.ini` and `src/main.cpp`, or follow the [AirUSB ESPHome layout](gates/airusb-scanner/). Shared drivers live in [firmware/](firmware/).

If the firmware serves a web page, expose its data and actions through a local REST API. Document the methods, paths, required headers, JSON responses and a curl example in the `restApi` field of `gate.json`. Mark endpoints that only work during setup. See the [Bench Counter](gates/bench-counter/gate.json) and [Epson receipt printer](gates/epson-tmt20ii/gate.json) examples.

Describe how the device connects to the ESP32-S3 in [gate-connections.mjs](lib/gate-connections.mjs). Include any relevant pins and adapters. List the services the firmware exposes in [gate-technologies.mjs](lib/gate-technologies.mjs). Describe what each one does and flag any limits. The catalog adds Wi-Fi for Improv builds and a REST API badge for Gates with `restApi` documentation. For a new technology, add a matching [SVG icon](components/technology-icons.mjs).

Write a short, single-paragraph `summary`. The library renders Markdown in `gate.json`. Use bullets for `hardware` and numbered steps for `instructions` and `testPlan`. Give each test an expected result. Put commands, pins and network names in backticks. Use a blockquote for important limits or pending verification. See the [AirUSB scanner example](gates/airusb-scanner/gate.json).

## Add a cover

Include a cover in the same change. Run `npm run cover -- <id> [photo-url]` with `OPENAI_API_KEY` configured. Use a direct HTTPS photo of the exact device and the [shared prompt](design/gate-cover-prompts.md). For a generic Gate, identify the representative product you used. Compare the angle and hardware details with the photo. Commit the 1024 × 1024 WebP as `public/images/gates/<id>/cover.webp` alongside `reference.json` with `product` and `referenceUrl`.

## Tests and pull requests

Run `npm run check:gates` and open a pull request. Include the model, board variant, what you tested and any remaining hardware checks. A source-only Gate can appear in the library.

| Command | What it checks or builds |
| --- | --- |
| `npm run check:gates` | Catalog metadata, REST documentation for web interfaces, source paths, covers, examples and firmware manifest files |
| `tests/rest-api/run.sh` | Counter and printer HTTP handlers with simulated hardware |
| `node --test tests/gate-cover.test.mjs` | Cover generation and Studio submissions with mocked API calls |
| `npm run build` | Catalog validation and the production website |
| `npm run firmware -- opengate-base` | One board image and its source archive, using Python 3 and PlatformIO Core |

The [protocol tests](tests/) run on a host with a C++17 compiler. For example, run `sh tests/gnss/run.sh`. The P2015 suite also needs Python 3 and libcups. Build the parcel scale Gate before running its tests.

## Release firmware

Review the [licensing notes](LICENSING.md) for the Gate and its dependencies before publishing binaries. Include the corresponding source and preserve upstream notices.

To release reviewed firmware, increment the version for changed builds and run `npm run firmware -- <id>`. ESPHome builds require the Gate’s `requirements.txt` in an active Python virtual environment. Omitting the ID builds all Gates. Test the hardware and commit the source with `public/firmware/<id>/<version>/`. The flasher lists versions with a matching manifest.

## Operator tools

The cover command and the separate, access-controlled `POST /api/pulls` endpoint use [server configuration](.env.example). These settings are only needed for operator automation.

| Variable | Purpose |
| --- | --- |
| `OPENGATE_STUDIO_KEY` | Protects the operator endpoint via `x-studio-key`. Generate one with `openssl rand -hex 32`. |
| `OPENAI_API_KEY` | Product photo search and cover generation. |
| `OPENAI_MODEL` | Optional model override for photo search. |
| `GITHUB_TOKEN` | Fine-grained token limited to the target repo with read/write access to contents and pull requests, plus metadata read access. |
| `GITHUB_REPOSITORY` | Target repository. Defaults to `Utzel-Butzel/OpenGate`. Set this to your fork when applicable. |

Review the code, wiring and test plan before submitting. The operator endpoint includes the cover and reference with the source. It never compiles or runs proposed firmware. Maintainers review and package releases separately.
