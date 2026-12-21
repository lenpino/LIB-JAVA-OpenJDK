# F2 · Native page commitment in HotSpot Core

This report describes the page-commitment control. The next increment is recorded in the [reservation and release report](F2-virtual-reservation.md).

HotSpot Core on OS/2 now commits and decommits reserved pages through `DosSetMem`. Executable commitments request `PAG_EXECUTE` along with read and write access. The existing reservation and release paths still own their memory objects. Stack guard pages retain the hybrid allocation and protection path, which accounts for Odin's special handling of stack decommit. File mappings and the polling page retain their existing paths. [Native implementation](../../openjdk/hotspot/src/os/os2/vm/os2_virtual_memory.cpp) · [HotSpot call sites](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

IBM Control Program Programming Reference (CP1), the sections on `DosSetMem` and `DosQueryMem`, and `BSEDOS.H` and `BSEMEMF.H` describe page commitment and access protection. A direct characterization on ArcaOS 14.103 reproduced return code 5 (`ERROR_ACCESS_DENIED`) for repeated commit, mixed-state commit, and repeated decommit. The commit fallback queries each page run and applies the requested access to committed runs before continuing. Before issuing a decommit call, Core validates the complete range and identifies its contiguous committed span. Disjoint committed spans are rejected before any pages are discarded. [F1 memory evidence](F1-memoria.md)

## Verification

- Compile `test/f2/virtual-memory.cpp` and the production `os2_virtual_memory.cpp` together as a native console executable using GCC 4.5.2, `-std=gnu++98 -Wall -Wextra -Werror -O2 -Zomf`, and the OS/2 source directory as the include path. The test checks mixed and repeated requests, data preservation, zeroed pages after recommit, released-address rejection, and the state of an adjacent page.
- Compile `HeapCommitment.java` with the GA5 compiler and run it with `-client -Xint -Xms8m -Xmx64m -XX:+UseSerialGC -XX:MinHeapFreeRatio=10 -XX:MaxHeapFreeRatio=20`. The workload grows and shrinks the heap three times and checks the contents of retained objects.
- Use the isolated GA5 JRE from the LX loader test for both the control and the candidate. Run the stack and thread scenarios from the F0 regression and repeat the LX loader and JNI matrix with the candidate. [Native memory test](../../test/f2/virtual-memory.cpp) · [Heap test](../../test/f2/HeapCommitment.java) · [LX loader matrix](F2-cargador-lx.md)

## Results

The product Core build completed on physical ArcaOS 14.103 with exit code 0. The LX comparison preserved the control's 253 export names and ordinals and added direct `DOSCALLS` references to `DosSetMem` (305) and `DosQueryMem` (306), as identified by IBM `BSEORD.H`.

The native test rejected a decommit request spanning two committed runs separated by a reserved page, preserved both committed runs, and accepted a request with one committed run and a reserved prefix or suffix. Recommitting the tested pages yielded zero-filled memory. This host reported attributes `0x13` for the direct executable-commit reference as well as the production path. The interpreted startup and Java tests exercised the generated interpreter code in the candidate.

The control and candidate reported identical heap capacities in all three serial GC cycles. Values are bytes.

| Cycle | Initial | Expanded | Shrunk |
|---|---:|---:|---:|
| 1 | 8,126,464 | 34,041,856 | 22,192,128 |
| 2 | 22,192,128 | 35,733,504 | 23,085,056 |
| 3 | 23,085,056 | 30,597,120 | 20,344,832 |

Both builds passed the stack overflow and thread tests. The candidate passed the full LX and JNI matrix, whose output matched the previous LX candidate byte for byte. The first heap test stopped collecting as soon as capacity decreased, which left insufficient room to demonstrate a second expansion. The corrected test collects until capacity falls below the next workload's live allocation and checks all three completion markers.

| Artifact | SHA-256 |
|---|---|
| Native characterization log | `de6e79f9f575e2494a2a86a1d39cd427e0306f0a010ccb0e20df147a7b469c5c` |
| Build log | `b591c60ddc9ceb7ee9c6b70ed740502bb1914a2bb44d37fdaa57778e00dd41d9` |
| Candidate `jvm.dll` | `7f2d27cbec1c2e839ee3ff643affb8da31505ecd6aeb7df7bac7c07bbd89c6b7` |
| Native memory test log | `603f9a7bb458a8c48cabc487707feb65c5c8aeb5a67c6740ab5bd73f8ef2aee4` |
| Control heap and regression log | `5bfcd0ff2abcc3e8943e54b3eb1519fc7de9d261d159ce2270b406fc0a955d9a` |
| Candidate heap and regression log | `0d169348140b79803bf3a4d199932a6779dc8223b8004ba543259bc8e4c95d33` |
| Candidate LX and JNI matrix | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |

