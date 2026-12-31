from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parent
out = Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=False)
vc = Path(os.environ["VCToolsInstallDir"])
sdk = Path(os.environ["WindowsSdkDir"])
version = "10.0.28000.0"
if os.environ.get("WindowsSDKVersion", "").rstrip("\\/") != version:
    raise SystemExit("Use the x64 Visual Studio shell with Windows SDK " + version)
env = os.environ.copy()
env["PATH"] = str(vc / "bin/Hostx64/x64") + ";" + env["PATH"]
env["INCLUDE"] = ";".join(str(path) for path in (
    vc / "include", *(sdk / "Include" / version / name for name in ("ucrt", "shared", "um"))))
env["LIB"] = ";".join(str(path) for path in (
    vc / "lib/x64", *(sdk / "Lib" / version / name / "x64" for name in ("ucrt", "um"))))
flags = json.loads((root / "profile-flags.json").read_text(encoding="utf-8"))
defines = [argument for flag in flags for argument in ("--define", flag[2:])]
provider = out / "provider"
subprocess.run([sys.executable, str(root / "build.py"), "--out", str(provider), *defines],
               cwd=root, env=env, check=True)
standalone = out / "standalone"
standalone.mkdir()
tools = {"CL": shutil.which("cl.exe"), "LINK": shutil.which("link.exe")}
assert all(tools.values())
values = {"{SOURCE}": str(root), "{BUILD}": str(provider),
          "{STANDALONE}": str(standalone), **{"{" + key + "}": value for key, value in tools.items()}}
commands = json.loads((root / "link-commands.json").read_text(encoding="utf-8"))
assert set(commands) == {"1", "2"}
for key in ("1", "2"):
    command = [argument for original in commands[key]
               for argument in [__import__("functools").reduce(
                   lambda text, item: text.replace(*item), values.items(), original)]]
    subprocess.run(command, cwd=provider, env=env, check=True)
dll = standalone / "eif-standalone.dll"
actual = sha256(dll.read_bytes()).hexdigest()
expected = "20ec3a26f0423079effb7f881edee9fa78b746b5fdb544491d3f304e31ba6b06"
result = {"selected_sha256": expected, "rebuilt_sha256": actual,
          "byte_identical": actual == expected, "commands": ["1", "2"]}
(out / "RESULT.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
print(json.dumps(result, indent=2))
if actual != expected:
    raise SystemExit("Standalone rebuild differs from the selected V1-tested DLL")
