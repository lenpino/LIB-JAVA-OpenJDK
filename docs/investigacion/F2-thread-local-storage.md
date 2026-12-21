# F2 · Native HotSpot thread-local storage

OS/2 x86 Core allocates one DWORD with `DosAllocThreadLocalMemory` for the current HotSpot `Thread*`. The IBM Control Program Programming Reference (CP1) specifies that the address is valid throughout the process and maps to each thread's own zero-initialized storage. The x86 Core key retains the address in its existing 32-bit field. C++ accessors and generated interpreter stubs load the same address. At Java-thread exit and JNI detach, the existing HotSpot lifecycle clears the current thread's slot. The slot itself lives for the VM process. The OS API provides the matching free operation, and HotSpot currently has no caller for process-wide TLS disposal. [F1 TLS evidence](F1-hilos-tls.md) · [Native TLS](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [Interpreter access](../../openjdk/hotspot/src/os_cpu/windows_x86/vm/assembler_windows_x86.cpp)

The hybrid stack guards, exception handlers, and Odin thread entry and exit remain in use. C1 and C2 retain the previous backend. The historical JNI exports and calling convention are preserved.

## JNI accessor regression

The first native TLS build loaded as an LX module but failed during interpreted startup at address `0x22`. The same failure occurred with the legacy generated thread lookup and with Odin's FS-switching wrappers around the OS/2 TLS allocation calls. The JNI trace ended after binding `ClassLoader$NativeLibrary.find`, whose implementation first reads its handle through `GetLongField`. Running the same binary with `-XX:-UseFastJNIAccessors` completed startup.

A standalone probe compiled by GCC 4.5.2 against the GA5 headers emitted plain `ret` for a three-argument `JNICALL` function. OS/2's `_System` ABI leaves argument cleanup to the caller. The existing generated primitive getters used Win32 `ret 12` because the build shares the Windows x86 source selection. The Core change emits plain `ret` for those generated getters, preserving the calling convention used by the wrappers and the slow paths. [Primitive accessor generator](../../openjdk/hotspot/src/cpu/x86/vm/jniFastGetField_x86_32.cpp)

| Diagnostic artifact | SHA-256 |
|---|---|
| First failing candidate DLL | `b9d05ec86bf77df9a464cfb1fe69c59ca174b5a758ba41e7372596fde3839597` |
| First startup fault report | `d734f76105afe39c0be183ee01f31eec3ad646b522a3e8605d4954eaf92ebded` |
| Startup trace with fast getters disabled | `e3f7194baf7ad410dafb276d7f73567852874c70eb5ca3944874ec7efe6c10a5` |
| Compiler assembly for the `JNICALL` probe | `26cca4412118ba06cd7d9668bba7ad9b1d60aaf6edaf252e3b13ed803ceaface` |

## Regression procedure

Use the isolated GA5 JRE to run the same Core matrix on the reservation control and on the TLS candidate. Run the heap, stack, Java thread, Parallel GC, CMS, and historical JNI cases. Build the JVMTI test agent with the GA5 headers and the Odin import library. Load it through `-agentpath` on interpreted startup. It starts four external threads in succession, exercises eight JNI attach and detach cycles per thread, and calls interpreted Java on every attachment. The separate `Baseline smp` case exercises concurrent Java workers. [JNI test agent](../../test/f2/thread-local-storage.c) · [Reservation matrix](F2-virtual-reservation.md)

## Verified results

The final Core product candidate built on physical ArcaOS 14.103 and passed the matrix with fast JNI getters enabled. Both the reservation control and the candidate passed all 32 external-thread attach/detach cycles, the SMP case, three identical Serial heap capacity cycles, stack overflow, Java threads, Parallel GC, and CMS. The LX loading and historical JNI matrix matched the earlier log byte for byte. An earlier concurrent attach experiment returned exit code 139 intermittently in the reservation control. The verified JNI cycles use successive external threads. Java worker concurrency is covered separately by the SMP workload.

The LX table preserved 253 named exports and their ordinals. The candidate imports DOSCALLS #454 and #455 for the TLS pair and omits Odin's four Win32 TLS imports. The imported module list is unchanged.

| Artifact | SHA-256 |
|---|---|
| Final TLS candidate DLL | `ebe2c0260f88c730461f6f20c4a30ad982fe5352c7fc810f4de05e8da2777b79` |
| Build log | `b6f189252e9abc3bac53ab75019158061972bd3b8cee473392e9575387875b0b` |
| Control JNI attach and SMP log | `cdd94af9efa5f01becc50ea2b7454d66cfb5a883ee8a078950d5e757f2a75e7d` |
| Candidate JNI attach and SMP log | `6c61199d737de3a62a774110ffd74d1a27271c551844bad0a1ad8591e72fb63f` |
| Control heap and thread regression | `68529b743f6e6ef8a1be03bd9f2cbba47578e0812cc90afb73515e7d8816307f` |
| Candidate heap and thread regression | `1b033ae9ce3902349fe3458816a3bbe55c3f46fe6039fc89bf9e5ded36387950` |
| Candidate LX and JNI matrix | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |

## Focused JNI calling-convention results

The focused agent passed on ArcaOS 14.103 using the approved Core reference with scheduler yield (DLL SHA-256 `218948150063f18d6114d0cbf71fedffd03e59b8df5eef1fa8ecb9a4b600c195`). The same executable image ran twice with `UseFastJNIAccessors` explicitly enabled and disabled. Both logs record the effective flag value and exit code 0.

Each run performed 4,096 typed calls per primitive getter for the eight JNI instance field types. The values exercised negative signed integers, a high unsigned `jchar`, both halves of a positive `jlong` with its low sign bit set, and exactly representable `jfloat` and `jdouble` values. A stack probe separately forwarded three arguments to each JNI table entry and verified that the callee left them for the caller to remove. The floating-point stack checks consumed the additional x87 return value. This test compares the production JNI entries in the two modes. It does not force a safepoint during a generated speculative load. [Test agent](../../test/f2/jni-fast-fields.c)

Build the agent as a native DLL with GCC 4.5.2, GA5 `include` and `include/os2`, `-std=gnu99 -Wall -Wextra -Werror -O2 -Zomf -Zdll -shared -D__WIN32OS2__`, and the provided module definition. Run the isolated GA5 launcher with `-client -Xint -XX:+PrintFlagsFinal`, `-agentpath:<absolute path to jnifast.dll>`, and `-version`. Use `-XX:+UseFastJNIAccessors` for the first run and `-XX:-UseFastJNIAccessors` for the second. [Module definition](../../test/f2/jni-fast-fields.def)

| Focused evidence | SHA-256 |
|---|---|
| Agent DLL | `3622004c60684f6c69388baa0eb7915fc159791ae12199f85b1601eef550c499` |
| Agent build log | `80e369a256eb6504e82c2c3bf60c6d63c88a4dfb5608aacaf21edaf15cc65bb2` |
| Fast accessors enabled | `ff168509921c30c8b348e50b163f8b53214746eb175fef66721ea7512f15caf7` |
| Fast accessors disabled | `aec5612839d1f5340aab309acdddf789afce284bc763ca42a081f9a1d8f72ea3` |

## Required C1 and C2 ABI checks

The OS/2 Core correction applies only to the Core source selection. Each compiler migration must audit the corresponding generated JNI wrappers, primitive field getters, slow-path transfers, and Java/native adapters against the OS/2 toolchain and the historical JNI headers. The x86 `_System` caller owns argument cleanup. Check the full return width for `jlong` and the floating-point return path for `jfloat` and `jdouble`. Run the focused getter matrix with fast accessors enabled and disabled on each migrated variant. Exercise the generated slow fallback and native calls from compiled Java in addition to interpreted startup. Preserve the compiler assembly, generated stub evidence and results against a working reference. [Mandatory architecture decision](../arquitectura/decisiones.md) · [Generated accessors](../../openjdk/hotspot/src/cpu/x86/vm/jniFastGetField_x86_32.cpp)
