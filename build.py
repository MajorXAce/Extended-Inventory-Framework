"""Build the private cold-start EIF provider with the pinned x64 toolchain."""
from argparse import ArgumentParser
from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import subprocess

root = Path(__file__).resolve().parent
SITE_ASM = "source/temporary_equip_sites.asm"
SITE_DEFINES = {"EIF_TMP_PREPICKUP", "EIF_EQUIPMENT_WHEEL"}
DROP_ASM = {"source/fixed_jmp_stubs.asm", "source/manual_drop_native.asm"}
DROP_DEFINES = {"EIF_MANUAL_DROP", "EIF_R765_HOST"}
PING_ASM = "source/ping_call.asm"
HOLSTER_ASM = "source/holster_bridge.asm"
RESTART_ASM = "source/samples_restart.asm"
JOIN_ASM = "source/join_held_bridge.asm"


def defined_macros(flags):
    """Read CL definition switches in command-line order."""
    macros = set()
    flags = iter(flags)
    for flag in flags:
        if flag[:2] not in ("/D", "-D", "/U", "-U"):
            continue
        name = (flag[2:] or next(flags, "")).partition("=")[0]
        if flag[1] == "D":
            macros.add(name)
        else:
            macros.discard(name)
    return macros


def digest(path):
    return sha256(path.read_bytes()).hexdigest()

def load(name):
    return json.loads((root/name).read_text(encoding="utf-8"))

def main():
    parser=ArgumentParser(description=__doc__)
    parser.add_argument("--out",type=Path,required=True,help="empty build output directory")
    parser.add_argument("--define",action="append",default=[],help="extra /D macro for a private configuration (stage addition)")
    args=parser.parse_args()
    out=args.out.resolve()
    out.mkdir(parents=True,exist_ok=True)
    if any(out.iterdir()):
        raise SystemExit(f"Output must be empty: {out}")
    spec=load("build-spec.json")
    c_defines = ["/D" + d for d in args.define]
    macros = defined_macros([*spec["c_flags"], *c_defines])
    has_sites = SITE_DEFINES <= macros
    observe = "EIF_TMP_OBSERVE" in macros
    pins = load("source-pins.json")
    if has_sites:
        headers = {"source/temporary_equip_gs_delegate.h", "source/temporary_equip_unwind_pins.h", "source/temporary_equip_relay_unwind.h"}
        if observe:
            headers.add("source/temporary_equip_observe.h")
        missing = sorted(headers - pins.keys())
        if missing:
            raise SystemExit("Missing provider source pins: " + ", ".join(missing))
    for name,pin in pins.items():
        if digest(root/name)!=pin:
            raise SystemExit(f"Provider source changed: {name}")
    for key in ("CL","_CL_","LINK","_LINK_"):
        if os.environ.get(key):
            raise SystemExit(f"Unexpected compiler override: {key}")
    if os.environ.get("WindowsSDKVersion","").rstrip("\\/") != spec["sdk_version"]:
        raise SystemExit(f"Expected Windows SDK {spec['sdk_version']} in an x64 developer shell")
    tools={}
    for key,exe in (("compiler","cl.exe"),("assembler","ml64.exe"),("linker","link.exe")):
        path=shutil.which(exe)
        if path is None or digest(Path(path))!=spec["tool_hashes"][key]:
            raise SystemExit(f"Wrong or missing {exe}; use the documented x64 toolchain")
        tools[key]=path
    records=[]
    def run(label,command):
        result=subprocess.run(command,cwd=out,capture_output=True,text=True,timeout=180)
        records.append(dict(label=label,args=command,exit=result.returncode,
                            stdout=result.stdout,stderr=result.stderr))
        (out/"build-receipt.json").write_text(json.dumps(records,indent=2)+"\n",encoding="utf-8")
        if result.returncode:
            raise SystemExit(result.stdout+result.stderr)

    asm_defines = []
    if observe:
        asm_defines.append("/DEIF_TMP_OBSERVE=1")
    if "EIF_ASTRA_LINKED_WINDOWS" in macros:
        asm_defines.append("/DEIF_ASTRA_LINKED_WINDOWS=1")

    if "EIF_DEFAULT_THROWABLE_WHEEL" in macros:
        asm_defines.append("/DEIF_DEFAULT_THROWABLE_WHEEL=1")

    objects=[]
    if "EIF_SLOT_TABLE_LAST_WEAPON" in macros:
        asm_defines.append("/DEIF_SLOT_TABLE_LAST_WEAPON=1")

    for name in spec["assembly"]:
        # Match temporary_equip_provider_sites.inc, which owns the C entries and GS delegate.
        if name == SITE_ASM and not has_sites:
            continue
        if name in DROP_ASM and not DROP_DEFINES <= macros:
            continue
        if name == PING_ASM and "EIF_PING_CARRIED" not in macros:
            continue
        if name == HOLSTER_ASM and "EIF_HOLSTER_POSITIONS" not in macros:
            continue
        if name == RESTART_ASM and "EIF_SAMPLES_RAGDOLL_RESTART" not in macros:
            continue
        if name == JOIN_ASM and "EIF_JOIN_HELD" not in macros:
            continue
        src=root/name
        target=out/(src.name+".obj")
        run(name,[tools["assembler"],*spec["asm_flags"],*asm_defines,"/Fo"+str(target),str(src)])
        objects.append(str(target))
    dll=out/"eif_split_provider_private.dll"
    run("provider compile and link",[
        tools["compiler"],*spec["c_flags"],*c_defines,"/I"+str(root/"source"),"/I"+str(root/"external/research"),
        "/FI"+str(root/"source/eif163_extra_selector.h"),"/LD",
        *(str(root/name) for name in spec["translation_units"]),*objects,"/Fe"+str(dll),
        "/link","/INCREMENTAL:NO","/CETCOMPAT","/MAP:"+str(dll.with_suffix(".map")),
        "user32.lib","kernel32.lib"])
    print(f"{dll} SHA-256 {digest(dll)}")

if __name__=="__main__":
    main()
