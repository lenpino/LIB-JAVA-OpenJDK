#!/usr/bin/env python3
"""Evaluate a native or hybrid F2 campaign and write compact evidence."""

import argparse
import hashlib
import json
import math
import re
from collections import Counter
from pathlib import Path, PureWindowsPath

from evidence import checksums, module_snapshots, sha256, watchdog_status, write_json


FIELDS = ("Boolean", "Byte", "Char", "Short", "Int", "Long", "Float", "Double")
GC = ("serial", "parallel", "cms", "g1")
NATIVE = (
    "hybrid-embedded", "hybrid-version", "native-invocation", "native-console",
    "native-signals", "native-smp", "native-jni-concurrent",
    *(f"native-{mode}" for mode in GC), "native-fast-fields", "native-slow-fields",
    "hybrid-baseline-jni-load", "hybrid-baseline-jni-call", "native-exceptions",
    "hybrid-modules", "hybrid-fence-required",
)
HYBRID = ("hybrid-version", "hybrid-smp", "hybrid-console")
MARKERS = {
    "version": (r"^openjdk version ", r"^OpenJDK .*interpreted mode"),
    "embedded": (
        r"^PASS native guard chain on primordial thread after overflow 1$",
        r"^PASS native guard chain on primordial thread after overflow 2$",
        r"^PASS primordial stack overflow recovery$", r"^PASS primordial JNI invocation$",
    ),
    "invocation": (
        r"^PASS JVMTI safepoint samples=256 daemon-progress=[1-9]\d*$",
        r"^PASS DestroyJavaVM returned with zero VMs while the VMThread CRT callback was held$",
        r"^PASS VMThread CRT observer acknowledged release and Java remained stopped$",
    ),
    "console": (
        r"^Full thread dump ", r'^"Signal Dispatcher"', r'^"VM Periodic Task Thread"',
        r"^PASS console Ctrl\+C INT=1$", r"^Console child rc=0 termination=0 result=0$",
    ),
    "signals": (
        r"^PASS signal dispatch sequential INT=12 TERM=12$",
        r"^PASS signal dispatch concurrent INT=12 TERM=12$", r"^PASS signal workload shutdown$",
    ),
    "smp": (r"^PASS smp elapsed_ns=\d+$",),
    "jni-concurrent": (
        r"^PASS JVMTI interrupt state$", r"^PASS concurrent external-thread JNI attach and detach$",
        r"^PASS external-thread JNI attach and detach$", r"^PASS smp elapsed_ns=\d+$",
    ),
    "fast-fields": tuple(rf"^PASS JNI Get{kind}Field$" for kind in FIELDS),
    "slow-fields": tuple(rf"^PASS JNI Get{kind}Field$" for kind in FIELDS),
    "baseline-jni-load": (r"^PASS JNI$",),
    "baseline-jni-call": (r"^PASS JNI$",),
    "exceptions": (r"^PASS exception elapsed_ns=\d+$",),
    "modules": (r"^PASS Core startup module snapshot$",),
    "fence-required": (r"^OpenJDK .*warning: OS/2 native Core requires UseMembar$",),
}
FATAL = re.compile(
    r"AssertionError|Exception in thread |A fatal error has been detected|Killed by SIG|"
    r"EXCEPTION_GUARD_PAGE|KERNEL32\+0x0?11c1d|Unrecognized VM option", re.I,
)
COMMAND_OPTIONS = {
    "version": "-version",
    "serial": "-XX:+UseSerialGC",
    "parallel": "-XX:+UseParallelOldGC",
    "cms": "-XX:+UseConcMarkSweepGC",
    "g1": "-XX:+UseG1GC",
    "fast-fields": "-XX:+UseFastJNIAccessors",
    "slow-fields": "-XX:-UseFastJNIAccessors",
    "baseline-jni-call": "invoke",
    "fence-required": "-XX:-UseMembar",
}


