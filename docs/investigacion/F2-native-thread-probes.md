# F2 · Isolated native thread lifecycle probes

The approved scheduler-yield Core remains the functional HotSpot reference. This experiment builds a separate LX console executable and an Odin-registered observer DLL. It compares Odin `CreateThread` as the positive control, `DosCreateThread(CREATE_SUSPENDED)` followed by `DosResumeThread`, and kLIBC `_beginthread` with a closed OS/2 start event. The kLIBC route is a native candidate with a C runtime entry path. All workers use the same publication and completion checks. [Probe source](../../test/f2/thread-lifecycle.c) · [DLL observer](../../test/f2/thread-observer.c) · [Lifecycle proposal](../especificaciones/F2-native-thread-lifecycle.md)

## Environment and procedure

Use the physical ArcaOS 14.103 toolchain from F0, with GCC 4.5.2, ILINK 5.0, and the F0 Odin 0.8.9 release import libraries and isolated runtime. Compile both C sources with `-std=gnu99 -Wall -Wextra -Werror -O2 -Zomf -D__WIN32OS2__ -DOS2EMX_PLAIN_CHAR` and the Odin `include/Win` and `include` directories. Link with `kernel32.lib` and `libwrap.lib`. Build the observer as a DLL using `-Zdll -shared` and its module definition. Run the executable from the isolated directory with the observer and F0 Odin runtime first in the process library path and `LIBPATHSTRICT=T`. The console program registers its executable and observer with Odin. Two independent processes each ran nine cases and exited with code 0. [F0 runtime provenance](../baseline/F0/entorno.md#preparación-aislada-en-arcaos) · [Observer module definition](../../test/f2/thread-observer.def)

The probe identifies the loaded implementation through `DosQueryModFromEIP`. `GetCurrentThread` resolved to the isolated F0 `KERNEL32.DLL` and `_beginthread` resolved to `LIBCN0.DLL`. The LX tables independently show `__beginthread` forwarded from `LIBC063` through `LIBC066` to `LIBCN0`, using ordinal 446 at both steps. Name-only module lookup failed with 126 for `KERNEL32.DLL` and `LIBC063.DLL`. The function address and LX evidence identify the active modules. The runtime files were hashed on ArcaOS.

## Observations

| Check | Odin positive control | Suspended DOS thread and gated kLIBC thread |
|---|---|---|
| Publication | The worker remained behind the start gate until the creator released publication. | The DOS worker also remained kernel-suspended until resume. The kLIBC worker could reach the start event before publication and could pass it only after signaling. The publication mutex was released before any bridge or payload call. |
| Stack and thread-local state | The stack sample was within the measured TIB bounds. Callback entry ESP modulo 16 was 0. The worker's native TLS word started at zero and the parent's word stayed intact. | Both matched the TIB and TLS checks. Callback entry ESP modulo 16 was 8. The compiler assembly confirms that the probe measured entry ESP from the saved frame. Basic allocation and independent worker `errno` worked in both alternatives. These operations do not establish complete kLIBC cleanup for a bare DOS worker. |
| FS and floating-point context | The LX worker entered with its native FS selector, x87 control word `0x027f` and MXCSR `0x1f80`. | The default bridge left FS unchanged. Forced entry switched FS and leave restored it. The x87 control word remained `0x037f` through bridge entry and leave. MXCSR was `0x1f80`. |
| Handle while live | The worker obtained its Odin handle. A duplicate reported `STILL_ACTIVE` and an immediate wait timed out. | After bridge entry, both alternatives obtained an Odin handle with the expected packed PID/TID, duplicated it, and queried normal priority and live status. `GetThreadTimes` and `GetThreadContext` on the live worker did not succeed on any of the three paths, including the control. |
| Logical finish, bridge leave and OS completion | OS/2 reported 294 (`ERROR_THREAD_NOT_TERMINATED`) while the finished payload and cleanup checkpoint were held. After the release gate the kernel wait completed and the duplicate became signaled with exit code 0. | OS/2 also reported 294 at both gated checkpoints and then completed the join. After bridge leave the worker still obtained the same borrowed Odin handle. After native OS termination the duplicate still reported 259 (`STILL_ACTIVE`) and the wait timed out with 258. The owner closed the duplicate successfully. |
| DLL notifications | The intentionally registered DLL got one thread-attach event before the payload and one thread-detach during actual thread exit. | The observer got zero thread-attach and thread-detach events in both alternatives, including when FS switching was forced. |

The cancellation case kept publication false and released the blocked worker only to retire it. The second failure injection occurred after publication and bridge entry, before the payload. Both native alternatives skipped the payload, cleared their native TLS value, reported cleanup and joined. In the second case the Odin handle was still visible after leaving the bridge. The test acquires the five events and publication mutex before creating the worker, releases the mutex before signaling or resuming, and closes acquired duplicates and the synchronization objects after the observed OS exit. The failure cases exercise cooperative rollback. They do not inject kernel/CRT allocation failure, a failed resume, callback reentrancy, or HotSpot's actual lock graph.

The observer establishes notification behavior in a controlled Odin-managed module. Actual GA5 library initialization, PM behavior, guard exceptions and unwinding were outside this isolated run. The result also leaves long-run kLIBC and Odin resource retention unmeasured. A positive probe exit means the publication and cleanup checkpoints were correct and the negative compatibility observations were recorded.

## Recommended order

Keep Odin as the owner of mixed HotSpot threads for the next integration step. The public context bridge supplies current-thread identity, an Odin handle that can be duplicated while the thread is live, and a reversible FS boundary. It does not supply the measured Odin thread exit bookkeeping, DLL notifications or x87 normalization. Comparing that behavior with `Win32ThreadProc`, `HMDeviceThreadClass::ResumeThread`, and `ODIN_ThreadLeaveOdinContext` in the reference Odin source shows that filling those gaps inside HotSpot would replicate lifecycle machinery.

1. Migrate consumers that have an independent native contract first. Start with interrupt events and owned thread completion. Then separate identity, priority and diagnostics from the Odin handle where OS/2 supplies a verified equivalent. Preserve the existing handle for still-dependent consumers and measure each change against the approved Core.
2. Validate stack guards, exceptions, generated call boundaries and FPU setup before changing worker ownership. Keep mixed workers on Odin until the remaining GA5 DLL notification and Win32 TLS consumers are retired or a supported bridge demonstrates the required lifecycle.
3. Recompare suspended DOS creation and gated kLIBC creation on the reduced native dependency set. Check cancellation, normal teardown and CRT cleanup in the selected worker classes. Keep both alternatives eligible. F2-003 is a criterion for acceptance of the complete thread component and is independent of these initial probes.

[Reference lifecycle and acceptance](../especificaciones/F2-native-thread-lifecycle.md) · [F2-003](../incidencias.md#f2-003--concurrent-jni-attach-and-detach)

## Evidence

| File or runtime image | SHA-256 |
|---|---|
| Probe build log | `c66ed8fa16d817297648f01837ab2ab8fed0dd7345bfeee6f085cb1c3c168b5a` |
| Console probe | `4302a882375384a66f8d17ea7edeb7eb838641f08ec35e73ac0f5b910348e77c` |
| Observer DLL | `c402c4a5163328606a3e9dc6ccaff15be3aa9e6600dcafd1cabbda9b0b5ba644` |
| Callback assembly | `f15a76464bfe663f0ee860961830681e921af5bc8dfa1a7d0c1971a2d7077357` |
| Probe log, 18 cases | `b23bae8ac52cf96f79a5b56d6a3434cac23b8cceca87894b779ee4fca4fdd173` |
| F0 Odin 0.8.9 `KERNEL32.DLL` | `cdfb8219bd0e716c44dc724cf63c856e971b9c5b299a3beeb8a11339efaea80c` |
| kLIBC `LIBC063.DLL` | `da94a654da233cf19bc373188776f481f24bf5f9949bdb4e607162c5eda18352` |
| kLIBC `LIBC066.DLL` | `4003aadd833d431716fb26da11dd8baf6e409b52485080b21a24d12eee50ee50` |
| kLIBC `LIBCN0.DLL` | `bdfead400fb6e8a4ac317c37c84dd1ee7edcb908fc2a446e5910dd78aa091f45` |
