---
name: arcaos-validation
description: Build, stage, run and verify native OpenJDK candidates and compatibility controls on ArcaOS or an approved OS/2 guest; collect reproducible evidence, regression outcomes and loader accreditation.
---

# ArcaOS build and validation

## Preflight

- Read the applicable approved acceptance matrix and build procedure. Use `docs/baseline/F0/procedimiento-build.md`, the current phase specification and the latest recorded native build procedure; F0's hybrid setup is a reference, not a native recipe. Consult `tools/f2/README.md` and current `tools/f3/` or later phase tools for existing scripts. Do not invent paths or commands when a verified procedure exists.
- Identify the source revision, build profile, exact binary and approved controls. Verify the approved frozen JVM hash before and after staging; preserve accepted artifacts without overwriting them. Use a separate staging tree, known toolchain and isolated loader settings; do not change global CONFIG.SYS or LIBPATH.
- Check target identity, actual OS revision, effective library paths and available resources. Use the configured SSH alias with strict host-key verification and verified credentials. A changed key or inaccessible target is an infrastructure stop; do not bypass verification or guess another address. Request operator assistance if needed.
- Prefer physical ArcaOS for native builds and regression, and the approved isolated OS/2 guest for strict loader and process load/PID churn qualification. Keep experimental destructive or high-load cases within the approved guest and scope.

## Build and execute

1. Reuse the project's build and campaign scripts. For F2 the verified Python utilities and invocation details are in `tools/f2/README.md` (`run_campaign.py`, `campaign.py`, `audit_lx.py`, `check_compiler_headers.py`). For F3 use the relevant native build/test scripts and approved acceptance matrix. Do not use F2 campaign assertions as an automatic F3 oracle.
2. Record resolved tool versions, relevant compile/link inputs and source revision. For a clean build use a fresh output tree and isolated inputs. Keep the historical bootstrap/control inputs separate from the native SDK's compile/link and runtime dependency audit.
3. Use fresh attempt directories, absolute candidate paths, matched workloads, commands and controls. Preserve the exact command, stdout/stderr, watchdog limit, target and wrapper exit status, marker/assertion results, elapsed time when relevant, and host availability. Use the existing watchdog and evidence collectors rather than ad hoc timing loops.
4. Assert data and Java-visible outcomes, not just process exit 0. E.g. verify contents/offsets, class/JAR/header outputs, exceptions, completion order only where contractual, concurrency and resource retirement. For a negative test require its intended diagnostic and status, not any failure.
5. Collect logs and hashes from the target; match the exact staged binary and fixtures to the result. Preserve the first failure and each retry. Distinguish instrumentation runs from product-binary acceptance. When a test fails, use `migration-blocker-resolution` rather than rerunning blindly.

## Prove native dependence closure

- Audit direct and recursive LX import/export records, compile/header/link inputs, resolved module paths, runtime loads and optional fallback paths exercised by the current feature. Preserve ABI/ordinal records wherever the acceptance matrix requires them. An absent direct import is not proof of full independence.
- For strict accreditation use an approved guest where Odin is unavailable in the effective loader search. Follow the corrected `tools/f2/README.md` strict procedure and current phase package. Record boot LIBPATH, BEGINLIBPATH, ENDLIBPATH and LIBPATHSTRICT. The negative probe accepts 2 or 126 only if the failure identifies the requested Odin DLL; an existing DLL with a missing different dependency is not proof of absence.
- Capture modules before, during and after load, and during required Java workloads when qualifying a full JDK. An isolated F2 JVM load is not full JDK accreditation. Do not infer strict absence from one module snapshot on a host with Odin installed. Reuse the exact packaged candidate when the test remains an independent infrastructure task.

## Mandatory target cleanup

- At the end of every build or validation session, whether successful, failed, cancelled or interrupted, remove all temporary directories created by that session on ArcaOS or the test guest, including staging, build-output and test-attempt directories and their contents. Cleanup is mandatory; structure the procedure so it runs on every exit path.
- Before removing directories, stop and retire session-owned processes, release handles, and transfer and verify the required logs, hashes and artifacts in the approved evidence archive outside the temporary directories. Track the exact directories created by the session; never remove pre-existing directories, shared toolchains, frozen baselines or unrelated files.
- Verify that the created directories no longer exist and record the cleanup result. If target access is lost or resources cannot be retired safely, explicitly record cleanup as pending and complete it as soon as access is restored. Do not declare the session fully closed until cleanup is verified.

## Evidence and disposition

Retain source identity, tool inputs, actual guest/revision, command lines, profile, SHA-256 manifest, raw logs, assertions, return codes, resolved module paths and results for controls and candidate. Place evidence in the existing per-phase structure. If a hash or result cannot be established, mark it pending/inconclusive instead of claiming a pass. State accepted scope, pending items, known deviations, and whether the increment is ready for owner approval. Do not advance phase or alter accepted code based on a test alone.