## Consumer audit

| Direct caller in the OS/2 Core source selection | Range and ownership |
|---|---|
| `VirtualSpace::shrink_by` | Each of its three calls removes a contiguous tail of the committed lower, middle, or upper subspace. Each subspace tracks one committed boundary. Its boundary changes after a successful call. Serial and CMS generations, their metadata, and G1's current heap storage reach this path indirectly. |
| `CardTableModRefBS::resize_covered_region` | Passes a single `MemRegion` cut from the committed tail, minus other generations' owned range and the guard page. `MemRegion::minus` does not represent disjoint results. The adaptive-boundary case skips this call. |
| `PSVirtualSpace::shrink_by` and `PSVirtualSpaceHighToLow::shrink_by` | Parallel Scavenge removes one contiguous committed end, in opposite directions, and updates its boundary on success. Special precommitted reservations bypass the operation. |
| `CardTableExtension::resize_update_committed_table` | Its additional decommit call is disabled by `#if 0` because ownership overlaps when generation boundaries move. |
| `JavaThread::create_stack_guard_pages` failure cleanup | The shared source has a direct call for other targets. OS/2 Core uses `os::remove_stack_guard_pages` here so cleanup stays with the hybrid stack allocator, as on normal thread exit. |

The compiled Core object list includes Serial, CMS, Parallel Scavenge, and G1 sources. G1 in this tree shrinks a contiguous suffix through `_g1_storage.shrink_by`. No active caller needs to discard multiple disjoint committed runs in one request. Preserving that restriction avoids reporting a failed operation after discarding pages still covered by the caller's committed boundary. Microsoft's general Win32 contract permits already-decommitted pages in the requested range. The historical Odin implementation instead calls `DosSetMem(PAG_DECOMMIT)` directly for ordinary memory. The restriction should be reevaluated when a future collector introduces sparse uncommit or independently committed regions. [VirtualSpace](../../openjdk/hotspot/src/share/vm/runtime/virtualspace.cpp) · [Card table](../../openjdk/hotspot/src/share/vm/memory/cardTableModRefBS.cpp) · [Parallel virtual spaces](../../openjdk/hotspot/src/share/vm/gc_implementation/parallelScavenge/psVirtualspace.cpp) · [Parallel card table](../../openjdk/hotspot/src/share/vm/gc_implementation/parallelScavenge/cardTableExtension.cpp) · [G1 heap](../../openjdk/hotspot/src/share/vm/gc_implementation/g1/g1CollectedHeap.cpp) · [Thread guard cleanup](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp) · [Microsoft VirtualFree documentation](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree)

C1 and C2 continue to use the hybrid backend. In this tree, the shared `CodeHeap` commits on reserve and expansion. Its `shrink_by` is unimplemented, and freeing a code blob returns its block to the CodeHeap free list. Neither compiler currently adds a caller that decommits code pages. A future CodeCache that returns backing pages must account for allocator boundaries, code liveness, and the granularity of an uncommit request. [CodeHeap](../../openjdk/hotspot/src/share/vm/memory/heap.cpp)

## Execute permissions

`0x13` is `PAG_COMMIT | PAG_READ | PAG_WRITE`; the requested `PAG_EXECUTE` bit is `0x04`. IBM CP1's `DosQueryMem` remarks document that on the Intel 80386 permission model, read and execute are equivalent and write implies both. They also describe differing read/execute reporting across OS/2 releases. On this ArcaOS 14.103 installation, two separate console processes committed private memory with RW and RWX respectively. Both queries returned `0x13`, and the same IA-32 routine returned 42 in both processes. The result is consistent with executable access being available without a separately reported bit for these mappings. It does not identify the kernel's internal flag encoding or establish NX policy for other memory types or kernels.

Core continues to request `PAG_EXECUTE` for the CodeCache and interpreter stubs. The interpreter startup and regression tests validate executable code on the measured host. C1/C2 must independently validate compiled-method execution, CodeCache growth, and any intended separation between writable and executable pages on their final configurations. `DosQueryMem` alone is not sufficient evidence of executable permission or NX enforcement. The execution probe log has SHA-256 `7fa1067c2fd1e416ee3913bbf3754e69e86a5ad8637a29e8cef4739aa1ccab3c`.

## Evidence checksum verification

The final row of the evidence table was recomputed against the complete `lx-regression.log`. Its SHA-256 is the full 64-character value:

```text
7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579
```
