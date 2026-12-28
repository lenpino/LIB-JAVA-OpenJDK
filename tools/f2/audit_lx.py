#!/usr/bin/env python3
"""Compare the native JVM ABI and audit the resolved LX and loader evidence."""

import argparse
import json
import re
import subprocess
from collections import Counter, deque
from pathlib import Path, PureWindowsPath

from evidence import checksums, module_snapshots, os2_path, sha256, watchdog_status, write_json


NATIVE_MODULES = {
    "DOSCALLS", "GCC452", "LIBC063", "NLS", "GCC1", "LIBCN0", "LIBC066",
    "KBDCALLS", "VIOCALLS",
}
ODIN_MODULES = {
    "ADVAPI32", "GDI32", "IMM32OS2", "KERNEL32", "NTDLL", "ODINCRT", "USER32",
    "WGSS50", "WINMM",
}
ABI_FIELDS = ("ordinal", "name", "type", "exported", "parm_words")


def tool(command, path):
    result = subprocess.run([*command, str(path.resolve())], capture_output=True,
                            text=True, errors="replace", timeout=120)
    if result.returncode:
        raise ValueError(f"{command[0]} failed for {path.name}: {result.stderr.strip()[:400]}")
    return result.stdout


def inspect(path, analyzer):
    return json.loads(tool([analyzer, "--json"], path))


def fixups(path, resolver):
    result = tool([resolver, "--all-objects", "--kind", "import", "--summary"], path)
    counts = Counter()
    totals = None
    for line in result.splitlines():
        if not line.strip():
            continue
        if summary := re.fullmatch(r"(\d+) distinct target\(s\), (\d+) fixup site\(s\)", line):
            totals = tuple(map(int, summary.groups()))
            continue
        match = re.fullmatch(r"\s*(\d+)\s+(\S+)", line)
        if not match:
            raise ValueError(f"Unexpected import summary for {path.name}: {line[:100]}")
        count, target = match.groups()
        counts[target.upper()] += int(count)
    if totals != (len(counts), sum(counts.values())):
        raise ValueError(f"Import summary totals do not match the rows for {path.name}")
    odin = {target: n for target, n in counts.items() if target.split(".")[0] in ODIN_MODULES}
    return {"targets": len(odin), "fixups": sum(odin.values()), "imports": odin}


def export_records(image):
    return Counter(tuple(row[field] for field in ABI_FIELDS) for row in image["exports"])


def audit_load(log_path, status_path, digest, hash_path):
    log = log_path.read_text(encoding="latin-1")
    status = watchdog_status(status_path)
    if (status["wait_rc"], status["termination"], status["code"]) != (0, 0, 0):
        raise ValueError("The isolated loader did not exit normally")
    required = {
        "DosLoadModule rc=0", "JNI_GetDefaultJavaVMInitArgs rc=0",
        "JNI_CreateJavaVM rc=0", "JNI_GetCreatedJavaVMs rc=0",
        "JNI_GetCreatedJavaVMs status=0 count=0",
    }
    lines = set(log.splitlines())
    if missing := required - lines:
        raise ValueError(f"Loader checkpoints missing: {', '.join(sorted(missing))}")
    paths, snapshots = module_snapshots(log)
    if snapshots.keys() != {"before", "loaded", "unloaded"}:
        raise ValueError("Expected before, loaded and unloaded snapshots")
    if any(pid != status["pid"] for pid, _ in snapshots.values()):
        raise ValueError("Snapshot PID does not match the watchdog")
    jvm_paths = [os2_path(line[4:]) for line in lines if line.startswith("jvm=")]
    if len(jvm_paths) != 1:
        raise ValueError("Expected one resolved JVM path")
    jvm = jvm_paths[0]
    before, loaded, unloaded = (paths[phase] for phase in ("before", "loaded", "unloaded"))
    if (PureWindowsPath(jvm).name != "JVM.DLL" or jvm in before or
            loaded != before | {jvm} or unloaded != before):
        raise ValueError("The isolated load must add only JVM.DLL and restore the original set")
    reported_odin = {p for p in loaded if PureWindowsPath(p).stem in ODIN_MODULES}
    if reported_odin:
        raise ValueError(f"Odin already present in isolated probe: {', '.join(sorted(reported_odin))}")
    if hash_path and checksums(hash_path).get(jvm) != digest:
        raise ValueError("The isolated JVM path has no matching candidate digest")
    return {
        "jvm": jvm, "candidate_hash_verified": hash_path is not None,
        "counts": {phase: len(entries) for phase, entries in paths.items()},
        "loaded_paths": sorted(loaded), "log_sha256": sha256(log_path),
        "status_sha256": sha256(status_path),
    }


