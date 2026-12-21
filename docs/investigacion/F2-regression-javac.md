# F2 · GA5 regression compiler recovery

The historical failure occurred after the native reservation probe. GA5 `javac.exe` reported that it could not load its bootstrap Client `jvm.dll` and returned 6. The compiler failure log has SHA-256 `7a4b5456c14f16cf87c397acfed45a982c2df1273d9bd4653ed550e5f460dd17`. [Original observation](F2-virtual-reservation.md#regression-after-restoring-access)

On physical ArcaOS 14.103, the same GA5 SDK returned `javac 1.6.0_27` and compiled a new Java 6 program using both the original build-style environment and a process-local runtime environment. The latter used `LIBPATHSTRICT=T`, the GA5 JRE `bin` and `bin\client` directories first in `BEGINLIBPATH`, then the F0 Odin runtime and OS/2 libraries. Alternate JRE and VM overrides were cleared in that process. Both invocations used `-source 1.6 -target 1.6` and wrote to new output directories. The original launch failure did not recur. Its cause remains unknown.

A separate invocation of GA5 `javac.exe` compiled the repository's `HeapCommitment.java` and `Baseline.java` to an empty output directory. The three archived class headers contain major version 50. The approved F2 Core ran the newly generated simple program, `Baseline smp`, and all three Serial heap cycles with exit code 0. The compiler ran in GA5's context and the classes ran in the isolated Core regression JRE. The reference Core DLL matched the approved SHA-256 before execution. [Heap and SMP sources](../../test/f2/HeapCommitment.java) · [Baseline cases](../../test/regression/Baseline.java) · [Core reference](F2-thread-yield.md#verified-results)

| Evidence | SHA-256 |
|---|---|
| Original-environment and isolated-environment compile logs, identical | `0f446b994e45d802cc725ff25c105a73073460596f81f1f61c15ade393ce421c` |
| Simple program class | `7a93cac28f66568f2074e1ffb968587f7e148353ea500bbb20d3cf5299b6ae25` |
| Simple program execution log | `738eaf1f67ce521544b6ae98b403e1499cedb915087aad54e28c7391878e839c` |
| Fresh regression compile and execution log | `de5a663d551d702d7ebcdd2adfd1e413f8078d3d9cffc1fb1627a1e6142979f1` |
| New `HeapCommitment.class` | `b5cda8f89f48249e38c8badb55e9dbd3f3ae25c1b3d851120206170f640d5fa7` |
| New `Baseline.class` | `743daf1852f7cadc68066b761ade8e49edccf3ac016feb4b3157e519bec8e058` |
