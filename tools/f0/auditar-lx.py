#!/usr/bin/env python3
"""Inventaría un ZIP del JDK y obtiene los imports y exports LX sin ejecutar el producto."""

import argparse
import csv
import hashlib
import json
import struct
import subprocess
from pathlib import Path, PurePosixPath
from tempfile import TemporaryDirectory
from zipfile import ZipFile


def binary_format(data):
    if data[:2] == b"MZ" and len(data) >= 64:
        offset = struct.unpack_from("<I", data, 60)[0]
        signature = data[offset:offset + 4]
        if signature == b"PE\0\0":
            return "PE"
        if signature[:2] in (b"LX", b"LE", b"NE"):
            return signature[:2].decode("ascii")
        return "MZ"
    return "LX" if data[:2] == b"LX" else "UNKNOWN"


def category(module, internal):
    module = module.lower()
    if module in internal:
        return "JAVA"
    if module in {"doscalls", "pmwin", "pmgpi", "pmspl", "pmmerge", "pmshapi", "tcpip32", "so32dll"}:
        return "OS2"
    if module.startswith(("libc", "libcn")):
        return "KLIBC"
    if module.startswith(("gcc", "stdcpp", "emx")):
        return "CRT"
    if module in {"libwrap", "odincrt", "pe2lx"}:
        return "ODIN"
    if module in {"kernel32", "user32", "gdi32", "advapi32", "wsock32", "ws2_32",
                  "winmm", "ole32", "oleaut32", "comctl32", "comdlg32", "shell32",
                  "crypt32", "dsound", "riched32", "rpcrt4", "msvcrt", "ntdll",
                  "ddraw", "imm32os2", "ole32os2", "winspool"}:
        return "WIN32"
    if module.startswith(("ft2", "freetype", "zlib")):
        return "THIRD_PARTY"
    return "UNKNOWN"


def write_csv(path, header, rows):
    with path.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--lx-export", default="lx_export.py")
    args = parser.parse_args()

    inventory = []
    binaries = []
    imports = []
    reports = {}
    errors = {}
    with ZipFile(args.archive) as archive, TemporaryDirectory() as scratch:
        entries = sorted((item for item in archive.infolist() if not item.is_dir()),
                         key=lambda item: item.filename)
        if len({item.filename for item in entries}) != len(entries):
            parser.error("El ZIP contiene rutas duplicadas")
        for entry in entries:
            path = PurePosixPath(entry.filename)
            data = archive.read(entry)
            inventory.append((str(path), len(data), hashlib.sha256(data).hexdigest()))
            if path.suffix.lower() not in {".exe", ".dll"}:
                continue
            image_format = binary_format(data)
            binaries.append((str(path), image_format))
            if image_format != "LX":
                continue
            image = Path(scratch) / "image.lx"
            image.write_bytes(data)
            result = subprocess.run([args.lx_export, "--json", str(image)],
                                    capture_output=True, text=True, check=False)
            if result.returncode:
                errors[str(path)] = result.stderr.strip().replace(str(image), str(path))
                continue
            reports[str(path)] = json.loads(result.stdout)

    internal = {PurePosixPath(path).stem.lower() for path, _ in binaries}
    internal.update(report["module"].lower() for report in reports.values() if report["module"])
    for path, report in reports.items():
        for module in report["import_modules"]:
            symbols = report["import_refs"].get(module, []) or [""]
            imports.extend((path, module, symbol, category(module, internal)) for symbol in symbols)

    args.output.mkdir(parents=True, exist_ok=True)
    write_csv(args.output / "manifiesto.csv", ("ruta", "bytes", "sha256"), inventory)
    write_csv(args.output / "formatos.csv", ("ruta", "formato"), binaries)
    write_csv(args.output / "imports.csv", ("artefacto", "modulo", "simbolo", "categoria"), imports)
    (args.output / "lx.json").write_text(json.dumps(reports, indent=2) + "\n", encoding="utf-8")
    (args.output / "errores.json").write_text(json.dumps(errors, indent=2) + "\n", encoding="utf-8")
    print(f"{len(inventory)} archivos, {len(binaries)} EXE/DLL, {len(reports)} LX analizados, "
          f"{len(imports)} filas de imports, {len(errors)} errores")
    return bool(errors)


if __name__ == "__main__":
    raise SystemExit(main())
