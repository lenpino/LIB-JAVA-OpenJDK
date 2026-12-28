"""Read the watchdog, checksum and module snapshot formats used on ArcaOS."""

import hashlib
import json
import re
from pathlib import PureWindowsPath


def sha256(path):
    with path.open("rb") as stream:
        digest = hashlib.sha256()
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def write_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def os2_path(path):
    return str(PureWindowsPath(path)).upper()


def checksums(path):
    entries = {}
    for line in path.read_text(encoding="ascii").splitlines():
        match = re.fullmatch(r"([0-9a-fA-F]{64}) [ *](.+)", line)
        if not match:
            raise ValueError(f"Malformed SHA-256 entry in {path.name}")
        digest, filename = match.groups()
        filename = os2_path(filename)
        if filename in entries:
            raise ValueError(f"Duplicate checksum path {filename}")
        entries[filename] = digest.lower()
    if not entries:
        raise ValueError(f"No checksums in {path.name}")
    return entries


def watchdog_status(path):
    rows = path.read_text(encoding="ascii").splitlines()
    header = re.fullmatch(r"pid=(\d+) deadline_ms=(\d+)", rows[0]) if rows else None
    result = re.fullmatch(
        r"wait_rc=(\d+) pid=(\d+) termination=(\d+) result=(\d+)",
        rows[1],
    ) if len(rows) == 2 else None
    if not header or not result:
        raise ValueError(f"Missing or malformed watchdog completion in {path.name}")
    pid, deadline = map(int, header.groups())
    wait_rc, waited_pid, termination, code = map(int, result.groups())
    if pid != waited_pid or pid <= 0 or deadline <= 0:
        raise ValueError(f"Inconsistent watchdog PID or deadline in {path.name}")
    return dict(pid=pid, deadline_ms=deadline, wait_rc=wait_rc, termination=termination, code=code)


def module_snapshots(log):
    modules, snapshots = {}, {}
    for line in log.splitlines():
        fields = line.split("\t")
        if fields[0] == "MODULE":
            _, phase, _, filename = fields
            paths = modules.setdefault(phase, set())
            path = os2_path(filename)
            if path in paths:
                raise ValueError(f"Duplicate module {path} in {phase}")
            paths.add(path)
        elif fields[0] == "SNAPSHOT":
            _, phase, pid, _, count = fields
            if phase in snapshots:
                raise ValueError(f"Duplicate snapshot {phase}")
            snapshots[phase] = (int(pid), int(count))
    if modules.keys() != snapshots.keys() or not snapshots:
        raise ValueError("Incomplete module snapshots")
    for phase, (_, count) in snapshots.items():
        if len(modules[phase]) != count:
            raise ValueError(f"Module count mismatch in {phase}")
    return modules, snapshots
