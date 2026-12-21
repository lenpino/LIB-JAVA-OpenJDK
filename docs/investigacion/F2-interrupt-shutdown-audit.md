# F2 · Interrupt synchronization and VM thread resource lifetime

## Interrupt consumers

The audit covers the OS/2 x86 Core configuration. The interrupt mutex serializes the Java interrupt bit, the private DOS event and the Odin compatibility event. Resource construction initializes the bit before publication. Java interrupt notifications to Parker and ParkEvent happen after the mutex is released. [Native implementation](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [HotSpot interrupt paths](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

| Consumer | Synchronization and lifetime |
|---|---|
| Java `Thread.interrupt`, JVMTI interrupt, `Thread.interrupted/isInterrupted`, and interruptible sleep | Mutations and observations reach the native interrupt mutex. The target is either the caller or protected by the calling thread path. `JVM_IsInterrupted` holds `Threads_lock` for another Java thread. Sleep waits without the interrupt mutex, then checks and consumes the flag with the mutex held. |
| Object monitor waits, JVMTI raw monitors, and Parker | Use the shared interrupted query with the requested clear or peek semantics. They do not reset the native or Odin event directly. |
| JVMTI `GetThreadState` | Previously read the flag directly. Core now acquires `Threads_lock` before resolving the Java thread and keeps it through the synchronized snapshot so the target descriptor and its mutex remain alive. |
| JVMTI `GetThreadListStackTraces` and `GetAllStackTraces` | Share the stack snapshot function at a safepoint. Their direct flag read now uses the OS-level synchronized query. The safepoint keeps the target descriptor alive. The OS-level entry avoids the ordinary Java caller's debug assertion about `Threads_lock`. |
| GA5 `ProcessImpl` | Borrows the existing Odin manual-reset event and only waits on it. The subsequent Java interrupt check clears both event views and the bit through HotSpot. The historical export continues to return the Odin handle with its established ABI. |
| Generated code and diagnostics | The direct field-read intrinsic is in C2 and is outside Core. Serviceability metadata exposes the field for diagnostic snapshots. The intrinsic needs a separate protocol audit when C2 adopts these services. |

The interrupt mutex's critical sections only touch the bit and event objects. They release before making a Java transition, notifying Parker or ParkEvent, or acquiring a HotSpot monitor. This removes a reverse lock edge when the JVMTI query holds `Threads_lock` or executes at a safepoint. [JNI thread state entry](../../openjdk/hotspot/src/share/vm/prims/jvm.cpp#L2967) · [JVMTI GetThreadState](../../openjdk/hotspot/src/share/vm/prims/jvmtiEnv.cpp#L670) · [JVMTI stack snapshots](../../openjdk/hotspot/src/share/vm/prims/jvmtiEnvBase.cpp#L1214) · [C2 intrinsic](../../openjdk/hotspot/src/share/vm/opto/library_call.cpp#L2680) · [GA5 binary evidence](F2-ga5-thread-dependencies.md)

## Logical completion and physical join

The event-only implementation let the destroyer release the `OSThread` after `VMThread::run` posted. The reference Odin `Win32ThreadProc` still unwinds its exception context, uses the original handle to mark termination, calls DLL detach notifications and cleans up its TEB after the HotSpot callback returns. In Odin 0.8.9 the handle can become signaled before those callbacks. Also, `Thread::~Thread` clears TLS only when the thread deletes itself. Deleting VMThread from the JNI destroyer could therefore leave the exiting worker's native TLS pointing to a destroyed object. [Original cleanup](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp#L285) · [Observed Odin lifecycle](F2-native-thread-probes.md#observations)

The Core wrapper now identifies the VMThread before executing its payload. After `VMThread::run` and the hybrid exception wrapper return, it clears its own HotSpot TLS, records the current OS/2 TID and posts its logical completion event as the last HotSpot action. It returns to Odin without further access to the descriptor or CodeHeap accounting. The destroyer observes the event, joins the published TID using `DosWaitThread`, and only then deletes the VMThread, closes its original Odin handle and closes the completion event. The OS/2 join is separate from the earlier logical signal and the Odin handle's early transition to signaled.

The join occurs at the final shutdown safepoint. The known worker publishes its own TID before posting. An invalid TID is accepted as the recorded OS/2 case where that worker has already exited. Other unexpected wait errors stop the teardown before resources are released. OS/2 can reuse an exited TID. The final safepoint excludes further HotSpot worker creation, and arbitrary outside-VM thread creation during DLL teardown was not exercised in this matrix. A reused TID cannot make the original worker appear dead while still alive. [Wrapper epilogue](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp#L442) · [Native join](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp#L199) · [DestroyJavaVM ordering](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp#L3687)

## Verified regression

The final product Core built on physical ArcaOS 14.103 in 21.08 seconds. The event control and candidate both passed JVMTI queries before interruption, with the bit set, and after clearing it, through `GetThreadState` and `GetThreadListStackTraces`. Both also passed 128 interruption rounds with 384 requests, the GA5 process wait while the child was alive, and normal launcher shutdown with hooks. The candidate passed the three Serial heap cycles, Parallel GC, CMS, stack overflow, SMP, sequential external JNI attach/detach, historical LX/JNI, and all eight JNI primitive field getters with fast accessors enabled and disabled.

LX inspection preserved the 253 exported names and ordinals, including ordinal 202 for `JVM_GetThreadInterruptEvent`. It preserved the module list and added DOSCALLS #312 and #349, `DosGetInfoBlocks` and `DosWaitThread` in IBM `BSEORD.H`. The JNI attachment test is sequential. F2-003 stays open for concurrent attachment. [JVMTI probe](../../test/f2/thread-local-storage.c) · [Interruption regression](../../test/f2/ThreadServices.java) · [F2-003](../incidencias.md#f2-003--concurrent-jni-attach-and-detach)

| Artifact | SHA-256 |
|---|---|
| Candidate DLL | `7e9806ae6bbdcb33c380a2cebc41732fc83dc0619d64f84dab1fda8952287b7b` |
| Build status | `209155179d8a5ebfad9fc2e32583d8a1f78efaa45ec32bba0997b2766d595f9e` |
| Build log | `1e9f5443c79ff2dd59586b7ba70b7c00533d1617f9a8e828cd6e6e490c344bd8` |
| Targeted interrupt, process wait and shutdown logs, identical | `abad701347b8ca97fc05a5c5e499851312ff909f8efc09f5a66b7d4a456315c6` |
| Candidate heap, GC and stack log | `412c982b0baab3e5051db0c19a0d0efd1a8bb81c7d996aee3345c34c940efed6` |
| Candidate JVMTI, JNI attach and SMP log | `ee59cc0ff5f068887e655a686aa8cc83c8d7f247d2403096dc1aa30ad9df1961` |
| LX and historical JNI log | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |
| Fast getter log | `ff168509921c30c8b348e50b163f8b53214746eb175fef66721ea7512f15caf7` |
| Slow getter log | `aec5612839d1f5340aab309acdddf789afce284bc763ca42a081f9a1d8f72ea3` |

## Follow-up risk verification

The [shutdown risk probes](F2-shutdown-risk-probes.md) reproduce immediate DOS TID reuse, observe an Odin detach callback during the final safepoint, and exercise JVMTI snapshots concurrently with interrupt state changes. The physical wait preserves resource lifetime, with a remaining identity risk when independent native workers can start during shutdown.
