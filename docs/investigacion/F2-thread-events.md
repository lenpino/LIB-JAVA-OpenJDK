# F2 · Native interrupt events and VM completion

Core now uses a private OS/2 manual-reset event for the interruptible `Thread.sleep` path. The existing Odin manual-reset event remains the ABI object returned to GA5 process waiting. Both belong to `OSThread`. The compatibility object is borrowed by the JDK for the life of that thread. Both allocation failure and thread creation failure dispose of resources through their matching backend. A failed creation of a JNI-attached descriptor also closes the newly duplicated thread handle. [Interrupt implementation](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [Handle ownership](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [GA5 binary dependency](F2-ga5-thread-dependencies.md)

IBM CP1 and CP3 describe the distinction between a posted event and its native post count. The ArcaOS native probe saw an initial timeout, `ERROR_ALREADY_RESET` on an idle reset, three successful waits on a posted event, `ERROR_ALREADY_POSTED` on the second post, a reset count of two, a second timeout after reset and a successful repost. Java interruption is binary. Repeated interrupts while the bit is set coalesce, so the production code posts only on the transition to interrupted.

A short OS/2 mutex serializes updates to the flag and both events. A clear and a new post therefore either coalesce in the consumed interrupt or run in the opposite order and leave a pending interrupt. No blocking event wait, park notification, or HotSpot lock acquisition runs under this mutex. The waiting path checks the flag after a wake and retries a stale wake or an OS/2 interruption with the remaining timeout. A timeout leaves a concurrent later interrupt pending. The largest finite wait chunk excludes the OS/2 indefinite-wait sentinel. [Native probe](../../test/f2/thread-events.c) · [Java concurrency fixture](../../test/f2/ThreadServices.java)

The VM thread posts a separate private completion event after reaching its final safepoint and completing its logical shutdown work. `DestroyJavaVM` waits for that event and closes it after coordinated teardown. This event replaces the logical shutdown notification in Core. The OS thread still returns through Odin's established exit path. The event does not claim that Odin thread callbacks or OS termination have finished. [Logical completion](../../openjdk/hotspot/src/share/vm/runtime/vmThread.cpp) · [Observed distinction between logical and physical completion](F2-native-thread-probes.md#observations)

## Verified regression

The product Core build completed on physical ArcaOS 14.103 in 585.41 seconds. GCC compiled the native semaphore probe and the recovered GA5 `javac` compiled the Java fixture into version 50 class files. The previous scheduler-yield Core and the candidate each passed 128 rounds with three competing interrupt sources (384 requests). The matrix exercised posts before sleep, posts after the thread entered timed waiting, interruption of very long waits, clearing, and eight actual sleep expirations. Each build interrupted an actual GA5 subprocess wait while its child remained alive. Both targeted processes ran their shutdown hook and exited normally through the launcher. The test did not inject an OS-level asynchronous interrupt or force a specific interleaving at the timeout boundary.

The cumulative matrix passed three Serial heap cycles with identical capacities, stack overflow, Java threads, SMP, Parallel GC, CMS, sequential JNI attachment and detachment, LX loading and historical JNI. The eight focused JNI field getters passed with fast accessors enabled and disabled. The reported JNI concurrency incident remains open and is separate from Java interrupt-poster concurrency. [F2-003](../incidencias.md#f2-003--concurrent-jni-attach-and-detach)

LX comparison preserved all 253 export names and ordinals and the import module list. DOSCALLS gained event calls #324 and #326–329 and mutex calls #331 and #333–335, as named in IBM `BSEORD.H`. Direct `WaitForMultipleObjects` import #721 disappeared from Core. The real GA5 `java.dll` still imports it and uses the preserved `JVM_GetThreadInterruptEvent` export. [Binary boundary and recommended F3 prerequisite](F2-ga5-thread-dependencies.md)

| Artifact | SHA-256 |
|---|---|
| Candidate DLL | `2de2de98f02b9f01d41e326064c275d896080e3cc0dd4faec7b58578e4058d3a` |
| Build status | `20975c9fd810056d745d0126bc2880e27af8ceac6ac4b1ead12caca83118c8c7` |
| Build log | `f73e8e280aa232665e9d623810cc74db8aacb8946dfedc29ef00b72312122761` |
| Native event and fixture build log | `2ceef5adff697e3caf995d67cdd72ce197a4f07c02e9d7e1cc54ac8b51548795` |
| `ThreadServices.class` | `5627f7a18ce0dadfe6ca4047d5def7300ddeacc91992722332d5f963b43f909d` |
| Control and candidate interrupt and process logs, identical | `abad701347b8ca97fc05a5c5e499851312ff909f8efc09f5a66b7d4a456315c6` |
| Candidate heap, stack, and GC log | `ecf482f1b59efb20e5225bd34bac5b49e45bad2302b49ca6e427ad466090af0c` |
| Candidate JNI attach and SMP log | `90b5d7e8a1220b82bc83a4fbbb918af1e8b72cfa00f89ec0dd420fe87c182873` |
| Candidate LX and historical JNI log | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |
| Focused JNI with fast getters | `ff168509921c30c8b348e50b163f8b53214746eb175fef66721ea7512f15caf7` |
| Focused JNI with slow getters | `aec5612839d1f5340aab309acdddf789afce284bc763ca42a081f9a1d8f72ea3` |

The [follow-up interrupt and shutdown audit](F2-interrupt-shutdown-audit.md) records the synchronized JVMTI reads and the later separation between logical completion and the OS/2 join before resource destruction.
