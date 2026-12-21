# F2 · Native private memory reservation and release

HotSpot Core uses the kLIBC `DosAllocMemEx` and `DosFreeMemEx` pair for ordinary private reservations. The allocator requests high-arena eligibility for an unrestricted address and uses `OBJ_LOCATION` for an exact address. The requested address is accepted only if the API returns that same address. The 64 KiB granularity matches the value that the OS/2 Win32 backend has exposed to HotSpot. IBM's SMP Toolkit note on `OBJ_ANY` describes the 512 MiB arena boundary, and the kLIBC `os2emx.h` extended API declarations specify the address and release contract. [F1 allocation evidence](F1-memoria.md) · [Native implementation](../../openjdk/hotspot/src/os/os2/vm/os2_virtual_memory.cpp)

## Ownership

The native release path verifies the private object base and the requested extent with `DosQueryMem` before calling `DosFreeMemEx`. It rejects an interior address, a prefix of a larger object, a range extending beyond one object, and a shared object. This validation follows IBM CP1's description of the `PAG_BASE` flag and its page-run and object-boundary behavior. A preliminary probe using a 16 KiB low-arena exact reservation encountered additional reserved pages at the requested end. The native path uses HotSpot's existing 64 KiB granularity for both reservation and release.

## Alignment and split consumers

| Operation | HotSpot Core consumers | Conditions at release |
|---|---|---|
| Reservation alignment | `ReservedSpace::initialize`, the compound `ReservedHeapSpace` constructor through `ReservedSpace::reserve_and_align`, and the fallback inside `os2_reserve_pages` | Each retry discards a fresh, private, uncommitted object before returning the final address. The caller has exclusive ownership until the result is published. |
| Reservation split | `GenCollectedHeap::initialize`, `PermanentGenerationSpec::init`, `CompactingPermGenGen`, and `FileMapInfo::map_region` during CDS initialization | The checked release requires the exact native object and rejects any committed page before freeing it. GenCollectedHeap without CDS, Parallel GC and G1 use `first_part` or `last_part` to form views without splitting. An interior view remains part of its original owner. |

An ordinary owner can still dispose of its complete object after use. For splitting, the caller owns the unpublished range throughout validation and release. No other HotSpot user may commit or dispose of it during that interval. The guard rejects committed runs and invalid extents without changing the reservation. GenCollectedHeap and the permanent generation fall back to views of their current owner when sharing is optional and a split is refused. With CDS enabled, GenCollectedHeap separates each generation before initializing it. Each later split takes place in the still-uncommitted remainder. Archive mapping replaces a reservation only after that part has been released. Required sharing reports an initialization failure.

The OS does not make release and exact reacquisition atomic. Another reservation can win the address in the gap. `OBJ_LOCATION` then refuses the collision. The compound alignment path can retry with a larger temporary object. A split that loses either exact address stops initialization before publishing the new views and attempts to release its own first half if the second acquisition failed.

| Origin | Matching release |
|---|---|
| Private Core reservation from kLIBC `DosAllocMemEx`, including the exact-address retries | kLIBC `DosFreeMemEx` via `os2_release_pages` or the checked uncommitted release |
| Odin special allocation or executable archive allocation from `VirtualAlloc` | Odin `VirtualFree` |
| Odin file view | Odin `UnmapViewOfFile` |
| Hybrid stack guards | Existing stack guard removal and exception paths |