def find_cases(root, names):
    cases = {name: [] for name in names}
    for path in sorted(root.iterdir()):
        if not path.is_dir():
            continue
        name, _, timestamp = path.name.rpartition("-")
        if name in cases and timestamp.isdecimal():
            cases[name].append((int(timestamp), path))
    return {name: [path for _, path in sorted(attempts)] for name, attempts in cases.items()}


def require_markers(log, markers):
    missing = [marker for marker in markers if not re.search(marker, log, re.M)]
    if missing:
        raise ValueError(f"Missing checkpoint {missing[0]}")


def check_gc(mode, log):
    require_markers(log, (
        r"^PASS concurrent collections=[1-9]\d* watcher ticks advanced$",
        r"^PASS allocator threads joined=4$", r"^PASS shutdown hook$",
    ))
    details = {"logged_safepoints": log.count("application threads were stopped")}
    if mode != "serial" and details["logged_safepoints"] < 8:
        raise ValueError("Fewer than eight logged safepoint pauses")
    if mode == "parallel":
        workers = {int(index) for index, count in re.findall(r"GC-Thread (\d+) entries: (\d+)", log)
                   if int(count) > 0}
        if workers != {0, 1, 2}:
            raise ValueError(f"Expected work from Parallel workers 0, 1 and 2, found {sorted(workers)}")
        details["workers"] = sorted(workers)
    if mode == "cms":
        events = re.findall(r"\[(?:\d+ )?(CMS-concurrent-mark|CMS-remark):", log)
        pair = ["CMS-concurrent-mark", "CMS-remark"]
        # Shutdown may interrupt one final concurrent mark before its remark.
        pairs = len(events) // 2
        if pairs < 8 or events not in (pair * pairs, pair * pairs + pair[:1]):
            raise ValueError("Expected at least eight ordered CMS mark/remark pairs")
        require_markers(log, (r"\[CMS concurrent workers stopped: 2\]",))
        details.update(mark_remark_pairs=pairs, stopped_workers=2)
    if mode == "g1":
        pauses = re.split(r"^\[GC pause \((?:young|partial)\)", log, flags=re.M)[1:]
        if len(pauses) < 8:
            raise ValueError("Expected at least eight G1 young or partial pauses")
        for block in pauses:
            rows = re.findall(r"GC Worker End Time \(ms\):([^\]]+)\]", block)
            times = [float(value) for value in rows[0].split()] if len(rows) == 1 else []
            if len(times) != 3 or not all(math.isfinite(time) and time > 0 for time in times):
                raise ValueError("A G1 pause lacks one record with three positive worker end times")
        details.update(worker_pauses=len(pauses), workers_per_pause=3)
    return details


def check_case(path, name, candidate_hash):
    mode = name.split("-", 1)[1]
    evidence = {}
    errors = []
    log = ""
    for filename in ("run.cmd", "result.status", "result.log"):
        file = path / filename
        if not file.is_file():
            errors.append(f"Missing {filename}")
            continue
        if filename == "result.log":
            data = file.read_bytes()
            evidence[filename] = hashlib.sha256(data).hexdigest()
            log = data.decode("latin-1")
        else:
            evidence[filename] = sha256(file)
    result = {"directory": path.name, "files": evidence}
    result["outcome"] = "INCOMPLETE" if errors else "FAIL"
    if not errors:
        try:
            script = (path / "run.cmd").read_text(encoding="latin-1")
            if mode in COMMAND_OPTIONS:
                option = COMMAND_OPTIONS[mode]
                if option not in script.split():
                    raise ValueError(f"Command does not select {option}")
            if (path / "run.json").is_file():
                receipt_path = path / "run.json"
                receipt = json.loads(receipt_path.read_text(encoding="utf-8"))
                if (not receipt.get("complete") or receipt.get("errors") or
                        receipt.get("candidate_sha256") != candidate_hash):
                    raise ValueError("Invalid or mismatched remote run receipt")
                if any(receipt.get(name) != digest for name, digest in evidence.items()):
                    raise ValueError("Collected output does not match the remote run receipt")
                evidence["run.json"] = sha256(receipt_path)
            status = watchdog_status(path / "result.status")
            result["watchdog"] = status
            log = log.replace("\r\n", "\n")
            expected = 1 if mode == "fence-required" else 0
            if (status["wait_rc"], status["termination"], status["code"]) != (0, 0, expected):
                raise ValueError(f"Watchdog wait={status['wait_rc']}, termination={status['termination']}, "
                                 f"exit={status['code']}, expected exit={expected}")
            if fatal := FATAL.search(log):
                raise ValueError(f"Failure signature {fatal[0]}")
            if mode in GC:
                result["details"] = check_gc(mode, log)
            else:
                require_markers(log, MARKERS[mode])
            if mode == "modules":
                modules, snapshots = module_snapshots(log)
                if snapshots.keys() != {"startup"} or snapshots["startup"][0] != status["pid"]:
                    raise ValueError("Module snapshot and watchdog do not identify the same process")
                if sum(PureWindowsPath(path).name == "JVM.DLL" for path in modules["startup"]) != 1:
                    raise ValueError("Expected exactly one JVM in the startup module snapshot")
                result["details"] = {"modules": len(modules["startup"])}
            result["outcome"] = "EXPECTED_REJECTION" if expected else "PASS"
        except (OSError, ValueError) as error:
            errors.append(str(error))
            if tail := log.splitlines()[-8:]:
                result["log_tail"] = [line[:240] for line in tail]
    if errors:
        result["errors"] = errors
    return result


def verify_runtime(binary, root):
    filename = root / "runtime.sha256"
    digest = sha256(binary)
    images = {path: value for path, value in checksums(filename).items()
              if PureWindowsPath(path).name == "JVM.DLL"}
    if len(images) != 1 or next(iter(images.values())) != digest:
        raise ValueError("The runtime manifest must identify one JVM matching the local candidate")
    return {"candidate_sha256": digest, "runtime_manifest_sha256": sha256(filename),
            "staged_jvm": next(iter(images))}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--profile", required=True, choices=("native", "hybrid"))
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--case", action="append", metavar="NAME",
                        help="Limit evaluation to a named case. Repeat to select more cases.")
    parser.add_argument("--strict-retries", action="store_true",
                        help="Fail the campaign when a prior attempt failed or is incomplete.")
    args = parser.parse_args()
    profile = NATIVE if args.profile == "native" else HYBRID
    requested = set(args.case or profile)
    if unknown := requested - set(profile):
        parser.error(f"Unknown cases for {args.profile}: {', '.join(sorted(unknown))}")
    report = {"profile": args.profile, "partial": requested != set(profile),
              "errors": [], "cases": {}}
    passed = {"PASS", "EXPECTED_REJECTION"}
    counts = Counter()
    prior_problems = 0
    try:
        report.update(verify_runtime(args.binary, args.root))
        for name, paths in find_cases(args.root, [name for name in profile if name in requested]).items():
            attempts = [check_case(path, name, report["candidate_sha256"]) for path in paths]
            if not attempts:
                report["cases"][name] = {"outcome": "MISSING", "attempts": []}
                counts["MISSING"] += 1
                print(f"MISSING {name}")
                continue
            latest = attempts[-1]
            outcome = latest["outcome"]
            report["cases"][name] = {"outcome": outcome, "attempts": attempts}
            counts[outcome] += 1
            prior_problems += sum(attempt["outcome"] not in passed for attempt in attempts[:-1])
            if outcome not in passed:
                print(f"{outcome} {name} - {latest['errors'][0]}")
    except (OSError, ValueError) as error:
        report["errors"].append(str(error))
        print(f"FAIL {error}")
    report["counts"] = dict(counts)
    report["prior_problem_attempts"] = prior_problems
    write_json(args.output, report)
    label = "selected cases" if report["partial"] else "profile cases"
    summary = ", ".join(f"{key}={count}" for key, count in sorted(counts.items())) or "none evaluated"
    print(f"{args.profile} {label}: {summary}, prior problem attempts={prior_problems}")
    failed = report["errors"] or counts.keys() - passed or (args.strict_retries and prior_problems)
    return int(bool(failed))


if __name__ == "__main__":
    raise SystemExit(main())
