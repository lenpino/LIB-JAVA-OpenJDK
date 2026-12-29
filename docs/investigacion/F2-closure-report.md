# F2 HotSpot Core closure report

**Status: F2 closed with the owner's formal approval on 2026-12-29. The
approved candidate passed strict loader validation on eComStation and remains
frozen.**

## Scope and acceptance

The owner approved the final build, audit and regression on 2026-12-28 and
froze the candidate source and binary. The owner accepted eComStation as an
accreditation environment alongside ArcaOS and formally closed F2 on
2026-12-29 based on the verified eComStation load and Odin absence evidence.
F3 is open for execution-plan review. Implementation requires a separate
decision. [F3 execution proposal](../especificaciones/F3-core-jdk-execution.md)

CDS archive creation, startup with required sharing and SMP with required
sharing passed with `-XX:PermSize=32m -XX:MaxPermSize=64m` on the approved
Core configuration. F2-004 remains open for dumps with default sizing. This
increment used the approved evidence and performed no additional CDS diagnosis.
[F2-004 record](../incidencias.md#f2-004--cds-archive-validation)

The historical issue register remains authoritative. F2-008 remains open
for the hybrid route. Retain its guard-page signature and resume diagnosis
only on recurrence or new causal evidence. The approved native regression
recorded no recurrence. Other open, deferred and resolved incidents retain
their recorded dispositions. [F2-008 record](../incidencias.md#f2-008--intermittent-guard-page-exception-in-the-smp-control)

## Compiler boundary

The pre-migration product dependency graph identified two translation units
with remaining Odin SDK includes. GCC recorded 73 such headers for
`os_windows.obj` and 54 for `os_windows_x86.obj`. Their umbrella headers
also brought in Win32 GUI, COM, OLE and multimedia declarations.

Core now compiles the shared Windows sources against native OS/2 and kLIBC
declarations. The native exception record and register context go directly to
the existing fatal reporter. The native reader checks the OS/2 register-group
flags. The Odin include and development library paths are selected only for
the hybrid build. This graph and the clean build cover the approved 32-bit
product Core profile. JVMTI inputs are generated before transfer by the existing
Java generators on macOS. All seven generated source files matched the GA5
outputs after line-ending normalization.
[Build input generation and graph verification](../../tools/f2/README.md)

Linux and Solaris read their native machine contexts in the x86 frame and
fatal diagnostics helpers. The OS/2 Core follows that contract with
`CONTEXTRECORD`. The hybrid follows the Windows context layout.
[Linux x86](../../openjdk/hotspot/src/os_cpu/linux_x86/vm/os_linux_x86.cpp) ·
[Solaris x86](../../openjdk/hotspot/src/os_cpu/solaris_x86/vm/os_solaris_x86.cpp) ·
[Windows and OS/2 x86](../../openjdk/hotspot/src/os_cpu/windows_x86/vm/os_windows_x86.cpp)

The clean build used an empty output tree with the pre-generated JVMTI inputs,
GCC 4.5.2, kLIBC, the established OS/2 linker and a verified native GNU make.
The private command file omitted Odin from the compiler and linker search
settings and set `BootStrapDir` to a path without Java. The staged object-list
recipe selected the system Bash explicitly. The project rule for the LX
definition now uses portable `printf` to produce the same export declarations
under the native and compatibility shells.

The build exited successfully. The Python audit examined all 436 C and C++
dependency files and found zero units with Win32 or Odin SDK headers. The
remaining assembly source, `os2_x86_32.s`, has no include directives.

## Binary independence

The clean native `jvm.dll` has SHA-256
`ae36d12580d52fffdb9853d9956976b39e73315e94832c7601ad84b264b4a7bd`.
The LX table preserves all 253 export records. Its direct imports are
DOSCALLS, GCC452, LIBC063 and NLS, with zero Odin targets or fixups. The
recursive LX graph resolves ten native modules including the JVM.

The isolated DOS loader opened the exact candidate, resolved all three JNI
Invocation exports, reported zero running VMs and unloaded it. Module counts
were 16 before load, 17 during load and 16 after unload. JVM.DLL was the only
module added. The module names and hashes were verified against the
standalone loader capture.

The dynamic checks on the same candidate exercised missing `hsdis-i386.dll`,
disabled diagnostic attach and timer-resolution services, unsupported large
pages, and a missing absolute agent path. The interpreter run continued and
captured the native JVM with the eight Odin modules already attributed to the
compatibility JRE. The missing agent stopped startup with code 1 and the
native `DosLoadModule` error.

The rebuilt hybrid retained 253 export records and 99 Odin targets. Its
version, SMP and console controls passed.

## Native regression

The Python campaign accepted 17 cases and the expected rejection of
`-XX:-UseMembar`, with no failed or incomplete attempts. It covered the
primordial JNI entry and recovered stack overflows, concurrent JNI attachment,
console and Java signals, SMP, Serial GC, Parallel Old, CMS, G1, the final
safepoint, JNI field accessors, the GA5 JNI calling-convention fixtures,
Java exceptions and the startup module snapshot. F2-008 did not recur in
this native campaign and remains in the incident register.

The VMThread observer verified that `DestroyJavaVM` returned with zero
enumerated VMs while the CRT callback was held. Java daemon progress remained
stopped after the observer released the callback. The previously approved
resource ownership and final safepoint evidence remains applicable.
[VMThread contract](F2-shutdown-ordering.md#physical-arcaos-validation)

## Fatal reporter contract

The production fixture starts two faulting Java threads. The first owns the
report and enters `OnError`. The release command lets the second reporter
fault while the first remains in `OnError`. The second reporter identifies
itself once and stays out of the ownership and process-exit paths. The first
completes `OnError`, and the watchdog reaps the same JVM PID with normal
process termination and exit code 1. The console and file report agree on the
owner PID and TID. Neither reporter returns to the fixture. An independent
command confirms that ArcaOS responds after the crash.

The clean product candidate reproduced this result with primary TID 10 and
secondary TID 9 in the JVM reaped by the watchdog.

The bounded observer recorded three successful native sleep returns in the
secondary reporter before the owner exited `OnError`. The injected zero-length
sleep was followed by two 25 ms sleeps. The separate finite-delay test covers
the actual early DOS return code 322 and restoration of the caller's FS.
[Fatal reporters fixture](../../test/f2/FatalReporters.java) ·
[Evidence checker](../../tools/f2/check_fatal_reporters.py) ·
[Native timing evidence](F2-native-timing-probe.md)

## Strict loader gate

On physical ArcaOS 4.50 revision 14.103, the strict absence probe still resolves
six Odin DLLs through the global `C:\USR\LIB` search path with private extended
paths. The strict probe stops before attempting to load the JVM. The ordinary
standalone probe completed the JVM load and unload.
The Java workload uses the isolated compatibility JRE to exercise the native
JVM through the launcher and JNI.
[Loader evidence and framework](F2-odin-residual-dependencies.md#f2-closure-verification)

The packaged strict test on the original eComStation RC6a installation
reported OS/2 4.50 revision 14.097. The boot `LIBPATH` included
`C:\ODIN\SYSTEM32`. The six Odin lookups resolved there with return code 0,
and the package reported `F2 STRICT LOAD FAILED` before trying to load
`JVM.DLL`. The environment and failure captures are in the private evidence
archive under `ecs-oldpc-control/` with `SHA256SUMS`.

Before the validation clone was created, the VirtualBox inventory contained
one registered eComStation guest. The host supports a dedicated ArcaOS x86
guest. The owner prefers a fresh ArcaOS installation for
the permanent test environment and accepts a full clone of a suitable ArcaOS
installation. The checked inventory contains neither ArcaOS installation media
nor a bootable ArcaOS guest. The approved eComStation guest is eligible for
the same gate. A dedicated linked clone, `OpenJDK F2 eComStation`, was created
from an existing OldPC snapshot. Strict acceptance requires the Odin absence
probe and the positive isolated LX load to pass in the same guest. Preserve
the tested guest as the baseline for later native runtime work.
[Permanent VM assessment](F2-odin-residual-dependencies.md#permanent-native-test-vm-evaluation)

In the clone, the boot `LIBPATH` was changed to omit `C:\ODIN\SYSTEM32`
and the original configuration was backed up. The recovery console booted
with the revised `CONFIG.SYS`. The test session recorded `LIBPATHSTRICT=T`,
`BEGINLIBPATH=S:\;` and an empty `ENDLIBPATH`. Both the captured and direct
invocations of the packaged script displayed the ISO manifest and stopped
before reporting a loader verdict. The captured `STRICT.LOG` was empty.
The partial records are in the private evidence archive under
`ecs-clone-recovery-console/` with `SHA256SUMS`. The maintenance desktop
boot stalled after its driver messages and provided no command session.
The ten package files were copied from the ISO to the clone's hard disk. The
byte comparison did not complete successfully, and the diagnostic invocation
of `LOADJVM.EXE` from disk gave no result. That attempt provides no candidate
validation. The maintenance and disk captures are in
`ecs-clone-environment-checks/` with `SHA256SUMS`.

An authenticated SSH session on the current OldPC installation confirmed
OS/2 4.50 revision 14.097 after the owner started its SSH service. A second
linked clone was taken from a live snapshot of that installation. The clone
reached the boot manager and stalled before an interactive session during
separate boots with NAT and with the network adapter disabled.

### Verified eComStation result

The owner started `OpenJDK F2 eComStation` and ran `F2RUN.CMD` from the frozen
`F2LOAD` disc in 4OS2 3.07. The native command interpreter confirmed OS/2 4.50
revision 14.097. `CONFIG.SYS` showed the revised system `LIBPATH`. The test
used `LIBPATHSTRICT=T`, `BEGINLIBPATH=S:\` and an empty `ENDLIBPATH`.

All six Odin lookups returned `2` with the requested module name in the
failure buffer. IBM documents `2` as `ERROR_FILE_NOT_FOUND` in the OS/2
Toolkit Control Program Programming Reference, *DosLoadModule*, under return
codes. The packaged absence probe requires `126` (`ERROR_MOD_NOT_FOUND`), so
the batch printed `F2 STRICT LOAD FAILED` and stopped before the JVM load.
The six `ERROR_FILE_NOT_FOUND` results identify the requested Odin files as
absent from the effective search.

The same console ran the unchanged `S:\SNAPSHOT.EXE S:\JVM.DLL` with the
same search settings. The probe loaded that exact path, resolved all three
JNI Invocation exports, reported zero created VMs and unloaded the image.
The complete snapshots contained 57, 58 and 57 modules. `S:\JVM.DLL` was the
only addition, the final set matched the original set, and the module scan
found no Odin paths. Host verification matched the mounted ISO and its
`JVM.DLL` to their frozen SHA-256 digests. The two runs together satisfy the
strict loader gate. The original ISO and both probes are preserved.

The original logs, host verification and captures are archived
under `ecs-4os2-validation/` with `RAW-EVIDENCE.sha256` and `SHA256SUMS`.
The `F2 strict loader verified` VirtualBox snapshot preserves the validated
clone with the frozen ISO mounted. Its UUID is
`d983a48f-78bf-4340-8c26-9bc4715ffa9e`.

### Verification criterion for future campaigns

The standalone probe source accepts `ERROR_FILE_NOT_FOUND` (2) and
`ERROR_MOD_NOT_FOUND` (126) only when the failure buffer identifies the
requested module by name, with an optional `.DLL` suffix and a
case-insensitive comparison. Empty names, different module names and other
return codes fail. This prevents a missing dependency from being counted as
an absent Odin module. The archived ISO retains the original predicate and
its observed `FAILED` line. Use a separately built probe and checksum manifest
for a new campaign. The updated source passed 13 host-side checks using a
stubbed `DosLoadModule`, including acceptance of both absence codes and
rejection of missing dependencies, empty names and unrelated errors.
[Strict loader procedure](../../tools/f2/README.md#check-the-strict-loader-search)

Record the guest release, the active boot `LIBPATH` and the test session's
`BEGINLIBPATH`, `ENDLIBPATH` and `LIBPATHSTRICT`. Run `F2RUN.CMD` from the
mounted `F2LOAD` disc and retain the console result, `C:\F2AUDIT\STRICT.LOG`
and `C:\F2AUDIT\MODULES.LOG`. Verify the Odin absence results, the loaded
JVM path and successful JNI export lookup and unload. Review the before,
loaded and unloaded module lists for Odin. If the package stops on
`ERROR_FILE_NOT_FOUND` for all six requested modules, retain `STRICT.LOG` and
run the frozen `SNAPSHOT.EXE` against `JVM.DLL` from the same optical drive in
the same session. Save its output as `MODULES.LOG`.

The verified candidate, initial source transfer archive, generated JVMTI
inputs, read-only `F2LOAD.iso` and technical evidence are archived outside the
repository with `SHA256SUMS`. The build scripts verified each transfer by
checksum. After the initial archive was transferred, the staging scripts
overlaid `os_windows_x86.cpp` and `vm.make` before the clean build. The final
HotSpot source is recorded in commit `524870918a594120eeaf2ef337da65c498e881a8`
and preserved in `hotspot-final.zip` with `FINAL-SOURCE.sha256`. The final
ZIP contains the same 3,798 files as the initial archive and differs only in
those two transferred files.

The ISO manifest records the JVM, both native probes and their kLIBC and GCC
runtime files. The hash of `JVM.DLL` extracted from the ISO matches the frozen
candidate.

## Evidence hashes

| Artifact | SHA-256 |
| --- | --- |
| Final native `jvm.dll` | `ae36d12580d52fffdb9853d9956976b39e73315e94832c7601ad84b264b4a7bd` |
| Initial source transfer archive `hotspot.zip` | `3cd772cee08ccff16c2ef06704d7ddb1698c36e3e47f2d8fb42887b56e474035` |
| Final HotSpot source archive `hotspot-final.zip` | `f92937a8a58663ca72a949546acf6b68a79e1f5204f7e226a117cf26e9a91aba` |
| Generated build inputs `jvmti.zip` | `c8edb466f7e05ec723f4ca44687485dc5b557e3cf2093c6bda2dc272c57bb0e1` |
| Clean build log | `5aff5ec8840244cf25b5f42b96516485ac851f199e3767fc81081684227697c5` |
| Compiler graph report | `a5c45ad24c97ca56ea3d167677ca0255ddc86d085807339734bf1a6400a56ad6` |
| LX and isolated load audit | `dc9bf5bf6a7e3e9a62b74540905e2d81585664ecd28622d9429051ec90d20601` |
| Native regression report | `1e142a7139acb3e1a3a3c162f3ed19a3261c96d7b5b82511cbc99c73bf6d6ca9` |
| Hybrid regression report | `053785978c70583a84f16e15e033ef52ea17f7528d9c92210ae94c338588b600` |
| Product fatal reporters report | `53ad2d8ba54add75aad3c639e4a02311e13a42248dbae9363ff7d412cabf0232` |
| Instrumented fatal reporters report | `f9b47173f8d0af9a9570080d2c0433d8678f761c16af979167f0a18fec357d07` |
| Strict loader control log | `de2e6420f364f3f007e2b7536c5fc4d513cf4ce97da7add25fb0d4c8bc9b25cb` |
| eComStation control environment capture | `5fbcac7105e7c37867fcd36d9709a295d570a6771a0ecc8370fcdb3bdf2663fc` |
| eComStation control failure capture | `a0a99e252e1379c17839df2327c670d3226db38cf336fb1636a863dfd62dd503` |
| Strict Odin search log on the validated eComStation clone | `9a641274bc900e23df051490162e4b132978f25aa3145fffaf774f18cf30d804` |
| Native load and module snapshots on the validated eComStation clone | `53b7faf2a988f8358766b7dc62aa01d9ae3f079da1932bde55765fbb10d98e86` |
| Strict test ISO | `40f54699e31e7f34cf13e36cddff15805d0794bbd004ea14d334a82c0a8358e1` |