def audit_closure(candidate, analyzer, root, manifest, loaded_paths, allowed):
    paths = set(loaded_paths)
    files = {}
    for remote, expected in checksums(manifest).items():
        if remote not in paths:
            raise ValueError(f"Checksum path not observed in the isolated process: {remote}")
        name = PureWindowsPath(remote).stem
        if name in files:
            raise ValueError(f"Ambiguous module {name} in resolved paths")
        matches = [path for path in root.iterdir() if path.name.upper() == PureWindowsPath(remote).name]
        if len(matches) != 1 or sha256(matches[0]) != expected:
            raise ValueError(f"Missing, ambiguous or mismatched local copy for {remote}")
        files[name] = matches[0]
    graph = {}
    pending = deque(["JVM"])
    while pending:
        name = pending.popleft()
        if name in graph:
            continue
        if name == "DOSCALLS":
            # The virtual kernel module has a reported path and no LX file.
            if not any(PureWindowsPath(path).stem == name for path in paths):
                raise ValueError("DOSCALLS missing from the loader snapshot")
            graph[name] = []
            continue
        if name == "JVM":
            image = candidate
        else:
            if name not in allowed or name not in files:
                raise ValueError(f"Unapproved or unresolved transitive module {name}")
            image = inspect(files[name], analyzer)
            if image["module"].upper() != name:
                raise ValueError(f"LX module identity mismatch for {name}")
        imports = sorted({item.upper() for item in image["import_modules"]})
        graph[name] = imports
        pending.extend(imports)
    return {"modules": graph, "module_hashes_sha256": sha256(manifest)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("reference", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--export-count", type=int, default=253)
    parser.add_argument("--lx-export", default="lx_export.py")
    parser.add_argument("--lx-resolve-imports", default="lx_resolve_imports.py")
    parser.add_argument("--allow-module", action="append", default=[], metavar="NAME")
    parser.add_argument("--load-log", type=Path)
    parser.add_argument("--load-status", type=Path)
    parser.add_argument("--load-hashes", type=Path)
    parser.add_argument("--module-root", type=Path)
    parser.add_argument("--module-hashes", type=Path)
    args = parser.parse_args()
    if bool(args.load_log) != bool(args.load_status) or (args.load_hashes and not args.load_log):
        parser.error("Provide --load-log and --load-status together")
    if bool(args.module_root) != bool(args.module_hashes) or (args.module_root and not args.load_log):
        parser.error("A closure audit requires --module-root, --module-hashes and loader evidence")

    allowed = (NATIVE_MODULES | {name.upper() for name in args.allow_module}) - ODIN_MODULES
    report = {"errors": [], "skipped": []}
    try:
        report["candidate_sha256"] = sha256(args.candidate)
        report["reference_sha256"] = sha256(args.reference)
        candidate = inspect(args.candidate, args.lx_export)
        reference = inspect(args.reference, args.lx_export)
        if any(image["module"].upper() != "JVM" for image in (candidate, reference)):
            raise ValueError("The candidate and reference must both have LX module name JVM")
        old_abi, new_abi = export_records(reference), export_records(candidate)
        report["abi"] = {
            "reference_count": sum(old_abi.values()), "candidate_count": sum(new_abi.values()),
            "removed": list((old_abi - new_abi).elements()),
            "added": list((new_abi - old_abi).elements()),
        }
        if old_abi != new_abi or sum(new_abi.values()) != args.export_count:
            report["errors"].append("Export records differ from the required ABI")
        direct = {name.upper() for name in candidate["import_modules"]}
        report["direct_modules"] = sorted(direct)
        if unexpected := direct - allowed:
            report["errors"].append(f"Unapproved direct modules: {', '.join(sorted(unexpected))}")
        report["odin_fixups"] = {
            "reference": fixups(args.reference, args.lx_resolve_imports),
            "candidate": fixups(args.candidate, args.lx_resolve_imports),
        }
        if report["odin_fixups"]["candidate"]["targets"]:
            report["errors"].append("The candidate has direct Odin import fixups")
        if args.load_log:
            report["load"] = audit_load(args.load_log, args.load_status, report["candidate_sha256"],
                                        args.load_hashes)
        else:
            report["skipped"].append("isolated load")
        if args.module_root:
            report["closure"] = audit_closure(candidate, args.lx_export, args.module_root,
                                              args.module_hashes, report["load"]["loaded_paths"],
                                              allowed)
        else:
            report["skipped"].append("transitive graph")
    except (OSError, ValueError, KeyError, subprocess.TimeoutExpired) as error:
        report["errors"].append(str(error))
    write_json(args.output, report)
    if report["errors"]:
        for error in report["errors"]:
            print(f"FAIL {error}")
        return 1
    abi = report["abi"]["candidate_count"]
    old = report["odin_fixups"]["reference"]["targets"]
    new = report["odin_fixups"]["candidate"]["targets"]
    print(f"PASS {abi} export records, Odin targets {old} -> {new}")
    if "closure" in report:
        print(f"PASS {len(report['closure']['modules'])} resolved LX modules")
    if "load" in report:
        note = "" if report["load"]["candidate_hash_verified"] else " (binary hash not in capture)"
        print(f"PASS isolated load and unload{note}")
    if report["skipped"]:
        print(f"SKIP {', '.join(report['skipped'])}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
