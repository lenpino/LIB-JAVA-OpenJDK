# F2 · Isolated ProcessImpl probes on ArcaOS

A DOS helper is the strongest candidate for isolating child setup from the JVM. In the installed kLIBC, the tested `posix_spawn` file actions temporarily changed the parent's real stdout handle. Both helper paths returned a helper PID distinct from the payload PID. The DOS helper proved it can own, destroy and reap the payload through a private control pipe. It also exposed requirements for selective inheritance and interruptible stream I/O before integration. [Approved proposal](../especificaciones/F2-native-processimpl.md) · [Probe source](../../test/f2/process-probe.c)

## Environment and methods

The tests ran on the physical regression system, OS/2 4.50 revision 14.103, with GCC 4.5.2 and the F0 kLIBC runtime. Its LX tables route the probe's POSIX spawn imports through `LIBC063` and `LIBC066` to `LIBCN0`. The tables contained `posix_spawn`, `posix_spawnp` and file actions for dup2, close and open. They contained no child-directory action or `spawn2` entry. The [native thread probe report](F2-native-thread-probes.md#evidence) records the hashes of these runtime files. The process executable uses DOS and kLIBC and imports no Odin interface directly.

Compile `test/f2/process-probe.c` with `gcc -std=gnu99 -Wall -Wextra -Werror -O2 -Zomf`. Run from a scratch directory with a `child-dir` subdirectory and a bounded invocation for each mode. The parent was launched with stdout and stderr redirected to a log so that the observer could distinguish a file from a pipe. It sampled the DOS current directory and the types of handles 0, 1 and 2 from a sibling native thread. Child identities came from the DOS process information block. The direct native pipes requested a capacity of 4,096 bytes. Source and result transfers were verified by comparing full SHA-256 values on both systems.

