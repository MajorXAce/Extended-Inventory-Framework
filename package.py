"""Package a prebuilt private EIF provider for offline QA."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
from tempfile import NamedTemporaryFile
from zipfile import ZIP_STORED, ZipFile, ZipInfo


MANIFEST = Path(__file__).resolve().with_name("hellforge-mod.json")


def write_archive(output, entries):
    # Close the file before replacing the destination, including on Windows.
    with NamedTemporaryFile(dir=output.parent, suffix=".tmp", delete=False) as temporary:
        temporary_path = Path(temporary.name)
    try:
        with ZipFile(temporary_path, "w") as archive:
            for name, contents in entries:
                info = ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
                info.create_system = 3
                info.external_attr = 0o100644 << 16
                info.compress_type = ZIP_STORED
                archive.writestr(info, contents)
        os.replace(temporary_path, output)
    finally:
        temporary_path.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dll", type=Path, required=True, help="existing provider DLL")
    parser.add_argument("--expected-sha256", required=True, metavar="HEX")
    parser.add_argument("--out", type=Path, required=True, help="private ZIP path")
    args = parser.parse_args()

    if not re.fullmatch(r"[0-9a-fA-F]{64}", args.expected_sha256):
        parser.error("--expected-sha256 must contain exactly 64 hexadecimal digits")

    try:
        dll = args.dll.read_bytes()
        digest = hashlib.sha256(dll).hexdigest()
        if digest != args.expected_sha256.lower():
            parser.exit(1, f"Provider DLL SHA-256 mismatch. Read {digest}.\n")

        manifest_bytes = MANIFEST.read_bytes()
        manifest = json.loads(manifest_bytes)
        dll_name = manifest["code"]["dll"]
        if not re.fullmatch(r"[A-Za-z0-9_.-]+\.dll", dll_name):
            parser.exit(1, "The packaged DLL name must be a runtime basename.\n")
        if args.out.resolve() in (args.dll.resolve(), MANIFEST):
            parser.exit(1, "The ZIP destination must differ from the DLL and manifest paths.\n")

        readme = (
            "Private EIF provider package for offline QA.\n"
            f"Mod ID: {manifest['id']}\n"
            f"Version: {manifest['version']}\n"
            f"DLL: {dll_name}\n"
            f"DLL SHA-256: {digest}\n"
        ).encode("utf-8")
        write_archive(args.out, (
            ("hellforge-mod.json", manifest_bytes),
            ("README.txt", readme),
            (dll_name, dll),
            # EIF's own text tables (tools/make_text_table.py); HellForge stages data/ patches.
            *((f"data/{path.name}", path.read_bytes()) for path in sorted(MANIFEST.with_name("data").iterdir())),
        ))
    except (OSError, TypeError, ValueError, KeyError) as error:
        parser.exit(1, f"Could not package the provider: {error}\n")


if __name__ == "__main__":
    main()
