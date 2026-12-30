---
name: migration-blocker-resolution
description: Triage OpenJDK OS/2 port failures, regressions, hangs, missing dependencies and inconclusive tests; compare alternatives and resolve blockers with bounded, decision-oriented investigations.
---

# Resolve a migration blocker without research loops

## 1. Isolate the failure

- Identify the current acceptance item, exact candidate, prior passing control, guest, runtime paths, workload, last confirmed progress marker and first failing operation. Distinguish a failing assertion, timeout, expected rejection, crash, missing evidence and lost host connectivity. Do not assign a root cause from an exit code alone.
- Read the corresponding prior evidence and `docs/incidencias.md`. Preserve raw logs, hashes and the original failure even if a later run succeeds. Establish whether the problem exists in the approved native baseline, pinned GA5/hybrid control, new candidate or environment.
- Do not investigate a historical defect simply because it still occurs. Reopen only if its disposition changes, it reproduces in a required native path, or new evidence is relevant to a current decision.

## 2. Think before probing

Use `native-port-design` and `os2-technical-reference` when the failure concerns backend behavior. Write down the expected contract and two or more credible explanations or approaches if available. Compare Windows, Linux, Solaris and available OS/2 libraries as appropriate. An Odin discrepancy may be a compatibility bug, not a native requirement.

Select a discriminating test with:
- a specific question and the decision it enables;
- the smallest reproducible workload and an unchanged reference;
- a bounded watchdog or invariant that stops the attempt;
- independent collection of target status, watchdog status and host availability where needed.

Use existing fixtures before creating a new one. Do not repeat a probe without changing a relevant variable or adding a concrete observation. Do not vary multiple unrelated factors at once. Do not use a successful retry as proof of the cause.

## 3. Decide instead of expanding

After the first focused comparison, take one of these paths:
- **Implement:** evidence supports a small native correction or reuse of an existing mechanism; validate the contract.
- **Change approach:** the current option cannot meet the contract or depends on a historical workaround; evaluate the next credible alternative rather than reproducing an entire compatibility subsystem.
- **Defer:** a historical or out-of-scope limitation is distinct from the current requirement. Record impact and request owner approval if acceptance must change.
- **Escalate:** report an unresolved decision-critical condition, alternatives, consequences and the next smallest justified action. Do not silently weaken the acceptance criterion or overwrite a frozen baseline.
- **Infrastructure:** preserve results and continue independent authorized work if the target is inaccessible. Do not guess IPs, accept changed SSH keys, alter global loader settings, reboot the machine, or consume time repairing infrastructure without owner direction.

When a second focused attempt still does not discriminate, pause and reassess alternatives before further investigation. Do not impose arbitrary deadlines on a proven necessary correctness test, but ask for a decision before starting an open-ended investigation. Avoid speculative optimizations.

## 4. Deliver

Report the observed result, scope and affected profile, accepted or rejected hypothesis, chosen action, remaining risk and the minimal next validation. Be explicit about unverified causes, untested paths and pending acceptance criteria. Keep the prior working candidate and evidence; continue the authorized phase without waiting on independent issues.
