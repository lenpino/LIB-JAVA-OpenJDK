#!/usr/bin/env python3
"""Run prepared F2 watchdog commands in an isolated ArcaOS staging tree."""

import argparse
import hashlib
import re
import subprocess
from pathlib import Path

from campaign import HYBRID, NATIVE, find_cases, verify_runtime
from evidence import os2_path, sha256, write_json


def remote_path(value):
    if not re.fullmatch(r"[A-Za-z]:/[A-Za-z0-9_.-]+(?:/[A-Za-z0-9_.-]+)*", value):
        raise argparse.ArgumentTypeError("Expected a drive-qualified OS/2 path with simple names")
    if {".", ".."}.intersection(value[3:].split("/")):
        raise argparse.ArgumentTypeError("Relative path segments are forbidden")
    return value


class ArcaOS:
    def __init__(self, args):
        self.ssh = ["ssh", "-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=yes",
                    "-o", "ConnectTimeout=10", "-o", "ServerAliveInterval=5",
                    "-o", "ServerAliveCountMax=4"]
        if args.hostname:
            self.ssh.extend(("-o", f"HostName={args.hostname}"))
        if args.host_key_alias:
            self.ssh.extend(("-o", f"HostKeyAlias={args.host_key_alias}"))
        self.ssh.extend(("--", args.ssh_host))
        self.timeout = args.timeout

    def call(self, command, data=b"", check=True):
        response = subprocess.run([*self.ssh, command], input=data, capture_output=True,
                                  timeout=self.timeout)
        if check and response.returncode:
            error = response.stderr.decode("latin-1").strip()
            raise ValueError(f"Remote command exited {response.returncode}: {command}: {error[:240]}")
        return response

    def digest(self, path):
        output = self.call(f"c:/usr/bin/sha256sum.exe '{path}'").stdout.decode("ascii")
        match = re.fullmatch(r"([0-9a-f]{64}) [ *](.+)\s*", output.strip())
        if not match or os2_path(match[2]) != os2_path(path):
            raise ValueError(f"No matching remote SHA-256 for {path}")
        return match[1]

    def fetch(self, remote, local):
        contents = self.call(f"c:/usr/bin/cat.exe '{remote}'").stdout
        digest = hashlib.sha256(contents).hexdigest()
        if digest != self.digest(remote):
            raise ValueError(f"Transfer checksum mismatch for {remote}")
        local.write_bytes(contents)
        return digest


def run_case(connection, case, root, candidate_hash):
    command = case / "run.cmd"
    folder = f"{root}/{case.name}"
    drive_path = os2_path(folder)[2:]
    script = command.read_bytes()
    lines = script.decode("ascii").splitlines()
    working_dirs = [line[3:].strip() for line in lines if line.lower().startswith("cd ")]
    if len(working_dirs) != 1 or working_dirs[0].upper() != drive_path:
        raise ValueError(f"{command} must select the matching remote case directory")
    if len([line for line in lines if re.search(r"(?i)watchdog\.exe result\.status ", line)]) != 1:
        raise ValueError(f"{command} must produce one watchdog status")
    if any((case / name).exists() for name in ("result.log", "result.status", "run.json")):
        raise ValueError(f"Existing local evidence for {case.name}; prepare a new attempt")
    connection.call(f"c:/usr/bin/mkdir.exe -p '{folder}'")
    # Refuse to overwrite existing remote results. The caller owns the isolated tree.
    connection.call(f"c:/usr/bin/test.exe ! -e '{folder}/result.log' && "
                    f"c:/usr/bin/test.exe ! -e '{folder}/result.status'")
    remote_cmd = f"{folder}/run.cmd"
    connection.call(f"c:/usr/bin/cat.exe > '{remote_cmd}'", data=script)
    if connection.digest(remote_cmd) != hashlib.sha256(script).hexdigest():
        raise ValueError(f"Transfer checksum mismatch for {remote_cmd}")

    response = connection.call(f"c:/os2/cmd.exe /c {remote_cmd} > {folder}/result.log 2>&1",
                               check=False)
    receipt = {"ssh_exit": response.returncode, "candidate_sha256": candidate_hash,
               "run.cmd": hashlib.sha256(script).hexdigest(), "complete": False}
    errors = []
    for filename in ("result.log", "result.status"):
        try:
            receipt[filename] = connection.fetch(f"{folder}/{filename}", case / filename)
        except (OSError, ValueError, subprocess.TimeoutExpired) as error:
            errors.append(str(error))
    if response.returncode == 255:
        errors.append("SSH transport or remote shell returned 255")
    if errors:
        receipt["errors"] = errors
    write_json(case / "run.json", receipt)
    if errors:
        raise ValueError(f"{case.name}: {errors[0]}")
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="Local tree with case-name-epoch/run.cmd files")
    parser.add_argument("--ssh-host", required=True, help="SSH alias configured for the target")
    parser.add_argument("--hostname", help="Override the SSH destination IP or hostname")
    parser.add_argument("--host-key-alias", help="Use the named known_hosts entry")
    parser.add_argument("--remote-root", required=True, type=remote_path)
    parser.add_argument("--remote-jvm", required=True, type=remote_path)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--profile", required=True, choices=("native", "hybrid"))
    parser.add_argument("--case", action="append", metavar="NAME")
    parser.add_argument("--timeout", type=int, default=120, help="SSH call timeout in seconds")
    args = parser.parse_args()
    if not re.fullmatch(r"[A-Za-z0-9_.@-]+", args.ssh_host) or args.ssh_host.startswith("-"):
        parser.error("Use a simple SSH hostname or alias")
    for override in (args.hostname, args.host_key_alias):
        if override and not re.fullmatch(r"[A-Za-z0-9_.:-]+", override):
            parser.error("Invalid SSH hostname or host-key alias")
    if not args.remote_jvm.lower().startswith(args.remote_root.lower() + "/"):
        parser.error("The staged JVM must be inside the isolated remote root")
    if args.timeout <= 0:
        parser.error("The timeout must be positive")
    required = NATIVE if args.profile == "native" else HYBRID
    selected = set(args.case or required)
    if unknown := selected - set(required):
        parser.error(f"Unknown cases: {', '.join(sorted(unknown))}")

    connection = ArcaOS(args)
    manifest = args.root / "runtime.sha256"
    try:
        cases = find_cases(args.root, [name for name in required if name in selected])
        if missing := [name for name, paths in cases.items() if not paths]:
            raise ValueError(f"No prepared command directory for {', '.join(missing)}")
        local_hash = sha256(args.binary)
        if manifest.exists():
            pinned = verify_runtime(args.binary, args.root)
            if pinned["staged_jvm"] != os2_path(args.remote_jvm):
                raise ValueError("The runtime manifest names a different staged JVM path")
        if connection.digest(args.remote_jvm) != local_hash:
            raise ValueError("The staged JVM does not match the local candidate")
        receipts = {}
        for paths in cases.values():
            case = paths[-1]
            receipts[case] = run_case(connection, case, args.remote_root, local_hash)
            print(f"COLLECTED {case.name}", flush=True)
        if connection.digest(args.remote_jvm) != local_hash:
            raise ValueError("The staged JVM changed during the campaign")
        entry = f"{local_hash} *{args.remote_jvm}\n"
        if not manifest.exists():
            manifest.write_text(entry, encoding="ascii")
        for case, receipt in receipts.items():
            receipt["complete"] = True
            write_json(case / "run.json", receipt)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f"FAIL {error}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
