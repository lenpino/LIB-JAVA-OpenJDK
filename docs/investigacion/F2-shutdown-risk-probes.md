# F2 · Shutdown and safepoint risk probes

The probes ran on physical ArcaOS, OS/2 4.50 revision 14.103, with GCC 4.5.2 and the pinned Odin 0.8.9 and kLIBC artifacts from the [F2 thread probes](F2-native-thread-probes.md). The agent ran the current Core JVM with `-client -Xint -XX:+UseSerialGC -Xms8m -Xmx64m` and the F0 Hello class. The JVM SHA-256 was `7e9806ae6bbdcb33c380a2cebc41732fc83dc0619d64f84dab1fda8952287b7b`. [Prior interrupt and shutdown audit](F2-interrupt-shutdown-audit.md)

## Native thread identity

The [isolated DOS probe](../../test/f2/thread-id-reuse.c) joined TID 2 and immediately started another thread behind a release gate. ArcaOS assigned TID 2 to the replacement on the first attempt. Polling the original number returned 294 (`ERROR_THREAD_NOT_TERMINATED`) while the replacement was held. IBM CP1 documents that `DosWaitThread` accepts a caller-process TID, with 294 for a live thread in a nonblocking query and 309 (`ERROR_INVALID_THREADID`) for an invalid TID. This experiment demonstrates the identity ambiguity directly.

The original physical join keeps the Odin-owned VMThread descriptor alive through native exit. If an independent native thread obtains that number after the VMThread's physical exit and before the join resolves the TID in the kernel, the destroyer can wait for the replacement. It can stall indefinitely if the replacement has no completion bound. That case delays resource release. The original is already gone by the time the replacement can acquire the number. The final safepoint constrains HotSpot threads, while native code outside HotSpot can still create OS/2 threads. Repeated polling of the same numeric TID has the same ambiguity. The later platform comparison established the event-based ownership boundary for the kLIBC worker. The original join and risk remain on the Odin-owned path. [Core waiter](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [Native retirement](F2-shutdown-ordering.md#selected-native-ordering)

## Odin detach at the final safepoint

The [JVMTI agent](../../test/f2/shutdown-risk-agent.c) registered a DLL thread callback with Odin, identified the VMThread during a forced Serial GC and armed the observer at VMDeath. The daemon advanced before shutdown. The VMThread's actual detach callback could query its current Odin handle, reported exit status 259 (`STILL_ACTIVE`), and observed zero daemon progress while it waited for 200 ms. The JVM exited successfully. The bounded delay demonstrates the loss of Java progress inside the callback. A callback that waits indefinitely for that progress would prevent the physical join.

Odin 0.8.9 calls `HMSetThreadTerminated` before DLL thread notifications. DLL TLS and TEB destruction and effective OS/2 termination follow those notifications. The lifetime marker and an observed Win32 exit status do not establish that cleanup completed. `Win32DllBase::detachThreadFromAllDlls` holds `dlllistmutex` while invoking `DllMain(DLL_THREAD_DETACH)`. A callback can deadlock if it waits on a lock owned by a Java thread stopped at the final safepoint. Holding the loader mutex through notification also serializes other Odin loader operations. HotSpot waits a bounded number of iterations for threads in native state before proceeding at the final safepoint. That wait cannot break a dependency on Java execution held at the safepoint. [HotSpot final safepoint](../../openjdk/hotspot/src/share/vm/runtime/vmThread.cpp#L300) · [Bounded native quiescence](../../openjdk/hotspot/src/share/vm/runtime/vm_operations.cpp#L386)

The GA5 dependency audit found no explicit thread-detach branch in the registered networking DLL. The experiment exposed the dependency for an observer and produced no shutdown hang in the tested Core workload. Keep arbitrary native callbacks and desktop integrations outside that conclusion. Validate callback progress requirements before extending lifecycle acceptance to additional libraries. [GA5 binary and source audit](F2-ga5-thread-dependencies.md)

## JVMTI interrupt mutex at safepoints

`GetThreadState` holds `Threads_lock` through its synchronized interrupt read. `GetThreadListStackTraces` and `GetAllStackTraces` both use `VM_GetMultipleStackTraces::fill_frames` at a safepoint, where the target descriptor remains alive. They acquire the same DOS mutex through the OS-level interrupt query. The OS/2 mutex owners perform short flag and event operations. Waiting on the interrupt event and unparking Java threads happen outside the mutex. The Odin source routes `SetEvent` and `ResetEvent` through an unlocked handle table lookup and the O32 event operations. This audit found no Java safepoint transition, loader callback, or reverse HotSpot lock order in the protected region. [Synchronized operations](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp#L146) · [Thread state](../../openjdk/hotspot/src/share/vm/prims/jvmtiEnv.cpp#L667) · [Stack snapshots](../../openjdk/hotspot/src/share/vm/prims/jvmtiEnvBase.cpp#L1214)

The agent completed 256 one-thread JVMTI stack snapshots while the target daemon repeatedly posted and cleared its own interrupt state. The heartbeat reached 256 by the end of the snapshot loop, and both the agent and the JVM exited successfully. The probe exercised competing interrupt operations and snapshots. It did not instrument the mutex to measure blocked acquisitions or force a particular acquisition order. Preserve the short critical section when changing the interrupt backend.

## Evidence

| Verified artifact | SHA-256 |
|---|---|
| Build log | `80e369a256eb6504e82c2c3bf60c6d63c88a4dfb5608aacaf21edaf15cc65bb2` |
| TID probe log | `268a5f6fb6643e9bd5458904e3486e0cd4310f0f393a95f86eef222c11588806` |
| JVMTI and detach probe log | `d7d03b5a0d67c1a660533b3355a0947a0695d48c9688f2de5b99771023c1914b` |

Odin source reviewed at `src/kernel32/thread.cpp` (`HMSetThreadTerminated`, `Win32ThreadProc`), `windllbase.cpp` (`detachThreadFromAllDlls`), `hmevent.cpp` and `handlemanager.cpp`. Both probes returned 0. No Core JVM component was rebuilt for these experiments.
