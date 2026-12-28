# F2 · Exception and stack-guard entry

## Approved control

Stage 3 starts from the approved synchronization Core, SHA-256 `5de50994af613fd73b0b0f9df3dbd723ed0d147793b11cb4645c8e1138f136ff`. The first experiments keep Odin as the thread owner and use the existing signal dispatcher. Signal-dispatch migration and acceptance stay pending within Stage 3. The original F2-008 report and the matching signal-control signature are required comparison inputs. The reports establish a common observed failure signature. The cause remains open. [Approved synchronization image](F2-joint-thread-migration.md#approved-synchronization-image) · [Fault signature](F2-joint-thread-migration.md#guard-fault-signature) · [F2-008](../incidencias.md#f2-008--intermittent-guard-page-exception-in-the-smp-control)

The hybrid image remains the regression control for external JNI threads. Use native Windows OpenJDK 6 to define the intended behavior of JNI guard removal. [Windows reference for JNI guard removal](#windows-reference-for-jni-guard-removal)

## Entry and protection contracts

IBM CP1 and Toolkit `BSEXCPT.H` specify registration on the owning thread with the record on its stack. The last registered handler runs first. The handler must distinguish ordinary dispatch from unwind and verify available context and fault parameters before acting. A handler must pass a fault outside its responsibility to the next handler. Verify removal and restoration of the previous chain before returning from the owning frame. The F1 probe already demonstrated nested registration, removal, separate chains per thread and guard rearming for a native data page. [IBM CP1 registration](https://www.edm2.com/index.php/DosSetExceptionHandler) · [IBM CP1 removal](https://www.edm2.com/index.php/DosUnsetExceptionHandler) · [F1 evidence](F1-excepciones.md#repetición-completa)

| Path | Evidence needed before switching it |
|---|---|
| HotSpot-created workers | Find the handler scope around the existing Odin worker trampoline and verify the actual chain with kLIBC and Odin. Keep the proposed native registration live for every call it protects. Verify its cleanup and fault routing with a registered outer control. |
| Primordial and externally attached threads | Trace launcher invocation and each JNI native-to-Java entry. A registration local to an attach call expires when that call returns. Validate a frame whose lifetime covers execution and unwinding on each supported path. |
| Java stack guards | Treat guard protection and dispatch as a pair. Record stack bounds, red/yellow zones and the access that reaches each zone. Demonstrate recovery and a second overflow after rearming on the same worker. Exercise fatal red-zone reporting in an isolated, supervised process before accepting the candidate. |
| Interpreter, safepoints and fast JNI | Inventory the existing filter consumers and test each applicable fault and continuation separately. Identify the handler that actually handled each case. Include fault chaining, the safepoint polling page where applicable, and fast JNI field recovery. |
| Signal dispatcher | Retain the existing implementation during the first candidates. After the exception and guard evidence supplies a usable control, compare delivery, count preservation, wait races and shutdown with the native candidate. |

The existing protection paths use Win32 guard APIs and exception filters. They include the worker filter, fast JNI wrapper, startup exception registration and polling-page protection. The JVM's Java-thread code manages guard state, guard rearming and resource lifetime. The first coexistence probe uses private, explicitly allocated data pages to verify chain routing and continuation inside JNI. Separate Java overflows exercise the existing stack recovery on that same worker. [HotSpot filters and protection](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Java-thread guard state](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp) · [JNI probe](../../test/f2/guard-contract.c) · [Java harness](../../test/f2/GuardContract.java)

## Initial execution on ArcaOS

The isolated JVM run on ArcaOS 4.50 revision 14.103 used `-client -Xint -Xms8m -Xmx64m -Xss256k -XX:+UseSerialGC` and a 25-second external watchdog. The probe DLL was built with GCC 4.5.2 at `-O2` using the F0 OS/2 toolchain. The approved JVM hash matched before and after execution. The F0 kLIBC and Odin runtime and existing dispatcher remained in the test configuration.

Both native registration frames were stack-resident. Each probe checked two faults on the inner frame's rearmed data page, passage of one fault on the other page through the inner frame to the outer handler, and another outer-handler fault after the inner frame was removed. It verified the write access type, fault address and availability of the control context. Each store completed and the prior exception chain was restored. The primordial thread and a Java worker passed. The worker recovered from two Java stack overflows in succession and repeated the native probe after each. All four probe calls and the Java process completed successfully. This validates the first coexistence control. The recorded F2-008 fault involves the guard at a thread stack boundary and still has a separate acceptance requirement.

| Artifact | SHA-256 |
|---|---|
| Initial JNI probe DLL | `356b7ae3e40259d0fead49caeef1624fb958abda18d6663e0c6e1386ce672194` |
| Java harness class | `3c73927fb34c0140e50a0c47b27af3cdd83019405fc02cb53cb515d1817eccca` |
| Baseline log | `36536c85fa4f3a6e3360ed311c1ac8ab805ca796b79aabe28c9116af87f9a074` |

## Native yellow-zone candidate

The first coordinated increment covers HotSpot-created Java threads that enter through the existing structured-exception wrapper. A stack-resident DOS exception record lasts for the worker's run method, inside that wrapper. A native TLS slot records the active scope, and the JVM resolves the current Java thread through its existing TLS. The Windows x86 Java-call wrapper also installs a native record inside its own SEH frame for an active worker. Each record is removed before its enclosing call returns. On normal worker return, the active scope marker is cleared.

The candidate arms and rearms that worker's yellow pages with `DosSetMem(PAG_READ | PAG_WRITE | PAG_GUARD)` and disables the range with `DosSetMem(PAG_READ | PAG_WRITE)`. Initial commitment and final release retain the existing stack owner. The red zone, primordial thread, and externally attached threads retain their hybrid guard and handler paths in this increment. Other exception classes, the JNI field-access filter, and the signal dispatcher retain their existing delivery paths.

The native handler recognizes an ordinary, continuable read or write guard exception only when its fault address lies in the current thread's enabled yellow zone. It needs a saved control context. For a Java interpreter fault, it disables the yellow range, records the original PC in the Java thread and replaces only the saved EIP with HotSpot's existing stack-overflow continuation. For an owned guard hit outside Java execution, it disables the yellow range and resumes at the original instruction with the original context. Reports outside this contract continue through the existing exception chain. [Candidate implementation](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Interpreter stack check](../../openjdk/hotspot/src/cpu/x86/vm/templateInterpreter_x86_32.cpp)

The first routing run found that the existing hybrid filter could claim a foreign data-page guard. Its isolated crash report identifies `GUARDCTR+0x126` on the JNI worker, with the fault address above that worker's stack. The candidate's hybrid filter continues the search for such an off-stack guard on an active worker, and the nested native record lets the native handler see interpreter exceptions before the Java-call SEH frame. The F2-008 reports remain separate because their fault address was at the stack's lower bound and their faulting instruction was in `KERNEL32`.

### Observed exception routing

The temporary trace build ran the production dispatch routine. It recorded observations in the worker's stack scope and printed after the exception handling finished. A lower observer in a separate stack frame handled the controlled JNI fixture's foreign exceptions. Neither the extra observer nor the tracing code is present in the normal candidate.

| Fault | Observed recipient and resolution | Saved context |
|---|---|---|
| First and second yellow-zone hits on the same Java worker | The native HotSpot handler consumed both, disabled the yellow range and used the interpreter's stack-overflow continuation. The second hit demonstrates that the recovered worker rearmed the guard. The Java harness caught both `StackOverflowError` instances and completed native calls after each. | In both records, only EIP changed. The trace compared every other byte of the saved OS/2 context at the handler boundary. |
| Test customer exception | HotSpot continued the search. The lower observer recognized the fixture's exception and continued execution. | The saved context received by the observer matched the context first seen by HotSpot. |
| Guard on the fixture's private data page outside the Java stack | HotSpot and the hybrid filter let it pass. The lower observer recognized the page handed to it by the customer exception and continued the original store. | The lower observer again verified the unchanged saved context. |

The test observed additional guard notifications while the Java worker ran. Its exact ownership assertions cover the two recovered yellow faults and the two deliberately forwarded reports. Red-zone reporting, primordial and borrowed-thread native ownership, other native fault paths and signal-dispatch migration remain Stage 3 acceptance work.

### Candidate and accumulated regression

The approved synchronization image passed the hybrid comparison with the same scoped JNI guard and two-overflow workload. The normal native candidate passed that workload again after integration. It also passed the accumulated Core regression on physical ArcaOS, including SMP, stack recovery, interruption, both Parker cases, heap commitment, Parallel GC, CMS and the existing F2 process wait. LX load/unload, historical JNI invocation, and all eight primitive field calls passed with fast accessors enabled and disabled. The test used an isolated JRE carrying the candidate's verified hash.

LX inspection preserved the 253 export name and ordinal pairs and the import module list. The fixup inventory identifies three additional direct `DosSetMem` sites and two each for `DosSetExceptionHandler` and `DosUnsetExceptionHandler`, at IBM Toolkit ordinals 305, 354 and 355. The existing hybrid support remains active for the paths outside this increment. The isolated build tree was restored from the normal source after tracing and reproduced the exact normal candidate binary.

| Artifact | SHA-256 |
|---|---|
| Normal candidate | `c3cd22e89a6459377ef126231899c4b7b9a63fdacc190cdb8504e78a552d55e9` |
| Temporary trace build | `541568a22a036c11e78345d7913db017e7e7268ba927fbee71e07a346b4cea2c` |
| Trace and context verification log | `76c0c607129f3301d714b00d08598b8ffe547c54d039f013869d5975530a4b23` |
| Normal candidate consecutive overflow log | `36536c85fa4f3a6e3360ed311c1ac8ab805ca796b79aabe28c9116af87f9a074` |
| Accumulated console regression | `86043e74b25f77e2ee23ad603be547dcffb40194c494cfc709a5cf0e18fb5332` |
| LX fixup audit and LX/JNI regression | `949cacd7b344dfeab2263fb164fba623cf07ff3ea3ed0aa70ee6b73c714c272c`, `53e8b4967273d2c9b43cd5ea5a154d6166085839ded8f47f9aeed82c402fd1c0` |
| Fast and slow JNI fields | `ff168509921c30c8b348e50b163f8b53214746eb175fef66721ea7512f15caf7`, `aec5612839d1f5340aab309acdddf789afce284bc763ca42a081f9a1d8f72ea3` |
| Initial foreign-guard failure report | `25abd94a45d2e9d315c0c32b7f2ab7c05599933b784b3bb1a495befcf156e471` |

## Red-zone fixture verification

The first red-zone fixture queried `tib_pstacklimit` and stopped before the store when it found no guard. The revised fixture obtains the lower reservation address from Odin's `VirtualQuery(...).AllocationBase`, the same value used by `os::current_stack_size()`. `VirtualQuery` is a temporary fixture dependency. Validate a native reservation-bound query against the existing HotSpot bounds and the protection at each reported edge for a HotSpot worker, the primordial thread and an externally attached thread before replacing it. Before writing, the fixture uses IBM CP1's `DosQueryMem` to require a full committed, writable guard page at that address. Build the JNI fixture with the Odin SDK headers, `-D__WIN32OS2__` and the Odin `kernel32.lib` import library. [Fixture](../../test/f2/guard-contract.c) · [HotSpot stack bounds](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [IBM CP1 memory query](https://www.edm2.com/os2api/Dos/DosQueryMem.html)

The revised fixture ran in an isolated JRE on ArcaOS 4.50 revision 14.103 with GCC 4.5.2 and the same interpreter options and watchdog as the initial execution. The normal run recovered twice on one worker and exited with status 0. The red run wrote at `0x03330000`, the lower stack address in the JVM error report, and exited with status 1 after reporting native red-zone exhaustion and `EXCEPTION_GUARD_PAGE`. The read-only control reported `EXCEPTION_ACCESS_VIOLATION` and the watchdog returned 139.

| Artifact | SHA-256 |
|---|---|
| Initial red fixture console | `c479694b262d412882fd2dfe2c79038a5cc943671a977052dde69f837f0ebe94` |
| JVM candidate | `4a45ea24aff6f51faf7a666a5f344ee2419f0ee37893a7167007f4023b0643a7` |
| Revised JNI fixture | `5473756a49c5008b6738d107b8dafdbf6eff38a6b56aebbc857bc9c696771131` |
| Revised normal console | `36536c85fa4f3a6e3360ed311c1ac8ab805ca796b79aabe28c9116af87f9a074` |
| Red-zone fatal report | `a2927d793d2c11d426148f7a64b73d434ec15e114facb0dacc53b9edcc194d3f` |
| Read-only control fatal report | `e6ce69a73fddfe9643b07a7f057d5e5d4c0e2ae0ed2fd09d0c06734756349f76` |

### Direct and supervised process termination

The same JVM and fixture hashes were verified before the comparison on physical ArcaOS 4.50 revision 14.103. An observer built with GCC 4.5.2 called `DosExecPgm(EXEC_SYNC)` with the same JVM options and recorded the API return, `RESULTCODES.codeTerminate` and `RESULTCODES.codeResult`. Each fault ran once with `java.exe` as the immediate child and once with `timeout.exe 25` as the immediate child. The expiration control used `timeout.exe 1` with `sleep.exe 4`. IBM CP2, *RESULTCODES*, defines `0` as `TC_EXIT` and `4` as `TC_EXCEPTION` for a 32-bit child. [IBM CP1 process execution](https://www.edm2.com/index.php/DosExecPgm)

| Workload | Immediate child | API return | Termination | Result | Console SHA-256 |
|---|---|---:|---:|---:|---|
| Red-zone write | `java.exe` | 0 | 0 | 1 | `92e34b6243b8824b4161deeecbe7f7d70d7a8c2976d0bed8caf82a78689499a9` |
| Red-zone write | `timeout.exe` | 0 | 0 | 1 | `ce14287c5caa07729ffbe0b5ac785314f81ffadac58e3bf52f480eed473e6bf0` |
| Read-only page write | `java.exe` | 0 | 4 | 0 | `1ee253246218acc14a4a7603397befb9322c3030e9a280248b593022cafc5efd` |
| Read-only page write | `timeout.exe` | 0 | 0 | 139 | `d8f2e729227ef76cd6da95a6cba0ac8af9d7c10179af90bc0df72af27bb1bee7` |
| Deadline control | `timeout.exe` | 0 | 0 | 124 | `7b3ffba8b37da6c3df357dd8db511ca732832ef454b47948e62437ba278ffad6` |

Both red-zone runs printed the diagnostic unique to the native HotSpot red-zone path. The fatal report contains `EXCEPTION_GUARD_PAGE` and the write address at the recorded lower stack bound. `os2_stack_guard_exception` admitted the guard report and called `os2_report_red_zone`, which invoked `VMError::report_and_die()`. The observed `TC_EXIT` result of 1 matches the platform's `os::abort()` path. [Native guard handler and platform abort](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Fatal reporting](../../openjdk/hotspot/src/share/vm/utilities/vmError.cpp)

The read-only write raised `EXCEPTION_ACCESS_VIOLATION` outside the worker stack and produced a HotSpot report. The native stack-guard handler passes this exception class through. OS/2 recorded the direct JVM termination as `TC_EXCEPTION`. The watchdog reported that the monitored process dumped core and returned 139. The deadline control returned 124. The original expectation of 1 applies to the red-zone run. Validate the read-only control using the exception report and the status appropriate to the launch method.

### Primordial and attached entry audit

The OS/2 launcher calls `JavaMain` on OS/2 thread 1. `JNI_CreateJavaVM` calls `Threads::create_vm`, which records the creating thread's bounds and creates its guard pages before returning to the invocation caller. An application embedding the JVM controls the lifetime of that caller frame. [Launcher](../../openjdk/jdk/src/share/bin/java.c) · [VM creation](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp) · [JNI invocation](../../openjdk/hotspot/src/share/vm/prims/jni.cpp)

`AttachCurrentThread` and `AttachCurrentThreadAsDaemon` use the same attach routine. It records the caller's stack bounds and creates guard pages before initializing the Java thread object, which can call into Java. The caller may then enter Java repeatedly before `DetachCurrentThread` runs stack guard cleanup. The attach frame expires on return. `JavaCalls::call` supplies a shared registration scope through `os_exception_wrapper` for each Java execution. The current native record inside that wrapper requires the HotSpot worker's active TLS marker. Extending coverage requires verifying registration during VM creation and attach, later JNI calls after the invocation entry has returned, and chain restoration on return and detach. The existing TLS fixture exercises repeated attach, Java calls and detach on a borrowed thread and provides a starting control for the guard checks. [Java call entry](../../openjdk/hotspot/src/share/vm/runtime/javaCalls.cpp) · [Exception wrapper](../../openjdk/hotspot/src/os_cpu/windows_x86/vm/os_windows_x86.cpp) · [JNI TLS fixture](../../test/f2/thread-local-storage.c)

### Lower stack page after detach

On December 22, 2026, the red-zone candidate and the approved hybrid control each ran the same `GuardContract bounds` test twice on physical ArcaOS 4.50 revision 14.103. The runs used the interpreter options and watchdog above. The isolated JRE, Odin runtime, test DLL and Java class were shared across all four runs. Only `jvm.dll` was swapped, and its hash was checked before and after each pair.

In every run, the same external thread queried the same lower page before attach, after attach, and after a successful `DetachCurrentThread` while the thread was still running. The values were `0x10003`, `0x1001b`, and `0x1001b`. The guard mark appeared on attach and stayed set after detach in both versions. All four runs exited with status 0. The test checked the reported stack bounds and recorded the page flags. [Test fixture](../../test/f2/guard-contract.c) · [IBM CP1 page flags](https://www.edm2.com/os2api/Dos/DosQueryMem.html)

| Console log | SHA-256 |
|---|---|
| Candidate 1 | `9963193627cc8d70ec4a7b1eb56ff3babd9cb34a3554735f801ee4ccbc590e01` |
| Candidate 2 | `1e1c3d9ec632dd7d057d749dd1a6957214918434b91f87745abf216ff17faf4c` |
| Hybrid 1 | `5c7625f5368cd4ccaa3f57bff35121be31d21f9884a2a500f38ae832692be235` |
| Hybrid 2 | `0cc44ed67b1f4146355ecb9eaec13cddd4df9c95f077e4eb1c1ceed88c40c62d` |

### External stack guard ownership

HotSpot requests the changes during `attach_current_thread`. `JavaThread::create_stack_guard_pages` takes the bottom of the borrowed stack and uses `StackRedPages + StackYellowPages` to size the range. In both builds, this external thread takes the hybrid path. HotSpot requests commitment through Odin's `VirtualAlloc(MEM_COMMIT)` and requests the guard marks through Odin's `VirtualProtect(PAGE_READWRITE | PAGE_GUARD)`. Odin 0.8.9 translates the latter to `PAG_READ | PAG_WRITE | PAG_GUARD` and calls OS/2 `DosSetMem` through `OSLibDosSetMem`. HotSpot requests marks on this range for Java execution. The stack itself remains the external thread's stack. [JNI attach](../../openjdk/hotspot/src/share/vm/prims/jni.cpp) · [HotSpot zone creation](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp) · [OS/2 backend](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Odin 0.8.9 source provenance](../baseline/F0/entorno.md#preparación-aislada-en-arcaos)

The detach path calls HotSpot's stack cleanup, which requests `VirtualFree(MEM_DECOMMIT)` through Odin. The Odin source and the matching F0 `KERNEL32.DLL` show that this call returns success without changing pages when its address falls inside the current thread's stack range. The source attributes the rule to preserving stack storage used by the VAC runtime at thread exit. This return path accounts for the attributes observed after detach. The page probe records the before and after states at the JNI boundary. [HotSpot cleanup](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp) · [Odin call in HotSpot](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

The expanded comparison used `GuardContract lifecycle <red> <yellow>` on physical ArcaOS 4.50 revision 14.103. It used the same JRE and watchdog with the two explicit JVM settings `-XX:StackRedPages=1 -XX:StackYellowPages=2` and `-XX:StackRedPages=2 -XX:StackYellowPages=3`. In each process, one external thread created by Odin ran three regular attach/detach cycles. At each step the test queried each red and yellow page and the next page using `DosQueryMem` and `VirtualQuery`. `GetEnv` returned the attached JNI environment during attach and confirmed the detached state before attach and after detach. After each detach the same thread completed bounded native stack work and the test queried the pages again. The original `bounds` mode also passed on both images. [C fixture](../../test/f2/guard-contract.c) · [Java harness](../../test/f2/GuardContract.java)

| JVM settings | Red page offsets | Yellow page offsets | Next page offset |
|---|---|---|---|
| 1 red, 2 yellow | 0 | 1, 2 | 3 |
| 2 red, 3 yellow | 0, 1 | 2, 3, 4 | 5 |

Offsets are in 4 KiB pages from the bottom of the stack. In each process, all observed pages started reserved, with base flags `0x10003` and other page flags `0x3`. On first attach, exactly the configured red and yellow pages became committed and marked as guards. The base flags became `0x1001b`, and the other pages in the zones became `0x1b`. Odin reported `MEM_COMMIT` and `PAGE_READWRITE | PAGE_GUARD` for the same pages. The adjacent page stayed reserved throughout. Both zones kept their marks after the first detach, after native work and throughout cycles two and three. The hybrid control and candidate matched in both configurations. [IBM CP1 page flags](https://www.edm2.com/os2api/Dos/DosQueryMem.html)

This is preexisting behavior in the hybrid control. The test establishes that HotSpot requested the marks on these initially unmarked pages. It observed ordinary native stack use after detach and left the pages untouched. Final acceptance for external threads requires evidence that the OS/2 restore path removes the changes it owns and preserves marks present before attach. [Lifecycle acceptance](../especificaciones/F2-native-thread-lifecycle.md#incremental-validation-and-acceptance)

| Artifact | SHA-256 |
|---|---|
| JNI fixture DLL | `a1605ffca28b1350f0c3e478a73959afa3426e0366230e5a82c00ba1c399a442` |
| Java harness class | `0e8f05d961360fa82a62f87a2838b8f3d35232f28ca8909f8f51a33c8baab085` |
| Console logs with 1 red and 2 yellow pages, identical on both JVMs | `6130aca1709924f3c8d5957b76a1e67c12eaccc314bf1762b77e5070c609c68f` |
| Console logs with 2 red and 3 yellow pages, identical on both JVMs | `8386ee132b03402eb357b3daf49891a08010da65d6a144a14f38073ab35b9453` |
| Odin `KERNEL32.DLL` | `cdfb8219bd0e716c44dc724cf63c856e971b9c5b299a3beeb8a11339efaea80c` |
| Odin `src/kernel32/virtual.cpp` | `25a893fdedf9226f081c070607a1e7a1fc14ec2299898c2f0262f3a2cd6e9319` |
| Odin `src/kernel32/oslibmem.cpp` | `ad3f4234c6e2167a1c436cec309c047ae95e76db5d60242c29b037feea4c9ebc` |

### Windows reference for JNI guard removal

Use native Windows OpenJDK 6 as the semantic reference for JNI stack guard removal. Retain the ArcaOS hybrid image as the regression control and record its retained marks as existing behavior. The native Windows backend calls `VirtualFree(MEM_DECOMMIT)` from `remove_stack_guard_pages`. Windows documents a successful call as returning the specified pages to the reserved state while retaining the address range. Odin 0.8.9 deliberately returns success for decommit requests on the current thread's stack without doing that work. Its source cites stack storage used by the VAC runtime. The intended Windows state transition is supported by source and API documentation. A native Windows JVM run is pending because no Windows test machine is available. [OpenJDK 6 Windows implementation](https://raw.githubusercontent.com/openjdk/jdk6/master/hotspot/src/os/windows/vm/os_windows.cpp) · [Microsoft VirtualFree](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree) · [Windows stack lifecycle](https://learn.microsoft.com/en-us/windows/win32/procthread/thread-stack-size)

The Windows DLL fixture uses the same Java lifecycle mode, one external thread and three JNI attach/detach cycles. It logs a separate `VirtualQuery` reading for each page in both zones and for the following page. It also reports committed guard ranges above those pages to track the system's stack-growth guard independently. It records the detached state and ordinary native stack use on the same thread. Use a Windows x86 build of OpenJDK 6 when available. Record the exact JDK and Windows versions, `java -version`, process exit status and binary hashes. Compare commitment as well as the guard mark. The reference case starts with reserved pages in the JVM's zones. The expected sequence is reserved, committed with `PAGE_GUARD`, and reserved again. The native run must establish the actual sequence and check the system guard and native progress. [Windows fixture](../../test/f2/guard-contract-windows.c) · [Shared Java harness](../../test/f2/GuardContract.java) · [Microsoft VirtualQuery](https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery)

From an x86 Visual Studio developer prompt at the repository root, build the DLL and the Java 6 class in an isolated directory. Give each JVM invocation the same 25-second watchdog used for the ArcaOS comparison. The compiler and JVM must use the same architecture. The Oracle Java SE 6 Reference Implementation provides a Windows i586 distribution. [Java SE 6 Reference Implementation](https://www.oracle.com/java/technologies/javase-6ri-downloads.html)

```bat
set "OPENJDK_SOURCE=%CD%"
mkdir "%TEMP%\openjdk6-jni-guard"
cd /d "%TEMP%\openjdk6-jni-guard"
cl /nologo /W4 /LD /I"%JAVA_HOME%\include" /I"%JAVA_HOME%\include\win32" "%OPENJDK_SOURCE%\test\f2\guard-contract-windows.c" /link /OUT:guardctr.dll /EXPORT:Java_GuardContract_attachedStackLifecycle=_Java_GuardContract_attachedStackLifecycle@16
"%JAVA_HOME%\bin\javac.exe" -d . "%OPENJDK_SOURCE%\test\f2\GuardContract.java"
"%JAVA_HOME%\bin\java.exe" -Xint -Xms8m -Xmx64m -Xss256k -XX:+UseSerialGC -XX:StackRedPages=1 -XX:StackYellowPages=2 -cp . GuardContract "%CD%\guardctr.dll" lifecycle 1 2
"%JAVA_HOME%\bin\java.exe" -Xint -Xms8m -Xmx64m -Xss256k -XX:+UseSerialGC -XX:StackRedPages=2 -XX:StackYellowPages=3 -cp . GuardContract "%CD%\guardctr.dll" lifecycle 2 3
```

The macOS cross-build check used Zig 0.13.0, target `x86-windows-gnu`, and the repository's JNI headers with the Windows `__int64` spelling supplied at compile time. The resulting PE32 DLL exports the plain JNI name via the Windows GNU linker definition and retains the x86 calling convention. This check covers compilation and the export table. [Windows GNU export definition](../../test/f2/guard-contract-windows.def)

### Proposed OS/2 restore operation

Linux removes HotSpot's guard mapping with `munmap` for the growable initial stack so that stack growth can continue. Its usual worker path uncommits the guard range. Solaris allocates and uncommits guard pages for the initial thread. For other threads, it simply restores read/write protection over the guard range. These paths distinguish pages established by HotSpot from an existing stack mapping. OS/2 keeps the borrowed stack reservation and uses native page state to choose between decommit and restoring access. [Linux backend](../../openjdk/hotspot/src/os/linux/vm/os_linux.cpp) · [Solaris guard allocation rule](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.inline.hpp) · [Solaris backend](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp)

The OS/2 equivalent should undo the commitment and protection changes attributable to HotSpot on that attachment. IBM CP1 documents the system's own moving guard on sparse stacks. It also distinguishes changing protection on committed pages from committing or decommitting storage with `DosSetMem`. The meaning of a set `PAG_GUARD` flag alone is insufficient to identify its owner. Confirm the stack reservation and the system's growth boundary for each supported stack creator before enabling a native restore path. [IBM CP1 DosCreateThread](https://www.edm2.com/os2api/Dos/DosCreateThread.html) · [IBM CP1 DosQueryMem](https://www.edm2.com/os2api/Dos/DosQueryMem.html) · [IBM CP1 DosSetMem](https://www.edm2.com/os2api/Dos/DosSetMem.html)

| Page state before attach | After successful detach |
|---|---|
| Reserved page that HotSpot committed and guarded | Decommit with `DosSetMem(PAG_DECOMMIT)` while the page is still attributable to HotSpot and remains outside the live stack and system growth boundary. Verify that the page is reserved within the same stack object. |
| Committed unguarded page that HotSpot marked | Restore its original access flags without changing commitment or contents. |
| Existing guard, system growth page, or page with uncertain ownership | Preserve it. If a required Java guard would overlap it, reject that attach path before changing any pages until there is a verified way to keep both contracts. |

Record the original state, successful changes and current guard state per page on the owning thread's attachment, before the JVM publishes it. Treat an original state that cannot be restored through verified APIs as an ownership conflict during this setup. Yellow-zone disable and rearm must update that record. At detach, recheck the stack object and growth boundary and restore only recorded changes whose ownership is still established. Exclude pages taken over by native growth or changed by another owner. Run cleanup on the same live thread after its last Java execution and before retiring the attachment record. Verify each result by querying that page again. Use the same tracked restore operation to roll back completed mutations after a partially failed attach. Report a failed restore with the page address, expected state, observed state and API result. Treat incomplete restoration as a failed acceptance case even if JNI detached logically. Keep this operation local to external JNI stacks during the first increment.

Validate the transition on sparse and fully committed OS/2 stacks. Include an original guard, a previously committed page with known contents, already reserved pages, ordinary native execution after detach, native growth with its own moving guard, repeated attach/detach, and normal thread exit. Exercise attach rollback and restoration failure separately. Check the argument behind Odin's VAC workaround using the actual supported thread creators and runtimes, including exit, before allowing decommit when a runtime may own the page. The Windows run remains a separate comparison. The OpenJDK sources and documented Windows API establish the reference for this OS/2 increment. [External thread acceptance](../especificaciones/F2-native-thread-lifecycle.md#incremental-validation-and-acceptance)

### OS/2 JNI guard restore candidate

The Core candidate uses one restoration action for the entire range. A reserved range requires a reserved page above it between the HotSpot zones and the native growth area. A previously committed range requires uninterrupted read/write pages without guards from the lower bound through the current stack pointer. A mixed range, an existing guard or a range whose boundaries cannot be established cause attach to return `JNI_ERR` before changing pages. The candidate saves its restoration action on the attached Java thread and sets the red and yellow marks together with a native `DosSetMem` call. IBM CP1 specifies that a failed call leaves the affected pages unchanged.

At detach, the same thread checks the stack boundary again and verifies the red and yellow flags against HotSpot's guard state. It decommits its previously reserved pages or restores read/write on the previously committed range and queries the result. If the stack or marks have changed unexpectedly, cleanup reports the condition and leaves the range alone. This is a narrow initial implementation for two uniform layouts. It applies to external OS/2 Core JNI attach and to cleanup after a later failed attach. The first build exposed the launcher's reattachment of the VM-creating thread inside `DestroyJavaVM`. The candidate identifies that thread through its existing native TLS slot and retains its guard lifecycle across that reattachment. HotSpot-created workers use their existing path. [OS/2 backend](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Java thread cleanup](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp) · [JNI entry](../../openjdk/hotspot/src/share/vm/prims/jni.cpp) · [Launcher shutdown](../../openjdk/jdk/src/share/bin/java.c)

The extended OS/2 fixture adds Odin's `libwrap.lib` to the existing `kernel32.lib` link for its native-thread calls. It uses the IBM Toolkit `STACK_COMMITTED` flag for the native committed-stack case and the existing Odin context bridge before calling JNI. [Fixture](../../test/f2/guard-contract.c) · [Odin bridge evidence](F2-native-thread-probes.md)

On physical ArcaOS 4.50 revision 14.103, three consecutive cycles on the same borrowed thread passed with one red and two yellow pages, and three more with two red and three yellow pages. In each cycle the JVM marked exactly the requested pages, returned them to their original reserved state at detach and left the next page reserved. The system guard above the JVM zones retained its address and flags during each detach. The fixture also observed the system guard move as the stack grew during attach and subsequent native work. Native work after each detach completed on the same thread.

Two attempts to attach to a stack with a fixture-owned guard in the yellow range returned `JNI_ERR`. A `DosCreateThread(STACK_COMMITTED)` stack already had a system guard on the lowest page on this host. Both attempts on that stack also returned `JNI_ERR`. The fixtures confirmed the detached JNI state, preserved page attributes and subsequent native execution in both cases. The positive restoration path for a committed range without a preexisting guard remains unmeasured. The launcher's shutdown hook ran, the stack bounds still matched Odin, and the Java worker recovered from two successive stack overflows. The existing JNI/TLS agent also passed its eight attach/detach cycles on each of four external threads, including its Java calls.

| Final candidate evidence | SHA-256 |
|---|---|
| HotSpot Core `jvm.dll` | `be5bc1c65ff4b394815e21d21719e50f3e838d305a769c99ea53129618d15b3b` |
| JNI fixture DLL | `92e6eb68431596b4522cbe691fede7312fa6fc2942a13e4e7abf76baddadd957` |
| One red and two yellow pages | `99f387e6cf81528309ab892d3129c1baeae6bd84a44c0ac636419975fb4d31e7` |
| Two red and three yellow pages | `a09eda23efea8ecf23230c2237f45303193089bba72f779827b727f6bd797499` |
| Committed stack system guard | `8c76f9a47b5483f0ed8b574ff0d707d6104e870a91f058d9ebe9ada6c9450c0d` |
| Existing guard in the yellow range | `544289c4d8e8aceb619f6657a5af6590fbdead171c98ed35c143ce77f3afd08f` |
| Launcher shutdown | `112cc21cf2203959f2ad4621ddc5476b8369ccb3fd881d3d639a13cb1522c918` |
| Existing JNI/TLS regression | `5d37a5fb45717c8091e5c770b9c34e2b89b7fe9b166b0a317973513d9e3dfbeb` |
| LX comparison, 253 export pairs and the same import modules as the hybrid control | `5693078fbb6764354f7340286696af0657604328a9349079c710f5af59ee0630` |

F2-008 is tracked independently. Its two recorded PCs resolve to a stack-bound read in Odin's guard exception handler on HotSpot-created Java workers. That evidence does not establish a JNI detach dependency. [F2-008 instruction comparison](F2-joint-thread-migration.md#f2-008-instruction-and-thread-lifecycle)

### JNI guard restore acceptance

The JNI guard increment is accepted on ArcaOS 4.50 revision 14.103. On a precommitted DOS stack, HotSpot starts its zones one page above the existing system guard. The guard kept its original attributes, the committed JVM pages returned to read/write, and a byte written to an originally committed page survived all three cycles. A preexisting guard elsewhere in the proposed zones still causes attach to reject the layout before changing it.

The failure matrix passed on the same JVM image. A destroyed Java thread group caused two failures during Java thread creation, after native setup. Both returned `JNI_ERR`, restored the original page attributes and left JNI detached. The same thread then completed three successful cycles. A separate fixture marked the reserved separator after attach. Detach detected the changed boundary, logged it and preserved the pages. The thread continued executing natively. Both sparse configurations, overlap rejection, repeated Java overflow, launcher shutdown and the existing JNI/TLS suite also passed. [Fixture](../../test/f2/guard-contract.c) · [Java harness](../../test/f2/GuardContract.java)

| Accepted image and remaining validation logs | SHA-256 |
|---|---|
| OS/2 Core JVM | `4728724eaeac3ca9dfeb651f7114f0a5cca0fa629324dadb02bfc9814b52ad28` |
| Committed stack restore | `ed43b805d521a8dd9cd2c444a284bafd12cbbf97ef3c28af6fbc494c2b2f04c0` |
| Failed attach rollback | `8b7b595af202188cf8ec6fa1c0cfdae131bc1f60b75b0f92d3829db16c5d59d4` |
| Changed boundary | `805617098ca8409dd9dc50d40a972d3b27f72bbfec1ed2f9b0884439214a7b29` |

### Stage 3 primordial entry and signal dispatch

The primordial candidate applies the recorded native page ownership check at VM creation. A successful installation activates native guard handling inside the existing Java-call exception wrapper. That wrapper registers an OS/2 exception record on the owning stack, then restores the previous route as the call returns. The VM-creating thread retains its identity through detach and the reattachment inside `DestroyJavaVM`. Keep the existing compatibility entry for primordial layouts whose page ownership cannot be established. [VM creation and cleanup](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp) · [OS/2 stack and exception handling](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Java-call wrapper](../../openjdk/hotspot/src/os_cpu/windows_x86/vm/os_windows_x86.cpp)

The OS/2 signal dispatcher keeps HotSpot's atomic count for each signal and uses a private DOS event to prompt the single waiter. The dispatcher resets the event before scanning the counters. A post before reset remains represented by its counter. A post after the scan wakes the wait. An interrupted wait repeats the scan, and the existing suspend-equivalent handling resumes without consuming a signal. The event remains available for process-lifetime handlers. Signal registration, the console control callback, reduced signal usage and the shutdown sentinel retain their existing responsibilities. [Signal dispatcher](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Shared shutdown path](../../openjdk/hotspot/src/share/vm/runtime/os.cpp) · [IBM CP1 event operations](https://www.edm2.com/index.php/DosWaitEventSem)

Windows supplies the reference for the scoped Java-call exception wrapper and the split between signal counters and a wake primitive. Linux supplies the growable-stack cleanup model and the POSIX semaphore counter loop. Solaris supplies the primordial allocation distinction and a wait that retries after interruption. Preserve these implementations for subsequent migrations and compare the hybrid behavior with the interfaces each platform actually provides. [Windows backend](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Linux backend](../../openjdk/hotspot/src/os/linux/vm/os_linux.cpp) · [Solaris backend](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp)

#### ArcaOS comparison

The accepted JNI image and the Stage 3 candidate each passed five process runs on physical ArcaOS 4.50 revision 14.103. The launcher test recovered from two stack overflows on the primordial thread, including with reduced signal usage. The native executable used the OS/2 launcher's x87 configuration before invoking JNI. It ran the same two-overflow workload and recorded the page flags and exception-chain head before VM creation, after Java execution, at detach and after `DestroyJavaVM`. On the accepted JNI image the primordial pages stayed guarded after detach. The Stage 3 candidate returned those pages to their original committed read/write state at detach and after destruction. The native exception-chain head matched at every invocation boundary and the adjacent page retained its original flags. [Native invocation fixture](../../test/f2/primordial-guard.c) · [Shared Java workload](../../test/f2/GuardContract.java)

Both images delivered 12 `INT` and 12 `TERM` notifications in the sequential run. In the three-phase run, counts also matched during concurrent posting from two Java producers and after the dispatcher returned to waiting. The shutdown hooks ran and both processes exited with status 0. This checks local delivery, counting and process shutdown. The shared VM shutdown code posts the exit signal and lets process shutdown proceed without joining the dispatcher. Console ingress and the rest of the Stage 3 exception matrix retain their separate qualification. The LX check preserved all 253 export entries and the seven import modules. F2-008 remains an independent incident. [Signal test](../../test/f2/SignalDispatchContract.java) · [VM shutdown sequence](../../openjdk/hotspot/src/share/vm/runtime/java.cpp)

The same Stage 3 binary passed the sparse and committed external JNI cycles, failed-attach rollback, Java worker overflow recovery, launcher shutdown and the existing JNI/TLS agent. The six regression console logs matched the corresponding accepted JNI runs byte for byte.

| Stage 3 candidate evidence | SHA-256 |
|---|---|
| Core `jvm.dll` | `8bdfedccea4d54a00f92aa6010eac83d9e6e016d854a45fff1368d8673f6a12c` |
| Native invocation on the accepted JNI image | `c8d22d4974ff6b3474c5f58eb932b9427f459e1fe92c6221ee8065910fee8dc0` |
| Native invocation on the candidate | `83669c5a94f222f3edf05e153b828150282651fd564121bde1377fa2ac6130f2` |
| Primordial launcher recovery | `03947e24c125bdf4c94b206652ed87f1068bf1f9d0b0b589ecbda8acd2ba2101` |
| Three-phase signal dispatch | `96b34d5695892542003ab55019582a1611bccaaf0f5e42a49b6d88cf4cfb3cd3` |
| Process status for both images | `27526d1f627e620fb0b13132878c198323c93d3e287847b1123c97e45c8492d0` |
| JNI and shutdown regression process status on the Stage 3 candidate | `b67290b640553889b3aa9bc834b1924413ae97384d6fd6f1c29abb18587cb961` |

#### Console ingress and Stage 3 closure

The bounded console fixture launched an owned Java child on physical ArcaOS 4.50 revision 14.103 and targeted its PID with IBM CP1 `DosSendSignalException`. It sent the OS/2 Ctrl+Break and Ctrl+C exceptions after the child registered its Java handler and printed readiness. This exercises the kernel console-exception ingress from a helper process. The Java workload does not raise either signal itself. The hybrid JNI control and the Stage 3 candidate both returned zero for the two sends. Ctrl+Break produced a full Java thread dump with the Attach Listener disabled. Ctrl+C reached the Java `INT` handler once. `DosWaitChild` recorded `TC_EXIT`, result 0, for both JVMs. [Native sender](../../test/f2/console-signal.c) · [Java console case](../../test/f2/SignalDispatchContract.java) · [IBM CP1 signal delivery](https://www.edm2.com/os2api/Dos/DosSendSignalException.html)

Stage 3 is closed for the recorded OS/2 Core coexistence scope. The verified image is SHA-256 `8bdfedccea4d54a00f92aa6010eac83d9e6e016d854a45fff1368d8673f6a12c`. Console callback registration and the compatibility exception and loader paths still use Odin. F2-008 retains its independent diagnosis. [Residual Odin inventory](F2-odin-residual-dependencies.md)

| Console evidence | SHA-256 |
|---|---|
| Accepted JNI control console log | `1400db0db5c2ec054603e3f167c8c670b7804cd143e005ac4129d2689c0aec1d` |
| Stage 3 candidate console log | `ae874aaf9845bc0260ab9b0c769f4f8f5bcab3b0c3ecc6d7f051e09c5f0930f6` |
| Process status and JVM identities | `bffcad9787d1f77f77913b2d5661cd674126791e8f7bfae0e95a5fd811d85cf8` |
