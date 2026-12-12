import { execFile } from "node:child_process";
import { existsSync } from "node:fs";
import { mkdir, mkdtemp, rm, writeFile } from "node:fs/promises";
import { homedir, tmpdir } from "node:os";
import { join } from "node:path";
import { promisify } from "node:util";
import { platformConfig } from "../lib/draft.mjs";

const execute = promisify(execFile);
const windows = process.platform === "win32";
const bin = join(homedir(), ".platformio", "penv", windows ? "Scripts" : "bin");
const local = join(bin, windows ? "pio.exe" : "pio");
const pio = existsSync(local) ? local : "pio";

async function run(command, args, cwd, signal, timeout = 300000) {
  try {
    const { stdout } = await execute(command, args, {
      cwd,
      timeout,
      signal,
      maxBuffer: 2 ** 22,
      windowsHide: true,
      env: {
        ...Object.fromEntries(
          Object.entries(process.env).filter(([key]) =>
            /^(PATH|HOME|USER|USERPROFILE|LANG|TMPDIR|TEMP|TMP|APPDATA|LOCALAPPDATA|SYSTEMROOT|WINDIR|COMSPEC|PATHEXT|PLATFORMIO_CORE_DIR)$/i.test(
              key,
            ),
          ),
        ),
        PLATFORMIO_SETTING_ENABLE_TELEMETRY: "no",
        PLATFORMIO_SETTING_CHECK_PLATFORMIO_INTERVAL: "0",
      },
    });
    return stdout;
  } catch (error) {
    if (error.code === "ENOENT")
      throw Error(
        "Install PlatformIO Core and make pio available on PATH, then restart the assistant.",
      );
    throw Error(
      [error.message.split("\n")[0], error.stdout, error.stderr]
        .join("\n")
        .slice(-5000),
    );
  }
}

export async function writeProject(dir, { gate, source }) {
  await mkdir(join(dir, "src"));
  await writeFile(join(dir, "platformio.ini"), platformConfig);
  await writeFile(join(dir, "gate.json"), JSON.stringify(gate, null, 2) + "\n");
  await writeFile(join(dir, "src", "main.cpp"), source.trim() + "\n");
}

export async function buildProject(draft, port, signal) {
  // Never run an assistant-provided build configuration or an existing project.
  const cwd = await mkdtemp(join(tmpdir(), "opengate-"));
  try {
    await writeProject(cwd, draft);
    const args = ["run"];
    if (port) args.push("--target", "upload", "--upload-port", port);
    const log = await run(pio, args, cwd, signal);
    return log.slice(-1500);
  } finally {
    await rm(cwd, { recursive: true, force: true });
  }
}

export async function listBoards(signal) {
  const raw = await run(
    pio,
    ["device", "list", "--json-output"],
    tmpdir(),
    signal,
    30000,
  );
  return JSON.parse(raw)
    .filter(({ port }) => /^(COM\d+|\/dev\/(cu\.|tty)[\w.-]+)$/.test(port))
    .map(({ port, description }) => ({ port, description }));
}

const reader = `import serial, sys, time
port, seconds = sys.argv[1:]
with serial.Serial(port, 115200, timeout=0.15) as stream:
    end = time.monotonic() + int(seconds)
    data = bytearray()
    while len(data) < 8192 and time.monotonic() < end:
        data.extend(stream.read(256))
    sys.stdout.buffer.write(data[:8192])`;

export async function readSerial(port, seconds, signal) {
  let python = join(bin, windows ? "python.exe" : "python");
  if (!existsSync(python)) {
    const info = await run(
      pio,
      ["system", "info", "--json-output"],
      tmpdir(),
      signal,
      30000,
    );
    python = JSON.parse(info).python_exe.value;
  }
  return run(
    python,
    ["-I", "-c", reader, port, String(seconds)],
    tmpdir(),
    signal,
    (seconds + 5) * 1000,
  );
}
