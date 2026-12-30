---
name: os2-technical-reference
description: Find and compare OS/2 APIs, OpenJDK platform implementations, kLIBC, LIBCx and historical Odin behavior; reuse prior ArcaOS evidence when choosing or debugging native OpenJDK mechanisms.
---

# OS/2 technical reference workflow

## Find the narrowest relevant evidence

1. State the exact question and expected contract before searching. Start with the current repository, not a general Internet search. Inspect the applicable roadmap, decisions, specifications and issue dispositions under `docs/`.
2. Reuse prior evidence. In `docs/investigacion/` and `docs/baseline/F0/`, search by API name, consumer, test or issue ID. In particular:
   - `F2-closure-report.md`: accepted JVM, hashes and strict loader evidence.
   - `F2-exception-and-guard-entry.md`, `F2-native-thread-probes.md`, `F2-thread-local-storage.md`, `F2-shutdown-ordering.md`: exceptions, threads and shutdown.
   - `F2-process-identity-and-wait.md`, `F2-process-launch-ownership.md`, `F2-process-named-pipes.md`: process ownership, pipes, interruption and recovery.
   - `F3-console-bootstrap.md`, `F3-native-bootstrap-libraries.md` and the latest F3 reports: current JDK progress.
   - `docs/incidencias.md`: disposition of historical defects; do not reopen them without new evidence.
3. Locate the actual consumer in the current source tree. Compare the matching Java and native implementation, not just functions with the same name. Use the applicable Windows, Linux and Solaris backends in the repository (including the shared sources) and compare newer versions only when relevant to the question.
4. Consult the IBM OS/2 Toolkit headers and Control Program/other IBM references for native signatures, flags, errors and lifetime. Use the local OS/2 documentation corpus or its MCP if available and authorized. Do not assume that a tool or corpus is reachable; use existing local documentation or another reliable reference when unavailable.

## Consult external implementations selectively

Use the pinned version that matches the installed runtime where possible; record the exact revision or clearly identify when it is a newer reference. Verify the deployed DLL exports and resolved paths when the version matters.

- kLIBC: use installed headers, pinned source/runtime and any matching upstream repository that is verified available; inspect wrappers and forwarding rather than assuming POSIX behavior.
- [LIBCx](https://github.com/bitwiseworks/libcx): consult README and the relevant implementation. `pread/pwrite`, `mmap/msync`, `poll/select`, `spawn2` and resolver services are candidates, not blanket approvals. Check ordinary I/O interaction with position locks, initialization and exception-handler requirements in every relevant thread, and actual export/import binding. An API export or a README claim alone is not integration evidence.
- [Odin32](https://github.com/netlabsorg/odin32): inspect only to explain the old dependency or a compatibility discrepancy. Treat workarounds, cached values and success without effect as observations, not normative Java contracts.

## Record and stop

Separate:
- normative API or Java contract (reference and section);
- observed source behavior (path, revision, relevant function);
- measured target behavior (guest/version, inputs, actual return values and log);
- inference or unresolved condition.

Do not assume the absence of a mechanism from an unrelated or unexecuted path. If sources agree and existing target evidence covers the selected contract, stop. If evidence conflicts or leaves a decision-critical gap, use one discriminating probe following `migration-blocker-resolution`. Avoid duplicating reports or copying large source excerpts into project documentation; cite the relevant existing artifact and record only new findings.
