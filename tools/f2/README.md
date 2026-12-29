# F2 evidence tools

Run these tools from macOS with Python 3.8 or later. They use the existing OS/2
watchdog and `run.cmd` fixtures. Only the LX audit requires `lx_export.py` and
`lx_resolve_imports.py` from the OS/2 toolkit. Python has no package dependencies.

## Audit a native JVM

```sh
python3 tools/f2/audit_lx.py candidate/jvm.dll approved/jvm.dll \
  --output evidence/lx.json
```

The audit compares all 253 export records with the reference, including
ordinals, names, entry types, exported flags and parameter words. It checks
the candidate's actual import module table against the native allowlist and
records Odin import targets and fixup counts for both images. An unexpected
module fails the audit even if its name is outside the Odin list.

To include load and unload evidence, pass `--load-log` and `--load-status` from
the isolated loader probe. It must record the three JNI symbol lookups and
module snapshots before load, during load and after unload. To bind this probe
to the candidate, also pass `--load-hashes`, a GNU `sha256sum` file with the
remote path of the exact JVM loaded. A capture without a hash records the
load observation with `candidate_hash_verified=false`.

For a recursive LX audit add `--module-root` with a flat directory containing
the copied system DLLs and `--module-hashes` with their original remote paths
and hashes. The tool checks the hashes and confirms each path was seen in the
loader snapshot before resolving the graph. The virtual DOSCALLS module is
verified by its presence in the snapshot. The isolated load and LX graph
cover startup of the DLL by the OS/2 loader. Other dynamic scenarios, including
JDK modules loaded during Java execution, require separate evidence.

## Check the strict loader search

Build `test/f2/load-jvm.c` as the standalone `LOADJVM.EXE` with the OS/2 GCC
toolchain and the existing OS/2 JNI headers. Use the rebuilt probe in a new
campaign package with its own checksum manifest. Keep the approved `JVM.DLL`
and the original `F2LOAD.iso` archived with their existing hashes.

Run `LOADJVM.EXE --require-no-odin` with the absolute candidate path and
`LIBPATHSTRICT=T`. Record the boot `LIBPATH`, the session's `BEGINLIBPATH`
and `ENDLIBPATH`, and the stdout and exit status. The probe accepts
`ERROR_FILE_NOT_FOUND` (2) and `ERROR_MOD_NOT_FOUND` (126) when the failure
buffer names the requested DLL, with or without `.DLL` and regardless of
case. A successful Odin load, another error, an empty name or the name of a
dependency fails the check. The probe proceeds to the candidate load only
after all six Odin lookups pass. Retain the separate module snapshot under
the same search settings. [Verified eComStation result](../../docs/investigacion/F2-closure-report.md#verified-ecomstation-result)

## Generate JVMTI sources on macOS

```sh
python3 tools/f2/generate_jvmti.py openjdk/hotspot evidence/jvmtifiles \
  > evidence/jvmti.sha256
```

The script invokes the Java generators and XSLT inputs used by the OS/2
makefiles. Stage the verified output in the fresh build output tree under
`os2_i486_core/generated/jvmtifiles`, after staging the sources. Set
`BootStrapDir` to a path without Java for the native acceptance build. A
missing or stale output then fails the build before any compatibility
bootstrap runs. Build the hybrid control with its historical bootstrap.

## Evaluate a recorded campaign

```sh
python3 tools/f2/campaign.py evidence/native --profile native \
  --binary candidate/jvm.dll --output evidence/native-report.json
python3 tools/f2/campaign.py evidence/hybrid --profile hybrid \
  --binary control/jvm.dll --output evidence/hybrid-report.json
```

Each campaign directory contains `runtime.sha256` with a single remote
`JVM.DLL` entry and may include checksums for the watchdog and other inputs.
Each attempt lives in `case-name-epoch/` with `run.cmd`, `result.log` and
`result.status`. The native profile preserves the historical `hybrid-embedded`
and other `hybrid-*` case names used when the runtime override was unset.

The native checks cover primordial JNI Invocation, concurrency, the final
safepoint, console and Java signals, SMP, Serial, Parallel Old, CMS, G1,
primitive JNI accessors, GA5 JNI, Java exceptions, the startup module snapshot
and the mandatory fence. The hybrid profile checks version, SMP and console.
The expected fence rejection requires both the watchdog code and the matching
diagnostic. CMS requires ordered mark and remark pairs and two shutdown
acknowledgements. G1 requires one record with three worker end times for each
young or partial pause.

Repeat `--case NAME` for a subset. The newest attempt per case decides the
outcome, and missing or incomplete evidence fails the requested campaign.
Prior attempts stay in the report with their diagnostics and checksums. Use
`--strict-retries` to include prior incomplete or failed attempts in the exit
status. The report stores a bounded log tail only for failures. The original
commands and logs stay on disk.

## Run prepared commands on ArcaOS

Prepare a separate JRE tree and the test fixtures as usual. Put each intended
`run.cmd` into a fresh local attempt directory. Its `cd` must name the matching
remote directory, and its single watchdog line must write `result.status`.
Fixtures that must be in the case directory can be staged before the run.

```sh
python3 tools/f2/run_campaign.py evidence/native --profile native \
  --binary candidate/jvm.dll --ssh-host arcaos \
  --remote-root c:/f2-staging \
  --remote-jvm c:/f2-staging/jre/bin/client/jvm.dll \
  --case hybrid-version --case hybrid-fence-required
```

Use the configured SSH host alias. When the address changes, use
`--hostname` with the current address and `--host-key-alias` with the verified
key entry. The runner uses strict host verification and batch authentication.
It checks the staged JVM before and after the run, uploads the prepared
command, verifies each downloaded result against the remote hash and keeps
a `run.json` receipt. It rejects existing results so a retry uses a fresh
attempt directory. Run `campaign.py` to judge the outcomes after collection.

## Verify fatal reporter ownership and exit

```sh
python3 tools/f2/check_fatal_reporters.py evidence/fatal \
  --output evidence/fatal-report.json
```

The checker verifies one fatal report matching the PID reaped by the watchdog,
the order of both reporters during the primary reporter's `OnError` hold,
exit code 1, and the host response after the process exits. Use
`--instrumented` for the bounded observer build with DOS sleep intervals of
0, 25 and 25 ms.

## Check the compiler's header graph

Archive the product build's GCC `.obj.d` files from a fresh output
directory. The checker inventories dependencies by translation unit and
rejects Odin SDK paths and known Win32 umbrella and wrapper headers.

```sh
python3 tools/f2/check_compiler_headers.py evidence/compiler-graph.zip \
  --output evidence/header-report.json
```

Use `--inventory` on the pre-migration graph to record which units still
included SDK headers.
