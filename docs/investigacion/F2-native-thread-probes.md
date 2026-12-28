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

1. Migrate consumers that have an independent native contract first. Start with interrupt events and owned thread completion. Assess identity and diagnostics against their existing contracts. Priority stays with the thread owner during coexistence under the later decision. Preserve the existing Odin handle for its remaining consumers. [Thread priority contract](../especificaciones/F2-native-thread-lifecycle.md#thread-priority-contract)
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

## Stage 4 kLIBC entry on the closed Stage 3 Core

The extended guard fixture used kLIBC `_beginthread` to create a committed native stack. Its callback set the same x87 configuration as the OS/2 launcher, entered the measured Odin context bridge and attached to the Stage 3 JVM. The same native thread performed three attach, Java call and detach cycles. Each Java call used a park permit, observed and cleared interruption through `Thread.sleep`, and ran the existing JNI exception-chain probe. With the default priority policy, Java priorities 3 and 7 read back as Odin priorities -1 and 1 and native TIB2 values `0x0200` and `0x020f`, respectively, on that live bridged worker. Native execution after detach succeeded each time. The system guard on the first page kept its attributes and HotSpot's three pages returned to read/write with their previous contents. The callback returned through kLIBC, and the parent checked the DOS wait result and the separate completion status. [Native fixture](../../test/f2/guard-contract.c) · [Java callback](../../test/f2/GuardContract.java)

This establishes the kLIBC entry as a candidate that can execute the current Core's Java and JNI services with the existing bridge. It covers a borrowed JNI attachment. The first HotSpot-owned ordinary worker still needs its publication gate, priority and handle transition, and a profile with verified DLL notification requirements. The earlier observer and physical termination results remain the controls for those cases. [Ordinary worker proposal](../especificaciones/F2-native-thread-lifecycle.md#first-native-worker-candidate)

| Stage 4 entry evidence | SHA-256 |
|---|---|
| Closed Stage 3 Core | `8bdfedccea4d54a00f92aa6010eac83d9e6e016d854a45fff1368d8673f6a12c` |
| Extended JNI fixture | `035ee9c6c922f27339cca03aff0754a718bbdc1c05a3fd75caa17fce38e807a3` |
| kLIBC Java and JNI callback log | `5410f15fc637dd7ea3264661e24eaf0fec08ea7327f2248e0ba227bdf0a93b90` |

## First HotSpot-owned ordinary Java worker

The Core product candidate built on physical ArcaOS 4.50 revision 14.103 with GCC 4.5.2 and ILINK. Use `OPENJDK_OS2_NATIVE_JAVA_THREADS=1` to select the kLIBC route. The comparison uses the closed Stage 3 image and the same candidate with the variable unset, each in the isolated GA5 JRE with `-client -Xint -Xms8m -Xmx64m -Xss256k -XX:+UseSerialGC`.

On the selected kLIBC route, the ordinary-worker probe measured a 256 KiB committed stack with a system guard at its base, three adjacent HotSpot guard pages, and a writable committed page above them. The same worker reported native priority `0x0200` at entry and `0x020f` after changing from Java priority 3 to 7. Two Java stack overflows recovered. The SMP workload, parker contract, 128 interrupt rounds with 384 posts, and the shutdown hook completed. [Ordinary worker probe](../../test/f2/GuardContract.java) · [Native layout check](../../test/f2/guard-contract.c)

The follow-up requested a stack of `Long.MAX_VALUE` bytes. The start reported `OutOfMemoryError` and the Java thread remained in `NEW`. In the same process, an ordinary worker then started and repeated the priority and stack overflow checks. The later cleanup test covers cancellation after readiness. Additional priority policies and compatibility qualification remain pending.

The LX comparison found 253 JVM exports with the same names, ordinals and calling metadata, the same seven imported modules, and the same 99 Odin import targets. The new targets are DOS `DosSetPriority` and kLIBC `_beginthread`. Fixup counts increased from 956 to 977 for references to four existing Odin targets. [Residual inventory and delta](F2-odin-residual-dependencies.md)

The optimized i486 code emits a locked operation before the worker's readiness and cancellation-completion stores, and after the creator's readiness load and the worker's start-state load. The predicates also cover a notification that arrives before the peer parks. The start gate opens after the creator publishes the thread in HotSpot's thread list. [Startup code](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Publication code](../../openjdk/hotspot/src/share/vm/prims/jvm.cpp)

### Concurrent external JNI comparison

The original comparison used a wait for all four native handles. Some runs returned a value between 1 and 2 even though all four workers had logged detach completion and each individual handle was signaled. The fixture treated that value as an error and ended with code 1. The revised fixture keeps both rendezvous points and waits for the workers individually. Each worker checks `GetEnv` before attachment and after detachment, checks that the environment stays stable during attachment, and calls Java. The OS/2 runner writes each process outcome on the host, separately from SSH.

The revised fixture completed six processes per variant, alternating `-version` and the Java SMP workload. In each process, all four external workers attached and detached in each of eight rounds. The Stage 3 control, the new image with its hybrid route selected, and the same image with the kLIBC worker route selected each completed 192 cycles. All 18 processes exited with code 0. The rendezvous before detachment proves that all four workers were attached at the same time. The comparison satisfies the Stage 4 concurrency criterion. The original code 139 remains on record for follow-up if it recurs. [Concurrent fixture](../../test/f2/thread-local-storage.c) · [F2-003](../incidencias.md#f2-003--concurrent-jni-attach-and-detach)

| Stage 4 ordinary worker evidence | SHA-256 |
|---|---|
| Experimental Core | `ab8f2df4da3dc682ed265888f5de9a3ec39baf501663ba5dc49244eedfc402d5` |
| Ordinary worker and guard fixture | `7cc1db4c2a7104ea4fbc2b4d18fac4f82627cff230dc45fe328e578c9b0ba337` |
| Rejected stack and guard retest log | `e4f548784abf8daae978b599645be465c4169886fd92ab428368b53a08bcd3a2` |
| Concurrent JNI fixture with individual waits | `79ba98f9b6016dd1be2c5024688bfca04b3742e6cf18ffd776bad44998c43949` |
| Closed Stage 3 JNI campaign process results | `01e81ef905555a3925f5d08b4c9e3c3aeb501d1c22f638cbaf4e83a0824fff66` |
| Stage 4 hybrid route JNI campaign process results | `5202a494783c8b60bd5310e2e8710e0f5aeccdc5da7e8d0623ec94a8cce4eed8` |
| Stage 4 kLIBC route JNI campaign process results | `21bf146fbcb412a8c3032258450feb26fefe2122a20f29b8f74bb1e034c84677` |

## Native stack discovery and kLIBC cleanup

The ordinary worker now reads its committed stack bounds through `DosGetInfoBlocks`. It checks alignment, that the stack pointer falls inside those bounds, and that `DosQueryMem` reports a private committed stack, allowing for the original first-page system guard. It then calls the existing HotSpot guard installer. Startup rolls back if the bounds or page state do not qualify. The hybrid and borrowed JNI entries still use the shared `VirtualQuery` stack lookup. The product candidate has the same 99 Odin targets and 977 Odin fixups as the preceding Stage 4 image, even though its ordinary-worker startup no longer calls `VirtualQuery`. [OS/2 thread information block](https://www.edm2.com/index.php/DosGetInfoBlocks) · [OS/2 page query](https://www.edm2.com/index.php/DosQueryMem) · [Worker source](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

The kLIBC wrapper calls `__libc_threadTermination` on return, dereferences the kLIBC thread record, removes its exception frame and calls `DosExit(EXIT_THREAD)`. A temporary observed build registered a kLIBC TLS destructor and used explicit stack hints to select the test paths. A 352 KiB request reported an initialization failure after guard setup, a 384 KiB request cancelled after the ready acknowledgement, and a 416 KiB request ran the normal Java body and returned. Each path ran 12 times. Both failed paths left the Java thread in `NEW`. The destructor ran once for each of the 36 workers and saw cleared HotSpot TLS and the committed writable pages restored above the original system guard. The observer and fault injection were excluded from the product build. [Pinned kLIBC wrapper](https://github.com/bitwiseworks/libc/blob/a505565664ac43843f6cb5363755675f2f9c16c1/src/emx/src/lib/process/beginthr.c) · [Pinned kLIBC TLS cleanup](https://github.com/bitwiseworks/libc/blob/a505565664ac43843f6cb5363755675f2f9c16c1/src/emx/src/lib/process/tls.c)

A standalone process created and retired 48 sequential `_beginthread` workers. Each produced one kLIBC TLS destructor call, and the previous stack base was free or unmapped after the OS wait. The fixture starts the next worker after that check, so a reused TID cannot identify a different test worker during the wait. This is physical release evidence for kLIBC in the isolated process. HotSpot's cancellation acknowledgement continues to mean that its own guard and TLS cleanup is complete. [Standalone release fixture](../../test/f2/klibc-release.c)

| Cleanup evidence | SHA-256 |
|---|---|
| Ordinary-worker product candidate | `b042e72046a28bf85afb65e1a779f11274b8be18ab3db33e16e037b42fefa778` |
| Temporary observed JVM | `3ef1b9e71441573e112545174ef5b123729eadde99bcfd13d96317b8b63b8c8c` |
| Observed initialization, cancellation and normal exit log | `1b81170c5cc414ac27c3fc2df9362f4b8e6ea855abf4f0b22b7edc2efee1cc7e` |
| Standalone release log | `7a0b494e9f91394ecb2c08a232f03fc63b59e98e9ee5cbfd184ae8477220ee37` |

### GA5 process-wait boundary

The ordinary-worker candidate passed interpreted startup, native stack layout and overflow recovery, SMP, the parker contract and ordinary Java interrupt rounds. In a separate `ThreadServices` run with the GA5 process-wait case selected, the `GA5 process waiter` Java thread failed while executing native code. The report placed the access at `WGSS50+0xe2b0` with `EAX=0` and address `0x54`. The same instruction is present at that offset in the pinned Odin image. The report preserves the failing context, but its frame list includes HotSpot's failure reporter and cannot establish the full chain into the Odin routine. The run stalled while reporting the failure. The OS accepted a termination request scoped to the verified test JVM, and a later process snapshot still listed it. The historical hybrid run of the same GA5 waiter fixture passed. The same-build hybrid retest and the comparison with the preceding kLIBC image remain pending. The experimental ordinary-worker route stays opt-in, with the hybrid route as the GA5 reference. [GA5 wait contract](F2-ga5-thread-dependencies.md) · [Odin GCC transition record](https://trac.netlabs.org/odin32/ticket/19)

The ordinary HotSpot-owned worker already starts without calling `ODIN_ThreadEnterOdinContext`. The borrowed-thread fixture can now repeat the same Java callback and three JNI attachment cycles with or without that explicit bridge. The revised fixture built on ArcaOS. The follow-up Java processes stalled before producing comparison output after the GA5 failure, while native host queries continued to respond. SSH later disconnected, so the reported transport status 255 supplies no JVM exit status. The earlier successful bridged result remains the borrowed-thread reference. Continue the focused comparison once the test environment can run Java again. Evidence from either fixture route still leaves the GA5 native process waiter as a separate compatibility case. [Borrowed-worker fixture](../../test/f2/GuardContract.java) · [Earlier bridged result](#stage-4-klibc-entry-on-the-closed-stage-3-core)

| GA5 process-wait evidence | SHA-256 |
|---|---|
| Pinned Odin `WGSS50.DLL` | `3c32fc3917d55686128ea1ca3a95b1e5f7528c2b3ceffb92cdacd85ab71cbe15` |
| Native waiter report | `cbf619b1ceea4545ef1d1c230eb84053a7ddf7bf919fe4bb937c468181303326` |
| Historical hybrid process-wait log | `abad701347b8ca97fc05a5c5e499851312ff909f8efc09f5a66b7d4a456315c6` |

### Approved ProcessImpl comparison

The focused follow-up stages the Stage 4 product JVM with the previously approved wait-only `java.dll` and matching `rt.jar`. The two cases use one ordinary `_beginthread` Java waiter on a live child. The test observes the native worker stack, interrupts the waiter and checks that the waiter consumed the interrupt while the child is still alive. The test JNI wrapper optionally enters the Odin context around that same `Process.waitFor()` call. OS/2 process ownership remains with the approved `ProcessImpl`. [Approved artifacts and wait contract](F2-process-identity-and-wait.md#integrated-wait-with-odin-process-ownership)

A native OS/2 watchdog launches Java directly and writes the process status on the test host independently of SSH. Its calibration captured the expected exit code 7. The Java 6 compiler timed out on ArcaOS, so the fixture was compiled on macOS with the same Java 6 compiler classes and the verified candidate `rt.jar`. Both class files target Java 6. The raw test JVM reached the watchdog's 18-second deadline before emitting its fixture-ready marker. OS/2 accepted the process-tree termination request and still reported that the child had not completed during the bounded follow-up. The bridged case was withheld in that state. These results locate the current blocker before the wait and leave the Odin context comparison pending. [Historical GA5 boundary](#ga5-process-wait-boundary)

| Independent watchdog evidence | SHA-256 |
|---|---|
| Calibration exit status | `5af4d6265f370744fcecce5fff62d29bba201fdd6812cc3cf0c08b0cd4f12a9f` |
| On-host Java compilation status | `3127d14e72874727ee9d1b4a966a93f05d503be65e6741b24294fa99bec74b19` |
| Raw Java startup status | `4fe571701216bc19b51a08785031f6e39cfa569cafc892a3dc5704407f6ee68e` |

After the physical host recovered, the first launch of the unbridged case returned code 6 while loading the JVM. The rerun reached the actual wait on the verified kLIBC worker. Both measured cases used the same JVM, approved wait-only `java.dll`, matching `rt.jar`, and fixture. The bridged case recorded entry to and exit from the Odin context, completed the interrupted wait in 32 ms while the child remained live, and exited with code 0. The unbridged case entered the wait and reported a fault at `WGSS50+0xe2b0`, the same library offset as the earlier GA5 run. The watchdog reached its 18-second limit and OS/2 still reported the child incomplete after the termination request. The results establish an Odin context requirement for this specific process wait on an ordinary kLIBC worker. [Historical GA5 case](#ga5-process-wait-boundary)

| Restarted comparison | SHA-256 |
|---|---|
| Bridged wait console log | `82c106c162d6894f8d4064f1110fa4607503e390bea5787de3aa83143e35f429` |
| Bridged wait watchdog status | `41beab946dbcd701e85bf60053f4c191b87e10270db2d936d8fc47c4a158c545` |
| Unbridged wait console log | `a91acfe105eb2bb5dccf5f4b48f5c6d0117c68f98ac0998238640af97be7788d` |
| Unbridged wait watchdog status | `f1fbead7564a20de24a87a8f88c6759930f2d98b3fe792698c644b2cd7b9818c` |
| Unbridged waiter report | `d326e508b89d642b4de1a615212a39c78aa146e99ae422bea5a7f97ceeccdc5c` |

Continue qualification of the native Core separately from compatibility with the hybrid JDK's subprocess wait. The approved wait-only `ProcessImpl` remains a compatibility component and the bridged result belongs to that profile. A temporary compatible collector could own the existing native wait and publish completion under a Java monitor. That option would require its own checks for interruption, exactly-once result collection and process ownership. Retain separate profile validation for F2, and keep the full reaper design in F3. [F2 compatibility boundary](../especificaciones/F2-native-thread-lifecycle.md#approved-execution-boundary) · [F3 reaper reference](../especificaciones/F2-native-processimpl.md#f3-architecture-review)

### Native Signal Dispatcher and interrupt services candidate

The opt-in Core now creates its Signal Dispatcher through the same gated kLIBC entry as ordinary Java threads. Both types use the DOS interrupt event directly. Hybrid workers retain the mirrored Odin event, and the existing JVM export yields the event owned by the caller's backend. The native worker sleep bypasses the WinMM period adjustment and diagnostics in the opt-in profile use the current OS/2 TID. The watcher, GC workers and VMThread retain their existing ownership.

An incremental product build linked on physical ArcaOS. The normal build driver's Java version preflight stalled, so the recovery used a separate copy of the generated HotSpot output and ran its native make step with the preceding product's compiler options and pinned compatibility SDK paths. The executable build step returned zero. The candidate retains 253 JVM exports, seven imported module names and 99 Odin targets with 977 fixups. One reference to `CreateEventA` disappeared and one to `DebugBreak` appeared. This audit covers the coexistence image.

The first isolated launch reached the watchdog's 30-second deadline during `java -version` and produced an empty Java log. The independent OS/2 status recorded a successful termination request and an incomplete wait at the end of the bounded follow-up. The observed launcher stall also affected the pre-existing bootstrap JVM before this candidate was linked. The first native launch after the host restart reached the launcher and returned code 6 while loading `jvm.dll`.

| Candidate evidence | SHA-256 |
|---|---|
| Core product JVM | `fa6a9d49997980bf74bdc8d7c401f1413f5c73844c57bd8e2362957e2047d480` |
| Native build log | `1edf7f615bc6eed650df604acc58b040bf98258fed2c33f026e137afba03259f` |
| LX comparison | `616c818c0c554cf0e95e8d2720a4f1337ddadf99a4edd96286f11da198ba067f` |
| Initial startup watchdog status | `182101a34fc48a241b696a9d80d6235046375f174acce807568f6786d50c0bd5` |
| First post-restart startup watchdog status | `685f0f0a906e5215d3192223f52d547d70680a9fa633b1da7ef2c69bc9bf2203` |

### Signal Dispatcher regression on physical ArcaOS

The retained post-restart logs show successful runs of the same product JVM with both thread backends. On 2026-12-26, a fresh comparison used the isolated GA5 JRE on physical ArcaOS 4.50 revision 14.103. The staged JVM and four fixture hashes matched the earlier campaign, and the current HotSpot source files listed in the build manifest matched their recorded hashes.

The first hybrid `java -version` attempt returned code 6 with `Error loading` for `jvm.dll`. The watchdog collected the exit and ArcaOS remained reachable. A retry with the same staged image and settings started successfully. The reason for the intermittent load failure remains open. The initial timeout and the load failure have distinct process outcomes.

The retry completed all 13 cases with zero exit status recorded by the OS/2 watchdog. Both routes used `-client -Xint -Xms8m -Xmx64m -Xss256k -XX:+UseSerialGC -XX:StackRedPages=1 -XX:StackYellowPages=2` for the direct Java cases. The runs selected kLIBC with `OPENJDK_OS2_NATIVE_JAVA_THREADS=1` and used the same executable and JVM with the variable unset for the hybrid control.

| Check | Hybrid route | kLIBC route |
|---|---|---|
| Startup | Reported interpreted mode | Reported interpreted mode |
| Local signals | Delivered INT and TERM sequentially and concurrently, then shut down | Same result |
| Worker interrupt event | Reported the GA5-compatible mirror and recovered from two stack overflows | Reported no Odin mirror and recovered from two stack overflows |
| Interrupt workload | Completed 128 rounds, 384 interrupt posts and the shutdown hook | Same result |
| SMP | Passed | Passed |
| OS/2 console controls | Ctrl+Break produced a thread dump. Ctrl+C delivered one INT. The Java child exited with code 0. | Same result. The dump reported the Signal Dispatcher with its OS/2 TID. |
| Ordinary native stack | | Rejected the invalid stack request before Java publication and recovered from two overflows on the valid worker. |

The watchdog bounded each case to 30 seconds and recorded the process result on ArcaOS independently of SSH. The transferred logs and status files matched their remote SHA-256 values. Host checks before and after the campaign returned revision 14.103. This qualifies the tested dispatcher and interrupt paths in the Stage 4 coexistence image. The watcher, GC workers and VMThread still require their own lifecycle testing. [Stage 4 acceptance](../especificaciones/F2-native-thread-lifecycle.md#proposed-joint-integration)

| Physical regression evidence | SHA-256 |
|---|---|
| First hybrid load failure log | `4825fa186fa005f6c597e7741ca800ff34f1095a5291ce41ec92d6e2cfbaa835` |
| First hybrid load failure watchdog status | `c867fe94d5bd48e75e4ebfd13211ce4f1957dde7e718e83501d53014b59067c0` |
| JVM and fixture hash manifest | `84daf72aec0ebaed3d9c29b9d3bb6c1202f5bc4828b8bbe59307ab2d905aacdb` |
| Regression log and watchdog status hash manifest | `adc4db2b5d8e868f3d2c2d47c1c658d32e95e5c858b5c7ba08417c409a9f24a4` |
| Native console log | `dfa2ae33c63a201bcbde1be607a3048e3a12e2440e8d20a8ce542e9fbf8757ba` |
| Native worker interrupt event log | `681fd4a75c294f5e55966b001d1497e23a947acd6ac119ab643c4022413f2541` |

### WatcherThread on physical ArcaOS

The opt-in Core starts the watcher through the gated kLIBC entry and records its stack before letting `WatcherThread::run` initialize TLS. Priority is applied while the worker is still gated. The existing `PeriodicTask` and `Terminator_lock` protocol remains in use. The watcher publishes logical termination before StatSampler teardown. The kLIBC entry returns to its CRT wrapper after the HotSpot entry completes. [Platform comparison and lifecycle](../especificaciones/F2-native-thread-lifecycle.md#watcherthread-and-gc-worker-contracts)

The isolated Core built with GCC 4.5.2 and ILINK on ArcaOS revision 14.103. In both profiles, `VMWorkerContract` ran four allocating Java threads, completed eight Serial GC collections with eight reported safepoint pauses, observed an advance in the watcher's sampled `sun.os.hrt.ticks`, joined the allocating threads and ran the shutdown hook. Separate OS/2 console runs produced thread dumps on Ctrl+Break and delivered one INT on Ctrl+C. The dump showed the watcher with a DOS TID of `0x8` in the opt-in process and a packed Odin `nid` in the hybrid process. The OS/2 watchdog collected four normal exits with code 0. This establishes periodic progress and logical shutdown. The subsequent kernel thread exit remains unmeasured. [Workload source](../../test/f2/VMWorkerContract.java) · [Odin inventory](F2-odin-residual-dependencies.md#watcherthread-increment)

| Watcher evidence | SHA-256 |
|---|---|
| Product JVM | `8ccfe4a16121b19d53eeceae716453f9b7574d730605e839c60dc43de6df97c4` |
| Final build log | `a78a2ff860cdeb216a6b2d519e037398679553470c8589091096b8f32223dae6` |
| LX comparison | `c87d98da359621a7901fb7c24fa0850bf6cd2d4ce5e1baedb2229486fbfd0a3e` |
| Native console log | `3345902dc83351cfdab42329e20ff6e771de052dfa159535607368f170ebf4bd` |
| Workload and console evidence manifest | `565e5dafb3f4ed7d1e758407e3336017e1407b2e87fb66ad3d2992d5d52abe4e` |

### Parallel and concurrent GC workers on physical ArcaOS

The next Core image enables the same gated kLIBC entry for `pgc_thread` and `cgc_thread` in the opt-in profile. The shared collector protocols still control task publication, safepoints and shutdown. Work gangs now count task completion and termination separately. At OS/2 native-profile shutdown, CMS waits for its coordinator to complete its last cycle and then wakes and waits for its concurrent gang. Both regular and yielding workers publish termination when they leave their task loop. [Platform comparison](../especificaciones/F2-native-thread-lifecycle.md#watcherthread-and-gc-worker-contracts) · [Work gang protocol](../../openjdk/hotspot/src/share/vm/utilities/workgroup.cpp) · [CMS coordinator stop](../../openjdk/hotspot/src/share/vm/gc_implementation/concurrentMarkSweep/concurrentMarkSweepThread.cpp#L169)

The physical comparison used the same JVM and isolated GA5 JRE on ArcaOS revision 14.103 with the backend variable unset or set to `1`. The workload used four allocating Java threads, eight `System.gc()` requests, `-client -Xint -Xms24m -Xmx48m -Xss256k`, private performance data sampled every 20 ms, GC details and GC application-stop logging. Parallel used three workers with Parallel Old and task timestamps. CMS and G1 used three parallel and two concurrent workers with `ExplicitGCInvokesConcurrent`. G1 used `UnlockExperimentalVMOptions`. The watchdog recorded six code-zero workload exits and three code-zero console exits independently of SSH.

| Collector | Progress in each route | Opt-in shutdown and thread identity |
|---|---|---|
| Parallel with Parallel Old | Sixteen collections and eight reported pauses. Task timestamps record completed work by all three GC workers. | Console dump reports all three GC workers with DOS TIDs. The Java shutdown hook runs and process termination reclaims the persistent GC pool. |
| CMS with ParNew | Sixteen collections, eight concurrent marks, eight parallel remarks and 24 reported pauses. | The CMS coordinator and both concurrent gang workers have DOS TIDs. After the Java shutdown hook, CMS confirms that both concurrent gang workers left their task loops. ParNew workers retain their process lifetime. |
| G1 | Nine young pauses record completion for all three parallel workers. The log contains eight remarks and 25 reported pauses. | Console dump reports DOS TIDs for the parallel, concurrent marking and refinement workers. The Java shutdown hook runs and process termination reclaims the persistent pools. |

Console Ctrl+Break generated the thread dumps and Ctrl+C delivered one INT in each run. The dumps also retained packed Odin identifiers for VMThread and the CMS and G1 surrogate locker. Individual kernel termination was outside the GC measurements. The CMS acknowledgement establishes the end of gang work. Remaining process-lifetime workers were observed through a normal process exit. [Console fixture](../../test/f2/console-signal.c) · [Odin attribution](F2-odin-residual-dependencies.md#parallel-and-concurrent-gc-worker-increment)

Two more independent native CMS processes each completed eight concurrent marks and eight remarks, acknowledged both gang workers and exited with code 0. The same image passed five accumulated native cases for local signals, interrupt-event ownership, stack rejection and recovery, interrupt posting and SMP allocation. All seven follow-up cases exited with code 0 under the watchdog.

| GC evidence | SHA-256 |
|---|---|
| Product JVM | `c64dffd74d45ef03319bb6d7a1167417230f27d54a3d600fd328e8d0514aa698` |
| Build log | `4413c1fea9938aa222aa76fd25de024f78f93c1158658108c79e7ace2176d54f` |
| LX comparison | `dc473f01cb7e095efb682cedf645457fca8b32e2f68cc44d5ecda6edb29364ac` |
| Workload and console evidence manifest | `1f6b2adc8b387f3b2b9d69b5bfe33106eb7ad75f66be9b5b9cc3ae5b86d276c8` |
| CMS repeats and accumulated regression manifest | `fd7d4469d60b8e05bfbb70ea66dcda2b74c68647c7e86ab3f1d71370abcd99a3` |
| Native CMS workload and shutdown log | `d3603289bcf1d12bd723687b45f2786fbe3a836ad4677a75fa632b4dacf96041` |
| Native G1 console log | `b5c3ed16eb0bc9c09ef4f74c1032dd86c0dd27014a89beb650c8c700da3e1428` |

### Stage 5 borrowed JNI entry baseline

On physical ArcaOS 14.103, the accepted VMThread image with the native worker route selected completed eight rendezvous rounds with four external JNI workers attached at the same time. The process then passed SMP. Existing external stack guard preservation and failed-attach rollback each passed separately. The kLIBC worker with the explicit Odin context bridge completed three attach, Java callback and detach cycles, and resumed native execution after each detach. The watchdog recorded code 0 for these four cases.

The same kLIBC worker without the bridge reached the first attachment and exited with code 1 at `os::create_attached_thread`, where the inherited Windows path tries `DuplicateHandle` on the current thread. This identifies the borrowed JNI descriptor as an active native-profile dependency on Odin. The linked source still uses an Odin handle for a thread owned by the caller. [Raw and bridged fixture](../../test/f2/GuardContract.java) · [Windows attachment](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp#L1067)

Linux and Solaris build their descriptors from caller-owned identities and save the caller's signal mask for restoration. The Windows backend instead duplicates a handle and gives HotSpot ownership of that duplicate. The OS/2 native replacement can record the caller's DOS TID, validate stack geometry before installing HotSpot's guards and own only the native event, TLS and descriptor state it creates. Borrowed identity needs a separate marker from the managed kLIBC worker's startup record. Validate restoration and caller ownership across normal detach and failed attach, then rerun overlap, reattachment and shutdown. [Linux attachment](../../openjdk/hotspot/src/os/linux/vm/os_linux.cpp#L980) · [Solaris attachment](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp#L1132) · [Shared JNI attach sequence](../../openjdk/hotspot/src/share/vm/prims/jni.cpp#L3466)

The evidence manifest SHA-256 is `7271751258688de778e603658bbced0c455f3857e064179eddc0778a493a5704`. The raw entry fatal report SHA-256 is `b932caa1eae102f8592dc215170e7abf039490589fb993c3f060cdf4d54c133b`.

### Native borrowed JNI descriptor

The attached Java thread descriptor needs the caller's thread identity, stack bounds, waiter state and Java interrupt state. Linux obtains the caller's kernel and pthread identities, and Solaris obtains its thread and LWP identities. Both keep the caller's OS thread under caller ownership. Windows uses a duplicate handle for observation, priority and disposal of the duplicate. The OS/2 native path checks the usable TIB stack bounds and private allocation base before installing HotSpot TLS. It records the DOS TID and owns a DOS interrupt event and mutex. The established guard logic validates which pages HotSpot can change and restores those pages on detach or failed attachment. The descriptor closes its own event and mutex and leaves native thread lifetime with the caller. [Linux](../../openjdk/hotspot/src/os/linux/vm/os_linux.cpp#L980) · [Solaris](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp#L1132) · [OS/2](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp#L1097)

Native Java priority requests use the existing DOS priority mapping. The attached thread uses the same unavailable results for CPU accounting and sampled program counters as a managed native worker. The hybrid route keeps the duplicate and its legacy consumers. This increment retains the qualified shared exception dispatch, with compiler SEH and primordial thread ownership still tracked separately. An abandoned trial that also changed the exception scope stopped at process startup with `SYS3175`. The final image preserves that scope and proceeds through the JNI workload.

The final registered image passed seven watchdog cases on physical ArcaOS 14.103. A kLIBC worker completed three attach, Java callback and detach cycles without the Odin context bridge. The fixture checked priority from the OS/2 TIB, wake permits, interrupt clearing, guard restoration and native execution after detach. The bridged control also completed three cycles. The remaining cases covered the original system guard, failed attachment rollback, caller-owned committed and sparse stacks, and SMP. All exited with code 0. The final registered JVM SHA-256 is `b17792ef9a6432d85cbbd0f96550bb6b68b451a2a10bc751ea9dba56e0a2f882`. The log and watchdog manifest SHA-256 is `2ae16c1545a92a573ebff97ce4d72142320f6c8fcdc0ef183420bc00569a9c78`.

The combined candidate moves the usable-stack validation before descriptor allocation, so a rejected stack returns `JNI_ERR` before HotSpot owns thread resources. It uses the native LX initializer and the approved `java.dll` symbol lookup. All five watchdog cases returned code 0. They covered JVM symbol lookup through the real JDK callers, three raw kLIBC attach/callback/detach cycles, failed-attach rollback, eight rounds with four concurrently attached external JNI threads plus SMP, and embedded `DestroyJavaVM` with the CRT callback held. The final JVM retains all 253 export records and has 96 direct Odin targets with 980 fixups.

| Combined evidence | SHA-256 |
|---|---|
| Product JVM | `36399a31509519520e2542c69753f13228f4897bc367db425e10be17a9d72912` |
| LX comparison | `e9c8643d58ef8f5ebb65440861c4ac1ac8edcdf499c24206a5777baff352f` |
| Build log | `e83a2a16d98f3a9c6d271b62b3e2e9400cc5000fde6105060bfdd76dcc65deaa` |
| Regression logs and watchdog manifest | `3ec8d4fca6bc46e4028333b7ee256efd070dcf7e2fe847410c2370a84da6b72f` |
