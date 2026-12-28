# F2 · Joint thread migration evidence

## Hybrid control and bounded F2-008 rerun

**Status** · Stage 1 closed with owner approval.

The owner approved Stages 1–5 of the joint migration. The control is the approved local-time Core with the isolated hybrid regression JRE. The original noninterruptible-delay image that recorded F2-008 remains a separate comparison. Both images were placed in turn in a dedicated test copy of the same JRE and verified by SHA-256 before launch. The existing compatibility JREs and images were retained for rollback. The target was physical ArcaOS 4.50 revision 14.103, with the pinned Odin 0.8.9 runtime and kLIBC. The build reference uses GCC 4.5.2 and ILINK 5.0. [Approved plan](../especificaciones/F2-native-thread-lifecycle.md#proposed-joint-integration) · [Build environment](../baseline/F0/entorno.md) · [Original F2-008 evidence](../incidencias.md#f2-008--intermittent-guard-page-exception-in-the-smp-control)

The control passed thread dump and JNI return, converted delays, startup pause, interrupts, shutdown, SMP, stack overflow recovery, heap commitment, Parallel GC, CMS and the existing subprocess wait. Run flags were `-client -Xint -Xms8m -Xmx64m` with the collector and additional options selected by each case. The original and current images then each passed 12 independent JVM launches with those base flags, `-XX:+UseSerialGC -cp . Baseline smp` and a 25-second watchdog per process. Every launch printed the SMP success marker and returned 0. Separate strict SSH connections confirmed host availability following each batch. [Regression Java source](../../test/regression/Baseline.java)

The bounded campaign did not reproduce the F2-008 fault. The original incident remains open for Stage 3. Its fatal log remains the source of fault address, instruction location and thread state. Retain that negative as part of acceptance, exercise controlled faults at the guard and stack boundaries under the selected handler, and review the incident disposition before the exception and guard switch. A recurrence or a controlled case that implicates the same path supplies a reason for further investigation.

| Artifact | SHA-256 |
|---|---|
| Original noninterruptible-delay JVM | `3de52ee23ef1c2f886ebeaccae7230b59b1eabd4073953bf012368bb47e830dc` |
| Approved local-time JVM | `ff1f1a8e17182c0408ce78c24f158cd879e43e5a55663d12f1e2fc2227a48a96` |
| Isolated `java.exe` | `d2d9192f1fd2460f21a66bf021dc8fcf2064401e4bbfe3e33ed38ee7d59f75ab` |
| F2 wait-only `java.dll` | `b278cdd1ec7855e7122a27867c1827b49b5d0ef9521f719ab07c267d5fe8353a` |
| `rt.jar` | `a0726120ec586795b6fec281bd20af10e884e1bc74775946811d604144a4ec77` |
| `Baseline.class` | `743daf1852f7cadc68066b761ade8e49edccf3ac016feb4b3157e519bec8e058` |
| Odin `KERNEL32.DLL` | `cdfb8219bd0e716c44dc724cf63c856e971b9c5b299a3beeb8a11339efaea80c` |
| Approved control regression log | `39c3ef683949a452c8121ec7e6ed32e457d21e6c4445ed3c10c40a9067d31c86` |
| Original and approved SMP logs, respectively | `6b2f9d3861b3ed44a2edb1a720f7937a11b30a1d129b7a56f4b2c671006c8269`, `d6c854b0890106a2f7fce12a3ab1169fbf13465c7c0e6e4d862ebabd9188d969` |
| Independent host availability log | `65a8f6dbd7cb052bfc73ad992266c63b742f351b4838b2bbe1b033450b391c4b` |

## ThreadCritical native mutex

**Status** · Increment closed with owner approval.

Core uses an unnamed DOS mutex for the recursive `ThreadCritical` regions used early in allocation and in class loading and GC. IBM CP1 describes native ownership, the request count, the interrupt return, and release by the owning thread. The IBM Toolkit `BSEDOS.H` and `BSEORD.H` confirm the API declarations and DOSCALLS ordinals. The lazy handle is published by one compare-and-swap and a racing initializer closes its unused candidate. Acquisition retries the interrupt return. A failed acquire or release takes the existing VM guarantee path after restoring the caller's FS. The shutdown policy follows the shared `ThreadCritical` contract and leaves the process mutex available to late users. The release hook requires quiescence. [Implementation](../../openjdk/hotspot/src/os/windows/vm/threadCritical_windows.cpp) · [Lifecycle contract](../../openjdk/hotspot/src/share/vm/runtime/threadCritical.hpp) · [IBM CP1](https://www.edm2.com/index.php/DosRequestMutexSem)


### Acquisition errors and handle lifetime

IBM CP1 lists interruption, invalid handle, request-count exhaustion, owner death and timeout among the acquisition returns. Only `ERROR_INTERRUPT` retries, with `SEM_INDEFINITE_WAIT` on each attempt. Only `NO_ERROR` admits access to the protected state. All other returns, including `ERROR_SEM_OWNER_DIED`, restore the saved FS and trigger a product-build guarantee. The protected state may be incomplete after owner death. The guard destructor releases exactly the recursive request acquired by its constructor, and a release error also triggers a guarantee after FS restoration. These branches were checked in source and optimized assembly. The previous closed increment exercised normal and recursive acquisition under contention. It did not inject the acquisition error returns. [IBM CP1 request](https://www.edm2.com/index.php/DosRequestMutexSem) · [Implementation](../../openjdk/hotspot/src/os/windows/vm/threadCritical_windows.cpp#L89)

The process-wide handle starts at zero. The first successful compare-and-swap publishes its unlocked private mutex. Losing creators close their private unused handles. The historical `initialize` hook is empty, and the Windows/OS/2 runtime has no caller of `ThreadCritical::release`. If a future caller uses the hook, it must first establish global quiescence. The hook closes the current handle and clears the slot only after successful close. IBM CP1 reports a busy close as an error. Normal process exit lets OS/2 reclaim the handle while allowing late in-process users to finish. The scoped destructor only relinquishes ownership. [Shared contract](../../openjdk/hotspot/src/share/vm/runtime/threadCritical.hpp#L30) · [IBM CP1 close](https://www.edm2.com/index.php/DosCloseMutexSem)

Concurrent first use was checked separately on physical ArcaOS. The optimized production path uses a locked compare-and-swap on the initially zero handle. The winner publishes its initialized kernel mutex. Each loser receives the published handle from the same atomic operation and closes only the private handle it created. The steady-state handle remains valid while users enter and exit. The production-object fixture passed both serial and four-worker nested acquisition. A standalone instrumented copy paused each of four successful real DOS creates immediately before publication, leaving the actual compare-and-swap and selection logic in place. Exactly one handle was published and the three other handles were closed. The winning mutex remained queryable and unowned after the workers completed 80,000 updates. Mutex error injection is outside this check. [Direct-object fixture](../../test/f2/thread-critical.cpp)

The native mutex establishes exclusive ownership across the outermost release and next acquisition. Explicit compiler and CPU fences bracket the protected accesses so prior writes precede relinquishing ownership and the next owner's reads follow acquisition, even before HotSpot initializes its CPU count. The optimized GCC 4.5.2 assembly shows `lock cmpxchgl` publishing the handle, and `lock orl` after a successful DOS request and before DOS release. The test directly links the production `threadCritical_windows.obj` with a standalone fixture, using the same compiler definitions and native toolchain. Only the failure reporter and breakpoint are supplied by the fixture. The one-worker control completed 20,000 nested updates. Four native workers sharing a start gate completed 80,000 nested updates while checking shared generation, complement and per-worker state. The protected payload uses the tested mutex for cross-worker synchronization. The start and completion events bracket the run. [Direct-object fixture](../../test/f2/thread-critical.cpp)

The incremental build took 7.73 seconds. The LX export names and ordinals match all 253 control entries and the imported module and entry sets match the hybrid control. The fixup audit shows one fewer use each of Odin `CloseHandle`, `CreateEventA`, `GetCurrentThreadId`, `SetEvent` and `WaitForSingleObject`, alongside the added direct DOS mutex call sites. The other users keep these Odin imports present in the image.

The candidate passed the same console regression as the hybrid control and 12 further bounded SMP JVM launches on physical ArcaOS. The SMP workload requires more than one available processor. Each run reported success and returned 0. Restoring the approved hash in the isolated JRE and restarting also passed the console regression. The isolated probe did not inject an interrupted mutex acquisition or owner death. The Stage 2 acceptance matrix remains active for `PlatformEvent`, `Parker`, signal dispatch and the existing interrupt and completion paths. [Synchronization acceptance](../especificaciones/F2-native-thread-lifecycle.md#acceptance-by-subsystem)

| Artifact | SHA-256 |
|---|---|
| ThreadCritical candidate JVM | `2ebd2691c9c363fe912f2f94d9ce00462b7f637cf42e4cb4d005e3ae5fd3f33a` |
| Candidate build log | `7bbe0c7888176d4555e39534ddc09af55df8886480debdedd3aa0c6e9100d02d` |
| Optimized assembly | `3508c972d4d7609d438a72aacb2d9c1780724893f9382269f9700727b5445567` |
| Serial and four-worker logs, respectively | `0249b136cdbeeaac7672153afc9b349112c91a6d191bbafe6fab7aa13d09e2d4`, `d6001eada26da9a8bd0ffd60836471e7f65cf5d62d30149cf8dfad19a80de0d1` |
| Candidate console regression | `f526e43eb9d2b58ee32047693771a09cbc1e8fa2211dcb78c072092d79dbd358` |
| Candidate SMP batch | `15ec97e6ded027fe6ecd1813b610d80396a9965b180cd5b62cdad119926e0849` |
| Restored hybrid control regression | `f2ad7fd8e6262ee6839f9b18d40f38668bbd6d4ca073f97be934626bdbc2796b` |

## PlatformEvent native park

`PlatformEvent` preserves HotSpot's single consumer, one outstanding permit and type-stable reuse. The permit state is empty, waiting, or posted. The private DOS event provides a wakeup for an already registered waiter. It carries no HotSpot permit. The waiter resets the DOS event before inspecting the atomic state, so a post before the reset is still visible in the permit and a post after the inspection wakes the wait. A post delayed from an older park can wake a later wait. The later wait consumes a permit only through its atomic state. Expiration uses compare-and-swap to cancel the registered wait. A winning signal supplies the current permit, and a signal that follows cancellation publishes the next permit. The existing owner-side `reset` and `fired` contracts remain in the shared callers. Cached `ParkEvent` instances keep their OS event. [Native permit implementation](../../openjdk/hotspot/src/os/os2/vm/os2_park_event.hpp) · [ParkEvent lifetime](../../openjdk/hotspot/src/share/vm/runtime/park.hpp)

Release ordering precedes the sender's atomic exchange, including a repeated post of an outstanding permit. A full-barrier compare-and-swap consumes the permit before the receiver reads the published payload. The kernel wake is a prompt to look at the atomic state. Finite waits charge elapsed time across reported timeouts, signals and interrupt returns, using IBM CP1's free-running 32-bit `QSV_MS_COUNT` and unsigned differences on bounded wait slices. Indefinite waits have no clock deadline. The OS/2 Toolkit ordinals are 324 for event creation, 327 for reset, 328 for post, 329 for wait and 348 for the system-info clock. [IBM event wait](https://www.edm2.com/index.php/DosWaitEventSem) · [IBM system information](https://www.edm2.com/index.php/DosQuerySysInfo)

The ArcaOS fixture checked a preposted single permit, duplicate posting, a stale post before a wait, and a stale post after registration. A 700 ms wait expired after 709 ms despite receiving a stale post after about 500 ms. It then checked 300 multiword publications across two native threads and 24 expiration races. The last run observed 23 posts consumed by the first wait and one by the following wait. All 24 consumed exactly one permit. Optimized GCC 4.5.2 assembly places both payload stores before the locked fence and exchange, and the consumer's locked compare-and-swap before the payload reads. The payload handoff has no auxiliary producer-to-consumer synchronization. The fixture's ready and acknowledgment events run in the opposite direction. The observed race outcomes corroborate the state and memory-order argument. [Native park fixture](../../test/f2/park-event.cpp)

The PlatformEvent-only image was built separately, verified by SHA-256 and exercised in the isolated JRE using the same console matrix as the ThreadCritical control, with the Parker contract as a compatibility check. Both passed. The LX module and import entry sets and all 253 export names and ordinals match the control. The fixup audit records fewer Odin wait, set and create-event sites and new references to the existing direct DOS entries. The full rebuild also changed counts for already imported diagnostic and runtime entries. [Parker contract fixture](../../test/f2/ParkerContract.java)

| Artifact | SHA-256 |
|---|---|
| PlatformEvent-only JVM | `2aacbbf315eff1592affdc394a623eafdae332a69cdb5b2aee8fba53bf170553` |
| PlatformEvent-only build log | `3d2aae451c2af583f1d28933bad4534b71e1f1e36b983d28bcf8a7438ed324b9` |
| PlatformEvent-only regression log | `69d2909cecc937b8e52cba699cac8f706893ade47f6368145241aca9d1307bab` |
| ThreadCritical control regression with the same Java cases | `d45b1ccb1418bfa6a3f52bd860394c796933bf55f10dd5e25eec0ae02ad77d67` |
| Native park probe log | `ba9104aa9187cbefad780c37dd23d757d34812084898b0f15298a31e23117f15` |
| Optimized park probe assembly | `6fe39fd549cf9a9dd8d232d4fe6eb953618a56241fd3e4d9425b99bed2dd9df5` |

## Parker native permit

`Parker` uses the same permit and event protocol in a separate build from the PlatformEvent-only control. The Java entry still owns the interrupted-state check, the blocking VM transition and suspend-equivalent handling. A park with an expired deadline leaves the permit available. An interrupted entry consumes a pending permit without clearing the Java interrupt bit. A relative wait of zero remains indefinite. Positive relative waits convert from nanoseconds to milliseconds with a one-millisecond minimum. Absolute waits derive a remaining interval from the Java wall clock and then use the same bounded native slices. Cached Parker objects retain their native handle and their existing recycled-object semantics. [Parker implementation](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Parker ownership](../../openjdk/hotspot/src/share/vm/runtime/park.hpp)

The PlatformEvent-only control and new candidate passed preposting, expired deadlines, Java interruption and blocking waits woken by `unpark`, including a future absolute deadline. The candidate also blocked and was woken normally with a relative request of `2^32` milliseconds. That case checks for truncation of the interval before the wait. The candidate passed the same isolated console regression with JNI dump, sleep and yield, startup and shutdown, SMP, guard recovery, heap commitment, Parallel GC, CMS and subprocess waits. The LX module list and 253 named export and ordinal pairs match the PlatformEvent-only reference. Its fixups record fewer Odin event operations and more direct DOS park calls. [Java integration fixture](../../test/f2/ParkerContract.java)

| Artifact | SHA-256 |
|---|---|
| Parker candidate JVM | `ae81f8447ead1ff2398a27873d8304b91231fc8920ad322d3fb0ed78966a5cfc` |
| Parker build log | `3d2aae451c2af583f1d28933bad4534b71e1f1e36b983d28bcf8a7438ed324b9` |
| Parker regression log | `1212f0a5b33412767082486706c99f93cde225837bc005ebcc45329d678da775` |

## Interrupt state publication

The separate increment on top of Parker brackets the interrupt mutex critical section with explicit full barriers. The successful DOS request precedes protected reads, and protected writes precede mutex release. There is a third barrier between setting the interrupt bit and posting either event. It covers a historical GA5 waiter that wakes on the borrowed event without acquiring the mutex at the point of the wait. Java interruption, event reset and the lifetime of both handles retain the existing ownership contract. In optimized GCC 4.5.2 assembly, the locked operations bracket access to the interrupt bit and precede Odin `SetEvent` and the native event post. [Interrupt synchronization](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [Original GA5 consumer](F2-ga5-thread-dependencies.md)

The candidate passed the console regression, including 128 interruption rounds with 384 posts, both Parker cases and 12 rounds of the F2 subprocess wait. A separate isolated run with the original, hash-verified GA5 `java.dll` exercised the borrowed Odin event, normal process exit and explicit destruction. Both the GA5 wait and the single-handle control returned the expected exit statuses of 37 and 127. The LX build preserves all 253 export names and ordinals and the module list. [Interrupt regression fixture](../../test/f2/ThreadServices.java) · [GA5 wait fixture](../../test/f2/ProcessWaitBridge.java)

| Artifact | SHA-256 |
|---|---|
| Interrupt publication candidate JVM | `5de50994af613fd73b0b0f9df3dbd723ed0d147793b11cb4645c8e1138f136ff` |
| Interrupt build log | `680203b26107e63f6a1688e78e3c2935578ef97fd028d6a5edd3cc27c7f32edd` |
| Optimized interrupt assembly | `f01519a90199e244f6c958341ad5a23ed8fe416df61e0cabefc155ba12dc2fab` |
| Interrupt candidate regression | `dd918781c32ae36e7bc1761437b1c9bc6bf6227045fcbcd695ce5b7ccd807056` |
| Original GA5 wait regression | `6ac4cd05a9be80beded571e3f4c3934fb2768488e315a64141c1f9b5666233f3` |

## Signal dispatcher control

The signal-dispatch control was a scoped Java test with 12 local `INT` and 12 `TERM` notifications through `sun.misc.Signal.raise` on the PlatformEvent-only image, with Odin still implementing dispatch waits. It stopped with exit status 1 and reported `EXCEPTION_GUARD_PAGE` in `KERNEL32+0x11c1d`. That run did not establish a usable reference for signal delivery under the workload. The signal-dispatch migration is paused. The original log and report were retained. This observation did not initiate additional F2-008 investigation, and its Stage 3 disposition still applies. [F2-008](../incidencias.md#f2-008--intermittent-guard-page-exception-in-the-smp-control)

### Guard fault signature

The two retained reports match on `EXCEPTION_GUARD_PAGE` (`0x80000001`), the faulting module and relative PC `KERNEL32+0x11c1d`, the first two following native frames `LIBCN0+0x139b8` and `LIBCN0+0xab228`, and exception information word 1. In both cases the reported fault address equals the lower bound of the current Java thread's stack. Both threads were in `_thread_in_vm` outside a safepoint. The original fault involved an SMP worker and the signal case involved the Java `SIGINT handler` thread. The reports establish the same observed signature. The cause remains unverified. This comparison used the retained reports only.

### F2-008 instruction and thread lifecycle

The retained reports map `KERNEL32+0x11c1d` to object 1 offset `0x11c1d` in the pinned F0 Odin DLL. The register read `mov ecx,[eax+4]` and its following `mov edx,[eax+8]` match the instruction bytes in both reports. Immediately before this pair, the binary calls the exported `_GetThreadTEB@0` and checks for a null result. The matching Odin 0.8.9 source places the stack-bound reads after that call in the guard-violation case of its exception handler. In both reports, EAX equals the recorded stack lower bound. The first read thus addresses four bytes into the bottom page while Odin is processing a guard event. The first event and the reason the returned pointer equals the stack bound remain unknown. This comparison used the retained reports and the matching binary and source. [Odin source provenance](../baseline/F0/entorno.md#preparación-aislada-en-arcaos)

The SMP fixture starts its workers with Java `Thread.start`. The signal dispatcher also launches its handler as a Java thread. The JNI detach comparison uses a thread created outside HotSpot that returns to native execution after detach. The worker reports establish a fault in the exception-handler path. The JNI comparison establishes that Odin's stack decommit hook can leave marks on a borrowed thread after detach. The available reports establish no causal link between these paths. For a future bounded reproduction, capture the first exception and its saved context, the Odin thread context pointer and the ownership and flags of the page before dispatch. Keep that comparison independent of JNI guard removal and retain F2-008 as an open item. [SMP workload](../../test/regression/Baseline.java) · [Signal handler startup](../../openjdk/jdk/src/share/classes/sun/misc/Signal.java) · [JNI guard comparison](F2-exception-and-guard-entry.md#external-stack-guard-ownership)

| Retained input | SHA-256 |
|---|---|
| SMP fatal report | `37e4aeb8c9c874c742c0bcebbeb54d656d029b774b6619e85a6ea4783b6d210d` |
| Signal fatal report | `4104bda4a51330c7568ebbe3045f8d7306516ca992f6381321a8bfd72d336e11` |
| Odin `src/kernel32/exceptions.cpp` | `3d1ae25ca2f11150efcf66a943108b8137dd74997f8ab7caeb6b1b454a066531` |

### Approved Stage 3 validation

The owner moved signal-dispatch migration and acceptance to Stage 3. The first exception and stack-guard changes retained the Odin dispatcher. The later comparison covered local and concurrent delivery, process shutdown and OS/2 console ingress on the accepted JNI control and the native-event candidate. Stage 3 is closed for the recorded coexistence image. F2-008 retains its independent diagnosis. [Stage 3 closure](F2-exception-and-guard-entry.md#console-ingress-and-stage-3-closure)

| Artifact | SHA-256 |
|---|---|
| Original F2-008 fatal report | `37e4aeb8c9c874c742c0bcebbeb54d656d029b774b6619e85a6ea4783b6d210d` |
| Signal dispatcher control log | `3f73146eb9d0de047cbc9df6d634708bb901ac570c4ca79f2649a1f649269677` |
| Fatal report from signal dispatcher control | `4104bda4a51330c7568ebbe3045f8d7306516ca992f6381321a8bfd72d336e11` |

## Approved synchronization image

The owner approved the PlatformEvent, Parker and interrupt publication increments and the documented ThreadCritical contract. The combined image was generated by relinking the existing isolated product Core on physical ArcaOS 14.103 after comparing the five relevant source files with the build tree by SHA-256. The resulting LX image is byte-identical to the preceding interrupt candidate, which already contained all approved mechanisms. The 253 export name and ordinal pairs and the imported module list match the approved local-time control. The archived comparison distinguishes the added native call sites from remaining compatibility dependencies.

The accumulated console regression passed on the approved local-time control and the combined image with the same hybrid JRE and `-client -Xint -Xms8m -Xmx64m` plus the case-specific flags. The combined image also passed the wider Parker wait, LX loading and unloading, historical JNI invocation, all eight primitive JNI field types in each accessor mode, sequential JNI attach/detach, the JVMTI interrupt snapshot and the original GA5 interruptible process wait. Both runs completed the native clock's 40,000-sample case, 128 interruption rounds, SMP, stack recovery, private heap commitment, Parallel GC, CMS and the F2 subprocess suite. G1, CDS, concurrent JNI attachment, signal-dispatch acceptance and controlled exception/guard qualification retain their recorded dispositions. [F2 status](../especificaciones/F2-hotspot-core.md#current-integration-gates)

| Artifact | SHA-256 |
|---|---|
| Combined `jvm.dll` | `5de50994af613fd73b0b0f9df3dbd723ed0d147793b11cb4645c8e1138f136ff` |
| LX comparison | `de3c6bc1cac082d47c0a62a478de48bcd387c7e82901de378f191a3f6d58d84f` |
| Relink log and source digest file | `0b25929504f570db7b829e75efd97b8301ec23c8b9d03e8209e5f2ab28924431`, `3725c48a50c081acf31ce32c27da697342e4b0b26d99f4846c80ab8549deec51` |
| Control and combined accumulated regressions | `f88460997cf38488c1b8617b638731a18dd7c7b120814fd836832ddc12a6e946`, `7be4d201ec8ffba4183db57bd631b2acdef47aaa8bad3cabbe7e4d4237cb84ce` |
| Original GA5 process wait and LX/JNI lifecycle | `81fa84e92ca5ac9ebe8c4828c5c15f98f41f9c3d414fc3bf8dac2c546132b5b4`, `ed6e265a3fa0192c9d26ebdc47d12f6a981f19d76f0f4962373e943ba5efb727` |
| JNI fields, fast and slow | `ff168509921c30c8b348e50b163f8b53214746eb175fef66721ea7512f15caf7`, `aec5612839d1f5340aab309acdddf789afce284bc763ca42a081f9a1d8f72ea3` |
| Sequential JNI and JVMTI | `1393fdf37f9c51598bd25768764dd3148d25d230468533e2b5957a5ac636ce80` |
| Production-object SMP and instrumented concurrent first use | `d6001eada26da9a8bd0ffd60836471e7f65cf5d62d30149cf8dfad19a80de0d1`, `780785df153c5eaed59af0026d993495895ce09cc01cba67615c2022209c3fb2` |