IBM CP1 and CP3 specify `DosExecPgm(EXEC_ASYNCRESULT)`, the specific-child form of `DosWaitChild`, process-only `DosKillProcess(DKP_PROCESS)`, `DosCreatePipe`, `DosDupHandle`, and `OPEN_FLAGS_NOINHERIT` for `DosSetFHState`. The ABI and status definitions were checked against the Toolkit `BSEDOS.H` and `BSEERR.H`. The public [LIBC Next project](https://github.com/bitwiseworks/libc) provides upstream lineage. The behavior below comes from the installed binaries.

## Launch, ownership and destruction

| Path | Observation |
|---|---|
| kLIBC `posix_spawn` plus file actions | The returned PID belonged to the payload. The payload verified its environment and the inherited directory. A concurrent thread observed the parent's stdout change from type 0 (file) to type 2 (pipe) and back. There were 325 changed samples in the recorded direct run. The working directory remained unchanged in those samples. |
| Direct `DosExecPgm` | The returned PID belonged to the payload. The cooperative fixture used three inherited numeric handles in its original directory. The observer saw zero changes in 227,448 samples. This launch mechanism alone supplies no child-local redirection or working directory for a generic executable. |
| kLIBC `posix_spawn` launching an `execv` helper | The payload ran in `child-dir` and reported the helper as its parent. The original PID therefore remained the helper PID across the tested `execv` path. The initial spawn with file actions showed the same transient stdout replacement in the JVM-equivalent parent. |
| DOS helper | The initial `DosExecPgm` only passed numeric handles. The helper mapped them onto its own standard handles and changed its own directory before launching the payload. Each payload reported the helper as parent and exited with 37, which reached the original parent. The observer saw zero changes in 90,523 samples, covering the stream and control cases. |

The two direct paths exercised eight timed exit/destroy attempts each. Each test reaped its specified child once, preserved a sibling's exit code 19 and rejected a second collection. The pending exit status of another child remained available while 16 further children were created and reaped, without PID reuse in that sample. This is observed retention during the test. It does not establish an identity guarantee across PID wrap or with unrelated process creators. A missing executable failed before returning a child in both direct paths.

The kLIBC route reported signal 9 for three destructions and natural exit 37 for five results. One successful destroy request raced with natural exit and the natural result remained observable. The DOS route reported one termination with reason 3 and code 0, four cases with reason 0 and code 127 after a successful kill request, and three natural exits with code 37. The fixture emitted one libgcc mutex assertion and SIGABRT report during that kill sequence. The original caller continued and reaped its children. Preserve both DOS result fields and compare the Java-visible mapping with GA5 before relying on one numeric code.

In the helper control cases, the parent sent destroy through a pipe to the helper that owned the payload. Destroy while live produced DOS reason 3 and code 0. Destroy after natural exit preserved code 19 and the helper did not send a kill. Closing the control channel without a destroy request also preserved code 19 and the helper reaped the payload. The original parent reaped the helper separately. The probe used deliberate control EOF and kept the status reader open. It did not model a JVM crash, helper failure or complete loss of both channels.

A supplementary case released two DOS launchers from the same gate. The resulting children had distinct PIDs, received a quoted argument containing a space and a separate empty argument, and exited with code 0. Both inherited the same unprotected pipe handle. Neither inherited the handle marked `OPEN_FLAGS_NOINHERIT`. This demonstrates the risk of overlapping launches sharing a temporarily inheritable handle. It also confirms the limited quoted-argument cases for the fixture's kLIBC payload.

## Pipe behavior

All four launch paths carried 262,144 verified bytes on each of stdin, stdout and stderr concurrently. A second run closed the parent stdout reader after 16,384 bytes while stdin and stderr completed their full 262,144 bytes. The child stdout writer handled the broken pipe and both other streams completed.

The supplementary merge case duplicated one pipe writer onto both standard output handles in the DOS helper. The parent received the expected stdout byte, then the stderr byte, then EOF.

For both the DOS and kLIBC anonymous pipe modes, a separate experiment held a reader on an empty pipe and then closed that same read handle or descriptor from another thread. Close completed. The blocked read remained pending, the writer reported a broken pipe, and closing the writer still left the read pending at the 1.5-second observation limit. The event wait returned 640 (`ERROR_TIMEOUT`). Both modes intentionally returned failure after the measurement. Closing a raw endpoint from another thread is insufficient as the cancellation mechanism for the Java stream adapter.

## Recommended implementation direction

1. Prototype a DOS helper that owns a single payload. Keep directory selection and descriptor remapping inside the helper. A startup response should confirm the payload was created before Java publishes a process object, and carry the OS error if creation fails. Give the helper one completion owner that serializes destroy and reaping, reports the raw outcome, and caches a terminal result for the JVM's completion owner. Route destroy to that owner and retire the helper separately.
2. Establish an isolated transport for concurrent launches before selecting the helper. The inherited-handle fixture proves the data flow. The complete backend needs explicit protection against a concurrent foreign child keeping one of those pipe ends alive. Evaluate an independently opened local transport or a verified handle inheritance mechanism. Confirm a cancellable stream adapter under blocked reads and writes, and ensure close prevents reuse until pending operations have retired.
3. Compare the resulting startup, quoting, environment, merge, failure and destroy behavior against GA5, including status mapping for forced termination. Integrate creation, streams, status, interruptible wait, destroy and reaping as one backend once the isolated requirements hold. Keep the GA5 `JVM_GetThreadInterruptEvent` entry point and borrowed Odin handle for legacy consumers. Java interruption in the new backend should apply to the waiter and leave payload ownership with its completion owner. [Compatibility contract](../especificaciones/F2-native-processimpl.md#compatibility-during-coexistence)

## Evidence

| Verified artifact | SHA-256 |
|---|---|
| Matrix build | `58c3bc2f9cd2f07710bf9c676b2a36e8bc7579190ce9280c8422dccf905e07b3` |
| Matrix executable | `0845b790f86b2c91cfd85791e6b56eed6d6c09e871fbfecaa85a2c622fd60e3f` |
| kLIBC direct log | `6302073341ee1c3c99e87ea8f41cb5c43860fea116c755a2be2011c43a13fab0` |
| DOS direct log | `3c579e2e1bba1321aaa422e43d48d1fe56ddb7bdefdfea31344cf5486523984d` |
| kLIBC helper log | `6e13f61db0f2ea0b694a0ad537e2d280bbdb498c9500365ea88adea9fb783738` |
| DOS helper log | `94f5cbbe9eae066843e3ab06a2ed93a5ceb4528a39ba4e230cdd3eabeb81672c` |
| kLIBC pending read and close log | `712368b6820194c15d7754ec87a948442434030f759f954816e3ac157ec9234e` |
| DOS pending read and close log | `bc7962fa4a3e5076bed20d4a1c0a0bf426f4881d4d062f89e8d9fe237a9f2145` |
| Supplementary executable | `fb124f53d5b4332c1f8c9df696cc840b6ef8f07d06d3b188503d813c6b9d8514` |
| Supplementary arguments, inheritance and merge log | `62c77ae0788f8316c43669aa66892f2b18d96ccb06e4006f7f3c0e14648e7e8f` |

The direct DOS, DOS helper and supplementary modes exited with code 0. The two kLIBC spawn modes exited with code 1 because they detected mutation of the parent stdout. Both pending-read modes exited with code 1 as described above. The probes used the existing F2/F3 split. F2-003 remains an acceptance criterion for the complete thread component. G1 and CDS remain open for separate validation. [Roadmap](../arquitectura/roadmap.md#approved-f2-and-f3-sequencing) · [Issue register](../incidencias.md)

## Named-pipe follow-up

The [named-pipe follow-up](F2-process-named-pipes.md) demonstrated concurrent helper-backed streams with non-inheritable JVM-side handles, readiness and closure notifications, and event-driven retirement of empty reads and full writes before handle closure. It narrows the remaining transport work to peer ownership, failure recovery and Java contract validation.
