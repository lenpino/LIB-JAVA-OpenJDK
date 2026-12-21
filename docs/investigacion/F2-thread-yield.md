# F2 · Native scheduler yield in HotSpot Core

`os::NakedYield` and `os::yield_all` call OS/2 `DosSleep(1)` through the existing FS-switching wrapper. In the reference Odin implementation, `SwitchToThread` returns the result of `DosSleep(1)` and `Sleep(1)` reaches the same API. IBM CP1 describes the clock granularity and the distinct equal-or-higher-priority behavior of `DosSleep(0)`. The Core implementation preserves the one-millisecond request and the previous status mapping. A successful sleep establishes that the API call completed. HotSpot's current `NakedYield` callers ignore the return value. [OS/2 backend](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [Shared entry point](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

## Thread lifecycle audit

| Operation | Existing dependencies |
|---|---|
| Creation and publication | HotSpot allocates the `OSThread` and its interrupt event before it creates a suspended Odin thread. It publishes the handle, ID and initialized state before the start path can release the worker. Odin establishes the TEB, exception frame, thread-local state, DLL notifications and FPU control word before calling the HotSpot entry point. |
| Initial resume | Odin's resume path uses its handle and updates its own suspension bookkeeping. A direct `DosResumeThread` on the packed ID would bypass these state transitions. |
| Attachment | The primordial thread retains its existing handle. JNI-attached threads duplicate their current Odin handle. The VM stores its own per-thread state in native OS/2 TLS. |
| Running and disposal | Priority, context, timing, interrupts and blocking still consume the existing handle and event types. The owner closes each handle through Odin. The native OS/2 TID and the Odin handle have different lifetimes and representations. |

F1 verified DOS thread creation, suspend/resume, and worker completion in a native process. HotSpot's next lifecycle increment needs to preserve suspended publication and the Odin context still required by the stack, exception and handle paths during coexistence. [F1 thread evidence](F1-hilos-tls.md) · [HotSpot lifecycle](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

## Verified results

Product Core built on physical ArcaOS 14.103 in 9.76 seconds. The control and candidate passed interpreted `Thread.yield()` in each of 32 external-thread JNI cycles, Java SMP, three Serial heap cycles, stack overflow, Java thread creation, Parallel GC, and CMS. The candidate also passed the LX loading and historical JNI matrix. It preserved the 253 export names and ordinals and the import module list. The only added import is DOSCALLS #229, `DosSleep` in IBM `BSEORD.H`. [TLS control](F2-thread-local-storage.md#verified-results) · [Yield regression in the JNI agent](../../test/f2/thread-local-storage.c)

| Artifact | SHA-256 |
|---|---|
| Candidate DLL | `218948150063f18d6114d0cbf71fedffd03e59b8df5eef1fa8ecb9a4b600c195` |
| Build log | `ef5caae706b8f560fe1eb59500fd11b301664a693298b1b4c8fcd090290afd4c` |
| Control heap and thread regression | `58178b07d9f29ce264d74dd3d9117c788c4391d0dd3372b5982e4596114c219b` |
| Candidate heap and thread regression | `bb98d0c1777e02ce5609d2d4babdccb90c1c06c5b6354e691523c1eac87f6ab3` |
| Control JNI yield and SMP log | `6ff3e32ee265f590379651b1d9e9002124516d0067b1a9269f825fc8bf3cf195` |
| Candidate JNI yield and SMP log | `e57367da1bf2a7cde80420ac4a6915c7f4e3d78edc752acdd4fea72bcd54e48f` |
| Candidate LX and JNI matrix | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |
