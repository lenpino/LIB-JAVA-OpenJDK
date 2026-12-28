"""Inventory SDK headers in the GCC dependency graph for OS/2 HotSpot."""

import argparse
import re
from pathlib import Path, PurePosixPath
from zipfile import ZipFile

from evidence import sha256, write_json


WIN32_HEADERS = {"windows.h", "winbase.h", "windef.h", "winnt.h", "winuser.h",
                 "wingdi.h", "winsock.h", "winsock2.h", "os2wrap2.h", "os2sel.h"}


def sdk_headers(contents):
    makefile = re.sub(r"\\\r?\n", " ", contents.decode("ascii"))
    rule = re.fullmatch(r"\S+\.obj:\s+(.+)", makefile.splitlines()[0])
    if not rule:
        raise ValueError("Missing GCC object dependency rule")
    paths = re.findall(r"(?:\\\s|\S)+", rule[1])
    headers = set()
    for path in paths:
        path = path.replace("\\ ", " ").replace("\\", "/").lower()
        parts = PurePosixPath(path).parts
        if parts[-1] in WIN32_HEADERS or any(
            re.fullmatch(r"odin(?:[0-9]+|[-_]sdk)?", part) and next_part == "include"
            for part, next_part in zip(parts, parts[1:])
        ):
            headers.add(path)
    return sorted(headers)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("graph", type=Path, help="ZIP containing the compiler's .obj.d files")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--inventory", action="store_true",
                        help="Record a reference graph that may include SDK headers")
    args = parser.parse_args()
    with ZipFile(args.graph) as archive:
        names = sorted(name for name in archive.namelist() if name.endswith(".obj.d"))
        if not names or len(set(names)) != len(names):
            parser.error("Expected a nonempty graph with one dependency file per object")
        matches = {name: headers for name in names
                   if (headers := sdk_headers(archive.read(name)))}
    write_json(args.output, {"archive_sha256": sha256(args.graph),
                             "translation_units": len(names), "sdk_headers": matches})
    print(f"{len(names)} translation units, {len(matches)} with Win32 or Odin headers")
    return int(bool(matches) and not args.inventory)


if __name__ == "__main__":
    raise SystemExit(main())