Allocator provenance follows the call path and object lifetime. `DosQueryMem` checks base, extent and page state for a known native reservation. [Platform entry points](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [ReservedSpace](../../openjdk/hotspot/src/share/vm/runtime/virtualspace.cpp) · [Archive mapping](../../openjdk/hotspot/src/share/vm/memory/filemap.cpp) · [Guard cleanup](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp)

Discontinuous decommit and executable pages are documented in the page-commitment report. The existing Core callers pass committed ranges and the native probe preserves committed neighbors on rejected disjoint decommit. On the measured ArcaOS build, `DosQueryMem` returned `0x13` for both RW and RWX allocations and the executable probe returned 42. The report records the IBM x86 query semantics and the limits of that result for the interpreter, CodeCache and future JITs. [Page commitment and executable pages](F2-page-commitment.md)

## Reproduction

Build product `Variant=core` in the F2 environment. Link `test/f2/virtual-memory.cpp` with the production OS/2 memory source and run it in a separate console process. The probe validates aligned placement, exact allocation at low and high addresses on the measured configuration, rejection of a collision, rejection of invalid releases, preservation of bytes after refusal, and reuse of the exact address after a valid release. [Build procedure](F2-inicio.md#reproducción-del-build-de-control) · [Memory probe](../../test/f2/virtual-memory.cpp)

## Verified evidence

The product Core build completed in 12.53 seconds on physical ArcaOS 14.103 with exit code 0. The LX audit preserved all 253 export names and ordinals and the imported module list. The new imports are `LIBC063.#171` and `LIBC063.#177`, the kLIBC forwarders for `DosAllocMemEx` and `DosFreeMemEx` identified in F1.

The console probe passed for a 128 KiB object aligned to 2 MiB at `0x21200000`. It rejected the occupied-address request and all invalid release extents, retained the committed data, and reclaimed the same address after releasing the complete object. Exact allocation and release also passed at `0x02170000` in the low arena.

| Artifact | SHA-256 |
|---|---|
| Page-commitment control DLL | `7f2d27cbec1c2e839ee3ff643affb8da31505ecd6aeb7df7bac7c07bbd89c6b7` |
| Reservation candidate DLL | `afcd0a65b9075cfedafe118f9ba549272d1ec752bed42b2e0dba5c294f7849b6` |
| Reservation build log | `e52b0392714942f7809d3a7ef75f178f2263cedf64412089cd30dc7f3fd76fbf` |
| Initial native probe log (historically recorded) | `b6535cf959d0d682741c4634d472bc8c98432ce7faa0a819c574ab80392397a6` |
| Initial low-arena extent observation | `82cdef9fe399da83ae86cfe3e61da5e80c5b9d1b65a1d807fc1e764ce6bd8957` |

The initial probe log path was reused by a later run, so its historical digest could not be checked against the original file. The recovery run and the later ownership probe are available and independently verified.

The recovered control log shows that the previous Core completed the Serial heap, stack, thread, Parallel GC, and CMS checks. Its final line records the start of the G1 case. The target stopped responding over SSH before the case produced a result and before the reservation candidate was installed in the test JRE. The log locates the interruption in the test sequence. The cause of the interruption and the outcome of the G1 process are unverified. The verified SHA-256 of the recovered log is `2a7d10c2c9127ea414013c0c228cfe863cc030b60ad31b185077f7823db75673`.

## Regression after restoring access

After SSH was restored, the control and candidate ran in the same isolated GA5 JRE, with only `bin/client/jvm.dll` swapped and verified by SHA-256. Both passed three cycles of Serial heap expansion and contraction with identical capacities, the stack overflow and thread cases, and the allocation workload with Parallel GC and CMS. The candidate passed the native LX loading, interpreted startup, and historical JNI matrix. Its LX and JNI log matched the page-commitment control's earlier matrix byte for byte.

The native memory probe passed again after access was restored. The same invocation then failed to start the GA5 compiler with exit code 6. The Java regression resumed using the classes already compiled from the same sources. G1 was excluded from the recovery matrix because the earlier run lost the target during its G1 case.

| Recovered regression evidence | SHA-256 |
|---|---|
| Control heap, stack, thread, Parallel GC, and CMS log | `cc2ad65117aa5950d221112efe47e927828fd05c5defb65169a940efc60fa306` |
| Candidate heap, stack, thread, Parallel GC, and CMS log | `9d93a187a82097c13c016fb6617c81a822d25696144eceb6291770e3a96bbc86` |
| Candidate LX and JNI matrix | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |
| Native probe rerun and GA5 compiler launch failure | `7a4b5456c14f16cf87c397acfed45a982c2df1273d9bd4653ed550e5f460dd17` |

The tracked follow-ups are the [inconclusive G1 run](../incidencias.md#f2-001--g1-regression-interrupted) and the [GA5 compiler launch failure](../incidencias.md#f2-002--ga5-javac-bootstrap-launch-failure). The complete digests of the final two logs were recomputed from the original files.

```text
7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579  lx-regression.log
7a4b5456c14f16cf87c397acfed45a982c2df1273d9bd4653ed550e5f460dd17  post-recovery-native.log
```

## Ownership guard verification

The revised Core build completed on physical ArcaOS 14.103 in 16.62 seconds. The native probe used the production release helper. It committed a page, stored byte value 42, rejected the split release of the full object, and verified the byte before disposing of the owner. It then reacquired the exact address and accepted the checked release of the fresh object.

The preceding reservation DLL and the revised build each passed the three Serial heap cycles, stack overflow, threads, Parallel GC and CMS in the same isolated JRE. The candidate passed the LX and JNI matrix. The matrix does not exercise CDS archive mapping. In the normal generational heap layout, the permanent generation is an interior view of the original heap object and cannot be split as an independent owner. [GenCollectedHeap reservation](../../openjdk/hotspot/src/share/vm/memory/genCollectedHeap.cpp) · [Permanent generation initialization](../../openjdk/hotspot/src/share/vm/memory/generationSpec.cpp)

| Ownership guard artifact | SHA-256 |
|---|---|
| Candidate DLL | `710fdaef958facb0e16e370097dd6bb54ca7082c78a22937f589b8396d0c13af` |
| Build log | `7cf0657a12f439ada78a8f7c4ecfbcf56db6e37c0ce3aba2b9e2d74eacebff2d` |
| Native probe log | `20bea1db916f5ae2e37a55da0e5d1a3feceec5776c3df4145d96d18806d489e5` |
| Control regression log | `d30378f8ecf0517ba8abd11a4216a49431c237fa7652b903f74fac78388866b8` |
| Candidate regression log | `a1803cd06b0c8a69c6363d5cd4f7c6c19f22a906a71e132b40f4389caa1a8503` |
| Candidate LX and JNI matrix | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |

## Archive ownership follow-up

When loading CDS, the generational heap splits each prefix before that generation commits pages. The remainder stays a separate uncommitted object, so permanent-generation and archive splits never release earlier live generations. The final revision keeps the native tail after releasing a prefix for an Odin mapping. On optional archive mapping failure it unmaps only successfully mapped regions, using `UnmapViewOfFile` for file views and `VirtualFree` for executable private archive regions, then disposes of the remaining native reservations. Required sharing stops initialization. The full ordinary matrix was repeated with this revision in the TLS build. [Final matrix](F2-thread-local-storage.md#verified-results)

An additional `-Xshare:dump` run in a separate GA5 JRE returned 139 after the class-loading marker with the reservation build and with the earlier page-commitment control. The failure predates the reservation migration. Successful archive creation and loading remain unverified.

| Archive generation evidence | SHA-256 |
|---|---|
| Page-commitment control log | `6cfdb77fd1466a285ed767d1d74447df5961afd420429e31159da2e1d6fc8c3e` |
| Reservation ownership control log | `d66f18b13651c22c144e57dffef254868995218de7d5c72ef50ad30709b70307` |
