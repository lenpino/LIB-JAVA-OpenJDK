#!/usr/bin/env python3
"""Verify ownership and bounded termination of the F2 fatal reporter probe."""

import argparse
import re
from pathlib import Path

from evidence import sha256, watchdog_status, write_json


def verify(root, instrumented):
    status = watchdog_status(root / "result.status")
    if (status["wait_rc"], status["termination"], status["code"]) != (0, 0, 1):
        raise ValueError("The watchdog must reap the JVM with the expected fatal exit code 1")

    stdout = (root / "result.log").read_text(encoding="latin-1")
    report = (root / "fatal.log").read_text(encoding="latin-1")
    fatal_header = re.compile(r"^#\s+EXCEPTION_ACCESS_VIOLATION .*pid=(\d+), tid=(\d+)$",
                              re.MULTILINE)
    console_ids = fatal_header.findall(stdout)
    report_ids = fatal_header.findall(report)
    if len(console_ids) != 1 or console_ids != report_ids:
        raise ValueError("Expected a single owner with matching console and file reports")
    owner_pid, owner_tid = map(int, console_ids[0])
    if owner_pid != status["pid"]:
        raise ValueError("The fatal report and watchdog identify different JVMs")

    markers = [
        r"^F2 primary entering fatal report\.$",
        r"^F2 fatal owner at OnError\. Releasing second reporter\.$",
        r"^F2 secondary entering fatal report\.$",
        r"^\[thread (\d+) also had an error\]$",
    ]
    if instrumented:
        markers.extend(
            rf"^F2 observed secondary DosSleep {step} interval={millis} rc=0$"
            for step, millis in ((1, 0), (2, 25), (3, 25))
        )
    markers.append(r"^F2 fatal owner leaving OnError\.$")
    positions = []
    secondary_tid = None
    for index, marker in enumerate(markers):
        matches = list(re.finditer(marker, stdout, re.M))
        if len(matches) != 1:
            raise ValueError(f"Expected exactly one checkpoint {marker}")
        positions.append(matches[0].start())
        if index == 3:
            secondary_tid = int(matches[0][1])

    if owner_tid == secondary_tid or positions != sorted(positions):
        raise ValueError("Reporter identities or the hold-and-release order are inconsistent")
    if re.search(r"F2 fatal test setup failed|Both reporters unexpectedly returned", stdout):
        raise ValueError("A reporter returned to the Java fixture")
    if "Version is 4.50" not in (root / "host-after.log").read_text(encoding="latin-1"):
        raise ValueError("Missing independent host response after the fatal run")

    files = ("run.cmd", "result.log", "result.status", "fatal.log", "host-after.log")
    return {"watchdog": status, "owner_tid": owner_tid, "secondary_tid": secondary_tid,
            "instrumented": instrumented,
            "sha256": {name: sha256(root / name) for name in files}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--instrumented", action="store_true")
    args = parser.parse_args()
    try:
        report = verify(args.results, args.instrumented)
    except (OSError, ValueError) as error:
        print(f"FAIL {error}")
        return 1
    write_json(args.output, report)
    print(f"PASS primary TID {report['owner_tid']}, secondary TID {report['secondary_tid']}, "
          "single fatal report and watchdog exit 1")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
