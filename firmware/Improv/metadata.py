"""Use the Gate's release identity for Improv device information."""
import json
from pathlib import Path

Import("env")
gate = json.loads((Path(env["PROJECT_DIR"]) / "gate.json").read_text())
env.Append(CPPDEFINES=[("GATE_NAME", env.StringifyMacro(gate["name"])),
                       ("GATE_VERSION", env.StringifyMacro(gate["version"]))])
