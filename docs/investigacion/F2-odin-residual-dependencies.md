# F2 · Residual Odin dependencies after Stage 3

The closed Stage 3 Core image has SHA-256 `8bdfedccea4d54a00f92aa6010eac83d9e6e016d854a45fff1368d8673f6a12c`. The [ordinal inventory](F2-odin-residual-imports.csv) resolves each remaining direct Odin target against the export tables of the runtime used on physical ArcaOS 4.50 revision 14.103. Counts describe LX fixup sites, including address references, and do not count calls observed at runtime. The comparison uses the accepted JNI guard JVM as its immediate control. The 253 JVM export entries and all seven imported module names match.

| Odin module | Distinct targets | LX fixup sites | Principal responsibilities left in Core |
|---|---:|---:|---|
| `KERNEL32` | 78 | 913 | Compatibility SEH, loader registration, threads and process handles, stack and mapped-memory operations, console control, file and diagnostic services |
| `USER32` | 1 | 1 | `MessageBoxA` |
| `ADVAPI32` | 17 | 34 | Token, SID and file access-control operations |
| `WINMM` | 3 | 8 | Timer period and legacy time paths |

The 99 targets have one primary subsystem and one architectural dependency each in the [ordinal inventory](F2-odin-residual-imports.csv). Shared operations such as `CloseHandle` and `WaitForSingleObject` are assigned to the hybrid object and wait contract. Individual sites may serve more than one subsystem.

| Subsystem | Targets | Fixup sites | Architectural dependency |
|---|---:|---:|---|
| Thread lifecycle | 8 | 17 | Worker ownership and observation |
| Synchronization and handles | 13 | 57 | Hybrid object and wait contract |
| Private memory and stack | 4 | 25 | Stack geometry and page operations |
| Mapped memory | 5 | 10 | Mapped files and performance-data sharing |
| Process and host | 9 | 22 | Process lifecycle and machine capabilities |
| Runtime loader | 7 | 15 | Hybrid library loading and LX registration |
| Exception dispatch | 2 | 621 | Compiler SEH and VM exception entry |
| Console and streams | 5 | 5 | Console ingress and inherited streams |
| File and path services | 11 | 24 | Host filesystem and platform paths |
| Platform data | 2 | 4 | Environment and character encoding |
| Clock and timer service | 5 | 21 | Wall time and multimedia timer policy |
| Diagnostics and heap inspection | 9 | 97 | Legacy diagnostics and Windows heap layout |
| Runtime utility | 1 | 1 | Windows runtime helper |
| File permissions | 17 | 34 | Windows account and file-permission representation |
| **Total** | **99** | **956** | |

The Stage 4 worker switch changes creation and publication for ordinary Java threads. The hybrid worker branch, the GA5 interrupt event, legacy DLL loading and the compiler's SEH ABI remain in the coexistence build. At F2 closure, account for direct imports, dynamically resolved interfaces and dependencies belonging to the loaded JDK and JNI libraries. Native-profile removal requires addressing the loader and exception ABI alongside the remaining services.

The first Stage 4 candidate retains the same 99 Odin targets. Its 977 Odin fixup sites add references to existing `CloseHandle` (3), `CreateEventA` (1), `DebugBreak` (13), and `___seh_handler` (4) targets. The two new external targets are `DOSCALLS.#236` for `DosSetPriority` and `LIBC063.#446` for `_beginthread`. All seven imported module names and 253 JVM export names, ordinals and calling metadata match the Stage 3 image. The CSV preserves the closed Stage 3 counts as the baseline. [Stage 4 build and test evidence](F2-native-thread-probes.md#first-hotspot-owned-ordinary-java-worker)

### Calls on the ordinary kLIBC route

The Stage 4 stack-discovery image retains the same 99 Odin targets and 977 fixups. The following attribution describes that image's exercised ordinary-worker paths and the source branches that select a thread backend. Code reachable from arbitrary Java or JNI still depends on the application and loaded JDK libraries.

| Dependence | Attribution |
|---|---|
| Mirrored Odin interrupt event | `CreateEventA` in the creator, `SetEvent` on the posting thread, `ResetEvent` when Java consumes the interrupt, and `CloseHandle` during HotSpot cleanup. The native-worker interrupt test exercises the event alongside native parking. GA5 `java.dll` consumes the mirrored handle through `JVM_GetThreadInterruptEvent` and Odin's `WaitForMultipleObjects`. [Interrupt implementation](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [GA5 call chain](F2-ga5-thread-dependencies.md) |
| Wall clock | `GetSystemTimeAsFileTime` is used on the worker during the absolute parker test through `System.currentTimeMillis` and the absolute park calculation. Relative waits and high-resolution elapsed time already have native implementations. [Clock source](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Parker fixture](../../test/f2/ParkerContract.java) |
| Shared exception and diagnostics code | The worker still enters the shared `java_start` exception scope. The compiler supplies `___seh_handler` for the compatibility part of that scope. Expected stack guard exceptions use the scoped OS/2 handler. `GetCurrentThreadId` is still reachable from shared logging and diagnostics. The normal worker runs establish the installed scope and the tested guard path, leaving other exception and diagnostic paths to their existing contracts. [Thread entry](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [VM output](../../openjdk/hotspot/src/share/vm/utilities/ostream.cpp) |
| Hybrid lifecycle and observation | `CreateThread` and `ResumeThread` remain for hybrid-owned threads. The native worker uses `_beginthread`, the native start gate and DOS priority. The `GetThreadPriority`, `SetThreadPriority`, `GetThreadContext` and `GetThreadTimes` handle paths are bypassed for that worker. Its Odin interrupt event has separate ownership from a Win32 thread handle. [Backend and priority source](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) |
| Stack and external JNI attachment | `VirtualQuery` still supplies bounds for the hybrid and borrowed JNI entries. The ordinary worker now uses DOS stack information and page queries. The separate borrowed JNI path still acquires and duplicates an Odin thread handle through `GetCurrentThread`, `GetCurrentProcess` and `DuplicateHandle`. [Stack and attachment source](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) |
| Transitive process-wait dependency | The historical GA5 waiter and the approved wait-only `ProcessImpl` reached the same fault location in Odin's `WGSS50` on a native worker. With the approved library and classes, the same test passed when the worker explicitly entered the Odin context around `waitFor()`. The DLL is reached through the compatibility runtime. [Focused ProcessImpl comparison](F2-native-thread-probes.md#approved-processimpl-comparison) |

The following increment removes the mirror from kLIBC Java workers, including the Java Signal Dispatcher. Native sleep, interrupt posting and clearing use the DOS event on those workers. The hybrid profile keeps the GA5 mirror, and borrowed attachment keeps its separate compatibility path. The kLIBC worker sleep path also bypasses the WinMM timer-period adjustment. Diagnostic ID queries use the OS/2 TIB in the opt-in process, and the compatibility handle paths retain their Win32 IDs. Shared exception and loader integration and other JDK services have their own migration boundaries. VMThread remains the last thread class to migrate.

### WatcherThread increment

The LX comparison against the qualified Signal Dispatcher image preserves seven import modules and all 253 JVM export names, ordinals and calling metadata. The 99 Odin targets remain. Their fixups change from 977 to 983. `CloseHandle` decreases by one site, `DebugBreak` increases by six and `UnmapViewOfFile` increases by one. These are linked-image counts. [WatcherThread contract](../especificaciones/F2-native-thread-lifecycle.md#watcherthread-and-gc-worker-contracts)

| Profile path | Odin attribution |
|---|---|
| Watcher on kLIBC | Startup, stack discovery, priority, the periodic wait and the shutdown wake use the native worker and HotSpot park path. The shared entry retains the Win32 SEH scope for faults. `GetSystemTimeAsFileTime` remains in shared clock initialization and in the high-resolution sampling fallback. The fallback has separate validation in the timing increment. |
| Watcher on the hybrid backend | The legacy watcher uses `CreateThread`, `ResumeThread`, Win32 priority and `VirtualQuery` for stack discovery. The legacy creation path also allocates a compatibility interrupt event. These watcher call paths belong to the hybrid profile. |
| Other callers in an opt-in process | VMThread and the other worker classes that still select Odin continue to exercise legacy creation and wakeup. The primordial and borrowed JNI routes retain their compatibility calls. Console ingress and shared launcher, loader and runtime services also retain Odin dependencies. |

### Parallel and concurrent GC worker increment

The LX comparison with the watcher image preserves the seven import modules, the 99 Odin targets and the 253 JVM export records. One `UnmapViewOfFile` fixup is gone and the image has 982 Odin fixups. The [per-target inventory](F2-odin-residual-imports.csv) records the Signal Dispatcher, watcher and GC counts. The change in mapping fixups is a linked-image result. The GC worker backend changes thread creation and execution paths.

| Profile path | Odin attribution |
|---|---|
| Parallel and concurrent GC workers on kLIBC | `_beginthread`, the DOS TID and stack query, native priority and HotSpot park and monitor operations supply the worker lifecycle. The common `java_start` SEH scope remains part of entry. The selected worker methods retain the existing HotSpot safepoint, task and termination synchronization. |
| Parallel and concurrent GC workers on the hybrid backend | Their `CreateThread`, `ResumeThread`, compatibility interrupt event and Win32 priority are used on the hybrid path. Worker classes that record stack bounds through the legacy entry continue to use `VirtualQuery` there. |
| Shared code exercised by the opt-in image | VMThread retains the Odin creation path. The GC surrogate locker is a separately published `JavaThread` and keeps that legacy entry. The Core still uses Odin through shared initialization, SEH and console ingress. The historical JDK and launcher retain their own dependencies in these runs. |

### VMThread increment

The LX comparison against the GC worker image preserves the same seven import modules, 99 Odin targets and 253 JVM export records. One `DebugBreak` fixup increases the Odin total from 982 to 983. The new kLIBC `_heapchk` target supplies the native C heap check. The [per-target inventory](F2-odin-residual-imports.csv) preserves each increment's counts. [Shutdown and ownership analysis](F2-shutdown-ordering.md#platform-comparison-for-native-vmthread-retirement)

| Profile path | Odin attribution |
|---|---|
| VMThread on kLIBC | Startup, final completion and C heap verification use kLIBC and OS/2 services. The shared entry still sets up the Win32 SEH scope. The native epilogue clears HotSpot TLS and posts the DOS event after leaving that scope. |
| VMThread on the hybrid backend | Odin owns creation, the Win32 C heap check and the exit callback path for this worker. The destroyer uses the existing DOS physical join to cover that epilogue. |
| Other code in an opt-in process | The surrogate locker, primordial and borrowed JNI paths keep their compatibility ownership. Shared loader initialization, console ingress and other services still bring in Odin. |

## Stage 5 migration inventory

The approved VMThread image is the baseline with 99 imported Odin targets and 983 LX fixups. The [per-target CSV](F2-odin-residual-imports.csv) gives the subsystem, functional contract and estimated migration complexity for each target. Nine targets have a localized call-site contract, 32 have a subsystem contract shared across callers, and 58 are cross-cutting across lifetimes, ABI boundaries or test matrices. Complexity describes the migration, independently of the number of fixups. A fixup shows that a reference exists in the image. Runtime attribution requires source-path and execution evidence.

| Subsystem | Targets / fixups | Functional dependency and reference |
|---|---:|---|
| Runtime loader | 7 / 15 | LX image entry, CRT, library lookup and optional Windows feature loads. Use the established `DosLoadModule`, `DosQueryProcAddr` and `DosFreeModule` contract. Linux and Solaris `dll_load` show required lookup and diagnostic error handling. Follow actual dependencies in the JVM and its dynamic loads. |
| Exception dispatch | 2 / 625 | Compiler `___seh_handler` and Win32 top-level filter. The Windows filter defines the compatibility outcomes. Linux and Solaris x86 signal entry points show saved-context routing and delegation. Qualify OS/2 guard recovery, JNI/fault continuation and fatal reporting as a pair. |
| Thread lifecycle | 8 / 17 | Compatibility creation, handles and observation. Separate primordial and borrowed JNI identity, stack geometry, priority and context. Use Linux's attached-thread initialization and Solaris's separation of thread identity from scheduling identity as references. |
| Synchronization and handles | 13 / 59 | Remaining event mirrors, thread handles, waits and generic close sites. Use the native DOS event and park implementations for covered contracts. Split mixed callers by ownership and preserve the historical GA5 ABI in the compatibility image. |
| Private memory and stack | 4 / 25 | Page reservation, commit, protection and query. Preserve the layout of primordial and borrowed stacks alongside the verified private-memory operations. The Linux and Solaris backends provide ownership and stack-guard comparison cases. |
| Mapped memory | 5 / 10 | File-backed and perfdata mappings. Linux and Solaris define offset, fixed-address and protection semantics. Keep mapping ownership separate from private allocation. |
| File permissions | 17 / 34 | Windows SID, ACL and account lifecycle in Windows perfdata. Linux and Solaris perfdata give file-ownership references. Confirm private perfdata and attach capability before selecting shared exposure for native Core. |
| File and path services | 11 / 24 | Directory enumeration, file attributes, temp paths, host directories and flushing. Preserve OS/2 path rules and the JVM diagnostic/perfdata consumers. Core JDK `java.io` stays in F3. |
| Process and host | 9 / 22 | System information, process accounting and HotSpot diagnostic launch, plus perfdata liveness. Windows, Linux and Solaris `fork_and_exec` and elapsed CPU accounting define distinct contracts. `ProcessImpl` remains at the approved F2 behavior. |
| Clock and timer service | 5 / 21 | FILETIME wall time and fallback, timezone and multimedia timer requests. Carry forward the tested DOS elapsed and local-time contracts. Compare wall-time behavior with Linux and Solaris. |
| Console and streams | 6 / 8 | Console signal ingress and inherited input/output behavior. Preserve Ctrl+C, Ctrl+Break, redirection and fatal writes with the existing console fixtures. |
| Diagnostics and heap inspection | 9 / 118 | Breakpoints, error formatting and the Windows C heap checker. Keep the accepted kLIBC checker. Classify fatal and optional diagnostic paths before selecting native equivalents. |
| Platform data | 2 / 4 | Bounded environment lookups and multibyte path scanning. Compare `getenv` semantics in Linux and Solaris and verify the OS/2 code page separately. |
| Runtime utility | 1 / 1 | Diagnostic structure initialization. Preserve the zero-filled representation. |

The first cut is a separate Core build with native LX initialization. Next, qualify primordial and borrowed JNI ownership together with exception dispatch, then retire the compatibility groups that the native entry no longer consumes. Resolve the remaining host services by their actual call paths. Start dependency checks at the JVM binary and walk imports and forwarders from resolved modules. Audit runtime feature loads separately. Attribute loads from the launcher, JDK and supplied JNI components to those owners. The final gate requires working native invocation and interpreted execution, plus an isolated run in which the Odin-dependent control fails to load and the native Core loads. [OS/2 LX loader](../../openjdk/hotspot/src/os/os2/vm/os_os2_init.cpp) · [Linux backend](../../openjdk/hotspot/src/os/linux/vm/os_linux.cpp) · [Solaris backend](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp) · [Windows backend](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Acceptance criteria](../especificaciones/F2-native-thread-lifecycle.md#conditions-for-retiring-odin)

### Native LX initialization candidate

Build `Variant=core OS2_NATIVE_LX_INIT=1` in a dedicated output directory. This option selects the OS/2 Toolkit declarations and the native CRT and LX entry. The default build retains the registered compatibility loader. Changing the option rebuilt the initializer on both transitions and reproduced the original hashes for the compatibility and native LX images. The candidate retains all 253 export records. It removes `CheckVersionFromHMOD`, `_RegisterLxDll@24` and `_UnregisterLxDll@4`, leaving 96 Odin targets and 980 fixups. The four direct Odin modules remain. The pinned runtime shows paths such as `jvm.dll → KERNEL32 → ODINCRT` and `jvm.dll → USER32 → GDI32`, so this image still has an Odin dependency closure.

On physical ArcaOS 14.103, a native console executable loaded the candidate by path, verified the effective module, resolved all three JNI Invocation exports, queried zero VMs and successfully unloaded it. The interpreted workload reached `java.lang.System.initializeSystemClass`, then exited with code 1 from `sun.misc.VM.initialize`. The staged `java.dll` export `Java_sun_misc_VM_initialize` calls its initializer at LX object 1 offset `0xba40`. The initializer has an import fixup at `0xba4e` for `KERNEL32.#350`, the pinned Odin `GetModuleHandleA`. The corresponding JDK source looks up `jvm.dll` in the Win32 module namespace, while the native load probe resolved the same image through the LX namespace. `JDK_FindJvmEntry` also uses `GetProcAddress`. [Java initialization](../../openjdk/jdk/src/share/native/sun/misc/VM.c#L113) · [Windows JDK symbol lookup](../../openjdk/jdk/src/windows/native/common/jdk_util_md.c) · [Native load probe](../../test/f2/load-jvm.c)

The proposed F2 enabling change is a separately reviewed `java.dll` control that resolves the already loaded JVM and its exports through the LX module manager in `JDK_InitJvmHandle` and `JDK_FindJvmEntry`. Verify the chosen module path, version and diagnostics, negative lookup behavior, launcher and JNI startup, and compatibility with the registered JVM. Run it only in the isolated test JRE, with rollback to the pinned `java.dll`. The broader Core JDK migration and `ProcessImpl` stay in F3. [Approved scope for JDK startup blockers](../especificaciones/F2-native-thread-lifecycle.md#approved-execution-boundary)

| LX initializer evidence | SHA-256 |
|---|---|
| Candidate `jvm.dll` | `7dbcf03ef346b545325ee4ca11bf215b6215876928f8f623e93a806e58fe2eea` |
| Native LX build log | `3726a98f34baa8e0cec560fdaff2dca4704651cc83790e7464c6bf2fa6df105e` |
| Compatibility rebuild log | `e1b0f1593012f6af97976be8805b6c24d77aba7ad11f9a21f957bf7472615992` |
| Export and import comparison | `b70d9462a464acf718e20901bb0ec0c315bb5a32996a4249993b02bed06c1f78` |
| Staged `java.dll` | `b278cdd1ec7855e7122a27867c1827b49b5d0ef9521f719ab07c267d5fe8353a` |
| Native load and unload log | `7b9f677da5d9d152786cf400d2d9a568e2f0acb9035d019b3b809256e4d1aaf7` |
| Rebuilt compatibility SMP control log | `0b5c08eb65483925d69f0c6ac0fd764857e2a86499a7a4fed5071e6ec621375e` |
| Interpreted startup failure log | `eb8821ac17797d389b0dee49849ec7e36aff2c10484f56cff1afe334668f8638` |
| Independent startup exit record | `dd40182681dd5b4d2925810d90a3b43adb29a3270b407d8fd9b821e28bae3cb4` |

### Stage 5 dependency ownership and build separation

The CSV's `stage5_dependency_group` classifies the 96 surviving direct targets by primary ownership. Fourteen implement a hybrid backend operation, 79 implement pending native services, and three implement the cross-JDK interrupt-event contract. The original 99-target image adds the three hybrid LX registration targets. A target shared by several callers stays in the pending group until every live native caller has been accounted for. The classification is at target level, and the compilation decisions apply to whole source paths. [Per-target inventory](F2-odin-residual-imports.csv)

| Group | What can leave together | Boundary to verify |
|---|---|---|
| Hybrid backend only | Compile compatibility thread creation, resume, handle duplication, priority, CPU/context inspection, WinMM sleep-period policy and Windows C heap inspection into the hybrid image. The LX registration group is already excluded by the separate initializer. | Before removing the legacy thread object group, account for primordial creation and any service or agent entry that still selects the hybrid backend. `DuplicateHandle` in the primordial path is one remaining consumer. Preserve GA5 compatibility in its image. |
| Pending native services | Replace platform services by contract, with one build change for each coherent family. The compiler SEH helper and process filter belong to the shared exception-entry migration. Windows perfdata ACL, token, SID and mapping setup belong to a single shared-perfdata feature boundary. | Preserve fatal reporting, native guard ownership and context continuation together. Evaluate private perfdata and the required attach behavior as a unit. File-backed CDS mapping has its own contract and matrix. |
| Cross-JDK dependencies | Keep the historical mirrored interrupt event in the hybrid image with the JDK that consumes its Windows handle. Treat the loaded JDK and launcher separately from the JVM's LX import graph. The JVM symbol-lookup change belongs to the approved F2 `java.dll` boundary. | Check the actual consumers for each supported pair. The wait-only `ProcessImpl` remains frozen. `java.dll`, `jzip.dll`, and their own dependencies still need attribution during execution. The console JDK closure belongs to F3. |

The accepted hardware tests and LX link comparisons are the basis for splitting code. Examples of shared targets to keep visible are `CloseHandle`, `GetCurrentProcess`, `GetLastError` and `VirtualQuery`. Each has more than one consumer, so removing one backend call cannot establish that the whole target is retired. [Compatibility calls by subsystem](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Historical JDK consumers](F2-ga5-thread-dependencies.md)

### Approved LX symbol lookup in java.dll

The owner approved the lookup-only JDK change on 2026-12-27. Linux selects the Solaris native source for this component. Both use `dlsym(RTLD_DEFAULT, name)` against already loaded code, while Windows first resolves a module by name. The OS/2 short-name `DosQueryModuleHandle` trial returned the startup error under `LIBPATHSTRICT`. The accepted candidate follows `java.dll`'s existing LX import of `JVM_GetInterfaceVersion`. `DosQueryModFromEIP` returns the bound module, and `DosQueryProcAddr` looks up the requested symbol on that module. Lookup uses its existing loader lifetime. [Linux source selection](../../openjdk/jdk/make/common/Defs-linux.gmk#L53) · [Solaris lookup](../../openjdk/jdk/src/solaris/native/common/jdk_util_md.c) · [OS/2 lookup](../../openjdk/jdk/src/windows/native/common/jdk_util_md.c)

The isolated link reused clean F0 objects and rebuilt the approved frozen `ProcessImpl` source with the recorded compiler flags for both the control and candidate. The control and previously approved F2 `java.dll` have identical static import counts and export records. In the candidate, all 316 export records and the module list match the control. LX fixups replace `GetModuleHandleA` and one `GetProcAddress` site with `DosQueryModFromEIP`, `DosQueryProcAddr` and the bound JVM address. Other callers retain eight `GetProcAddress` fixups. [Prior wait-only build](F2-process-identity-and-wait.md#integrated-wait-with-odin-process-ownership)

On physical ArcaOS revision 14.103, the LX initializer and the revised `java.dll` passed `java -version` in interpreted mode, the Java SMP workload, and the OS/2 console Ctrl+Break and Ctrl+C test. The watchdog recorded code 0 in all three cases. The four direct JVM Odin modules remain in the LX initializer image. These results qualify the startup lookup increment in coexistence.

The final combined image also passed the real `java.dll` callers for `JVM_GetVersionInfo` and `JVM_InitAgentProperties`. The Java probe requires the native version lookup to return true and the agent properties call to complete. The registered JVM paired with the revised `java.dll` passed the hybrid version and SMP controls. [Symbol lookup probe](../../test/f2/LxJvmLookup.java) · [Combined JNI campaign](F2-native-thread-probes.md#native-borrowed-jni-descriptor)

| Lookup evidence | SHA-256 |
|---|---|
| Revised `java.dll` | `3868f502a347fa2253374d0790fc5ebbf426521a2e332a9337fd6b6376997772` |
| Rebuilt control `java.dll` | `d98835a9361e23a48d7ba13c560e07bf54722510e1c9d773280a391c3f088dce` |
| Build log | `56ed004e226321b46c4943b16bf48d89ca03ced71037918e1cb053d7967804fe` |
| Version log | `b9683f95aae529c0e82748c0e79b01e48270eb1dbce78a959b63ca6f104f335d` |
| SMP log | `2960c30e0062224396340624b96dd4a5657440a51e1d0788ba51689dc7796505` |
| Console log | `2bdde3a46cc06b386cb960fcecfb68c134cc6a528f59185002d1d53312589129` |

Stage 3 removes one `CreateSemaphoreA`, three `ReleaseSemaphore` and one `WaitForSingleObject` site from signal dispatch. The native DOS event calls use the imports already present for the other native events. The remaining `SetConsoleCtrlHandler` site supplies console ingress, which the Stage 3 console test exercised with OS/2 control exceptions. The remaining semaphore and wait sites belong to other code paths. [Console validation](F2-exception-and-guard-entry.md#console-ingress-and-stage-3-closure) · [HotSpot platform implementation](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

| Boundary | Services already available through OS/2 Core | Odin consumers to account for |
|---|---|---|
| Java worker execution | Native JVM TLS, stack guard handling and owned page restoration, clock and delay, parking, interrupts and the signal wake event | `CreateThread`, `ResumeThread`, thread identity and handle acquisition, priority, context and CPU accounting, plus worker entry and exit compatibility. The TID and Odin handle serve different interfaces. |
| Interrupt and completion | A native event and protected interrupt state, native wait for F2 `ProcessImpl`, and a VMThread logical completion publication | The mirrored Odin event returned by `JVM_GetThreadInterruptEvent` still supports historical GA5 `WaitForMultipleObjects`. VMThread physical termination and callback progress retain their own acceptance cases. [GA5 binary call chain](F2-ga5-thread-dependencies.md) · [Shutdown acceptance](../especificaciones/F2-native-thread-lifecycle.md#shutdown-acceptance) |
| Exceptions, JNI and loader | Scoped native guard exception records on the qualified paths | The existing hybrid wrappers, `___seh_handler` at 619 fixup sites, `SetUnhandledExceptionFilter`, and the `RegisterLxDll` lifecycle. A native thread backend does not remove these imports by itself. [OS/2 DLL initialization](../../openjdk/hotspot/src/os/os2/vm/os_os2_init.cpp) |
| Virtual memory and clocks | Native private reservation, commitment and release, high-resolution elapsed clock and local diagnostic time | `VirtualQuery` for stack geometry, legacy guard paths, file mappings, and the retained `WINMM` time sites. Classify call sites before porting these independently. |
| Other runtime layers | The wait-only F2 process change in the supported Core JDK profile | GA5 `java.dll`, `jzip.dll`, `jnet.dll` and `jnio.dll` retain the previously audited dependencies. The JVM also resolves runtime library entry points through its loader. Direct LX imports alone cannot establish the transitive or dynamic closure. [GA5 binary audit](F2-ga5-thread-dependencies.md) · [F0 dependency method](../baseline/F0/dependencias-transitivas.md) |

| Runtime export source | SHA-256 |
|---|---|
| `KERNEL32.DLL` | `cdfb8219bd0e716c44dc724cf63c856e971b9c5b299a3beeb8a11339efaea80c` |
| `USER32.DLL` | `dc293733720c23705254ee76035b61de549be45616e8ee5e3e39a9782ad36eea` |
| `ADVAPI32.DLL` | `700f096a244941d73a82265f36115a6f8f4784ea9e34f49965c3fab1de6a6b3e` |
| `WINMM.DLL` | `96a9d7d116228cc04887144281aaf208babf46826aad037dcb780cacec68a8bd` |

### Separate Core build

The owner accepted the LX symbol-lookup and borrowed JNI increments on 2026-12-27. The separate Core build is selected with `Variant=core OS2_NATIVE_CORE=1`. It selects the native LX initializer, fixes thread ownership at build time, and uses private PerfData. The hybrid remains the default and can still select native entry with the existing runtime opt-in for comparison. A profile stamp invalidates the initializer, thread backend, PerfData and diagnostic Attach Listener objects when switching within an output directory. [Build selection](../../openjdk/hotspot/make/os2/makefiles/vm.make)

#### Primordial thread and JVM services

Linux models the VM creator as an attached pthread and adds main-stack handling. Solaris uses a descriptor for the initial thread and installs the appropriate per-thread signal mask. Windows duplicates the current thread handle before persisting it in the descriptor. The OS/2 JVM creator and borrowed JNI callers both already own their threads. The native descriptor takes its identity from the current TIB and owns the DOS interrupt event and mutex. The creator validates its TIB stack range and reservation base before publishing its JavaThread and takes the existing JNI guard path. VM workers still use their gated start. The Low Memory Detector and concurrent-GC surrogate publish and start under `Threads_lock` after native preparation outside that lock. [Linux thread attachment](../../openjdk/hotspot/src/os/linux/vm/os_linux.cpp#L975) · [Solaris thread attachment](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp#L1132) · IBM OS/2 Warp 4 Toolkit Control Program Programming Reference, *DosGetInfoBlocks* and *DosQueryMem* · [OS/2 attachment](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Primordial startup](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp)

On the first fence build the native diagnostic Attach Listener reached Odin's semaphore wait in `WGSS50+0xe2b0` and caused an access violation. Its transport owns a Windows queue, mutex, semaphore and pipe protocol. The separate Core disables that transport as a unit. It retains the `JVM_EnqueueOperation` export and reports the existing disabled code. JNI Invocation and JNI attachment use separate interfaces. The hybrid retains the Windows Attach Listener. The watchdog stopped the failed run at its deadline. Fatal log SHA-256 `49a034862a26dad5a4542fa7b335f6499c1d2db71df4808a8be24f650936c75e` and watchdog record SHA-256 `62d2d5acb61acdfa5828599261a037e06f644b071e16c353493960d553c2f161`. [Attach Listener backend](../../openjdk/hotspot/src/os/windows/vm/attachListener_windows.cpp)

#### PerfData and synchronous exceptions

Linux and Solaris map a per-process backing file for cross-process PerfData and use reserved, committed private memory when sharing is disabled or unavailable. They return the local region directly for a same-process attachment and leave its lifetime with the JVM. The separate OS/2 build reuses the existing private allocation, local attachment and save-to-file paths. Cross-process attachment raises `UnsupportedOperationException`. This excludes the Windows ACL, named mappings and associated file and process checks as one translation-unit boundary. CDS file mapping remains a separate contract. [Linux PerfData](../../openjdk/hotspot/src/os/linux/vm/perfMemory_linux.cpp#L933) · [Solaris PerfData](../../openjdk/hotspot/src/os/solaris/vm/perfMemory_solaris.cpp#L948) · [OS/2 profile selection](../../openjdk/hotspot/src/os/windows/vm/perfMemory_windows.cpp)

Linux and Solaris install synchronous signal handlers, inspect the interrupted PC and fault address, select known continuations for guard, interpreter and JNI traps, and offer unrecognized cases to chained handlers before fatal reporting. OS/2 already has a scoped exception record for owned stack guards using the DOS context record. The serialization page has a separate contract. A write may trap while another thread changes the page protection. The Windows backend installs an inline SEH scope at the transition sites for this case. OS/2 Core already uses fences for safepoint ordering. The separate Core requires `UseMembar` after argument parsing and compiles the OS/2 serialization wrapper with a fence. The hybrid wrapper retains its protected write. The Java entry wrapper, fast JNI, SafeFetch, and unexpected exception handling still require a separate saved-context migration. [Linux x86 dispatch](../../openjdk/hotspot/src/os_cpu/linux_x86/vm/os_linux_x86.cpp#L220) · [Solaris x86 dispatch](../../openjdk/hotspot/src/os_cpu/solaris_x86/vm/os_solaris_x86.cpp#L377) · [Windows transition wrapper](../../openjdk/hotspot/src/os/windows/vm/interfaceSupport_windows.hpp) · IBM OS/2 Warp 4 Toolkit Control Program Programming Reference, *DosSetExceptionHandler*, and `BSEXCPT.H`, `CONTEXTRECORD` and `EXCEPTIONREGISTRATIONRECORD`.

The separate Core does not expose per-thread CPU accounting or native sampling PCs through the Win32 observer APIs. It uses the verified DOS timing and waiting services. `ForceTimeHighResolution` issues a warning in this profile. [OS/2 thread observation and timers](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

#### LX inventory after thread, PerfData and fence separation

The JVM built on physical ArcaOS 4.50 revision 14.103 has SHA-256 `b637e744d90d12d7b2c544fda914b1312edbb7ef1e20964ad3d33666259488fd`. All 253 export records match the prior LX and borrowed-JNI image. Direct Odin imports fall from 96 targets and 980 fixups to 50 targets and 229 fixups. The 17 ADVAPI32 targets and the three WINMM targets disappear from the direct table. The isolated pre-fence link had 627 fixups to `___seh_handler`. The first fence build has 12 and the separate build with diagnostic attach disabled has 13. The prior LX and borrowed-JNI image had 623. The standalone JVM still imports KERNEL32 and USER32. In the pinned runtime those directly lead to ODINCRT and GDI32, respectively. The complete transitive and runtime closure remains open. [Per-target fixups](F2-odin-residual-imports.csv)

| Remaining subsystem | Targets | Fixups |
|---|---:|---:|
| Diagnostics and heap inspection | 4 | 99 |
| Synchronization and handles | 7 | 18 |
| Private memory and stack | 4 | 25 |
| Process and host | 8 | 18 |
| File and path services | 8 | 14 |
| Exception dispatch | 2 | 15 |
| Clock and timer service | 2 | 13 |
| Runtime loader | 4 | 12 |
| Console and streams | 5 | 5 |
| Mapped memory | 3 | 5 |
| Platform data | 2 | 4 |
| Runtime utility | 1 | 1 |

The build excludes all 14 targets previously attributed solely to the thread, allocator and timer compatibility cohort in the LX image. The JVM no longer creates a mirrored Win32 interrupt event for native threads. The residual `SetEvent` and `ResetEvent` fixups are in the shared interrupt code and require a non-null compatibility event. The DOS descriptor leaves that field null. The historical handle consumer remains part of the hybrid JDK pairing. The 50 residual targets still require group migration across diagnostics, native exception entry, host services, and resource ownership. [OS/2 interrupt mirror](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp#L157) · [Stage 5 dependency groups](#stage-5-dependency-ownership-and-build-separation)

| Separate Core evidence | SHA-256 |
|---|---|
| Build log | `a74fc2a6a9825b0f38784cf33fc3acebe6a712f9129eda6604cbb1972e5398fd` |
| ABI comparison | `c11f16f4869116ee0b144e47f551a740e56373c82ecd706009028162f7df6145` |
| Direct import inventory | `8ef5a46be64ac5e097877b80e8587047a3fda1fdaf409094df458e831495815b` |

#### Physical validation status

The primordial descriptor increment passed interpreted version and SMP checks with the runtime opt-in selected and with the registered hybrid backend selected. The watchdog recorded four normal exits. That image's SHA-256 is `90219e3723c9f4dd1220c68564f2663cd6d23bea49119a1f81a707c7937350c9`. The later separate Core replaced runtime selection with the compile-time profile. Switching from that profile to the hybrid and back recompiled all four profile-dependent objects, restored the three LX registration targets in the hybrid, and reproduced the separate Core image byte for byte.

After the Attach Listener fault, three watchdog cases reached their deadlines without launcher output. They exercised the corrected separate Core in a fresh JRE, the rebuilt hybrid, and the previously passing registered image. The independent JNI host printed its primordial stack snapshot before entering `DosLoadModule` and did not reach its post-load checkpoint before the deadline. SSH continued to report OS/2 revision 14.103. The late launch results remain inconclusive for the corrected build. The watchdog evidence manifest has SHA-256 `57db9379abcd0b1f6092e798d88b7676f7cacdb912f1fa3ee4f097ae85181aa3`. [JNI Invocation fixture](../../test/f2/primordial-guard.c)

The focused PerfData verification uses `-XX:-PerfDisableSharedMem` to exercise the profile's mandatory private region and `-XX:PerfDataSaveFile` to capture the region on shutdown. The fixture checks local attachment, the prologue, a local counter, and the explicit failure for cross-process attachment. JNI guarded entry and detach, concurrent attachment, shutdown with the VMThread CRT observer, console signals and the GC workloads remain in the corrected build's runtime campaign. [PerfData fixture](../../test/f2/NativePerfDataContract.java) · [Worker fixture](../../test/f2/VMWorkerContract.java)

#### Physical campaign after host recovery

On ArcaOS 4.50 revision 14.103, the previously passing hybrid control returned launcher code 6 on the first attempt after recovery. It passed on the bounded retry. The newly rebuilt hybrid image also passed version and SMP. The separate Core image and lookup-only `java.dll` retained the recorded hashes throughout the campaign.

The separate Core passed the launcher and direct JNI Invocation with the runtime thread override unset. Both primordial entry paths recovered from two stack overflows. The native invocation host saw the same exception-chain head at each checkpoint and the original page flags after JNI detach and after `DestroyJavaVM`. Borrowed JNI attachment without a bridge, failed-attachment rollback, and concurrent attach/detach with Java execution passed. The VMThread observer took 256 safepoint samples and verified that `DestroyJavaVM` returned while the CRT callback was held and Java remained stopped. The console run produced a Ctrl+Break thread dump and one Ctrl+C interrupt. The campaign logs did not show the F2-008 signature. [Primordial fixture](../../test/f2/primordial-guard.c) · [VMThread observer](../../test/f2/shutdown-risk-agent.c)

The Serial, Parallel Old, CMS and G1 workloads all exited normally, advanced the periodic sampler, joined four allocator threads, and ran the shutdown hook. Parallel Old logged work from all three GC workers. CMS recorded eight concurrent mark and remark pairs and acknowledged that both concurrent workers stopped. G1 logged eight young pauses with completion records for all three parallel workers. [Worker fixture](../../test/f2/VMWorkerContract.java)

The PerfData fixture passed with `-XX:-PerfDisableSharedMem`. It checked the local prologue and counter value and caught `UnsupportedOperationException` for a foreign VM ID. Shutdown wrote the private region to a file with a valid PerfData magic and SHA-256 `bdd77491bf045655bfb49f57f3c841a6b2f3b08432fbe34449ee3b207ddd810c`. With `-XX:+StartAttachListener` the JVM printed the profile warning and ran to completion. With `-XX:-UseMembar` the launcher exited with code 1 and reported that Core requires the fence. [PerfData fixture](../../test/f2/NativePerfDataContract.java)

The existing `DosQuerySysState` probe captured 88 modules after interpreted console startup, including the staged JVM, `JAVA.DLL`, `JZIP.DLL` and eight modules from the pinned Odin directory. The JVM's LX imports account for the direct `KERNEL32` and `USER32` dependencies and establish paths to `ODINCRT`, `WGSS50` and `GDI32`. The staged `JAVA.DLL` independently imports `ADVAPI32`, which also appeared in the process snapshot. The snapshot covers startup and leaves additional dynamic feature loads to the full audit. Log SHA-256 `25d4ef03d8244f28cd43485f6f2d35b6c9f4d271a590ff84d02b99702f3b6ce1`. [Probe method](../baseline/F0/dependencias-transitivas.md#carga-comprobada-en-arcaos)

The original GA5 `JniSmoke` class and JNI DLL also passed T-F0-021 and T-F0-022 on the separate Core, including the 64-bit argument and return-value check. The watchdog recorded 19 code-zero Core cases, one expected code-one fence rejection, and two code-zero rebuilt hybrid cases. The manifest of commands, watchdog statuses, output, staged binaries and saved PerfData has SHA-256 `0bb6683ba37a5c28ed5b5cd5a1454a050f95cb1a9e3dc7754d2f8c06339f6fd8`. [GA5 JNI baseline](../baseline/F0/pruebas.md)

### Direct Odin removal after the approved build split

The owner accepted the separated Core build and its physical regression on 2026-12-27. The approved baseline is the 50-target image above. The next link gate is a Core JVM with zero direct Odin imports and all 253 export records. The transitive and runtime audit and the complete F2 regression follow that gate.

| Contract | Removal boundary |
|---|---|
| Console diagnostics | The only direct USER32 target is the modal debugger prompt. Linux and Solaris use the error stream. The OS/2 console profile writes the diagnostic there and declines automatic debugger launch without waiting on standard input. Explicit breakpoints use the processor instruction. The hybrid keeps its modal prompt and Win32 breakpoint path. |
| Interrupt resource ownership | The native descriptor uses only the DOS event and mutex. Compiling the shared interrupt functions without the mirrored Win32 event removes the unused post and reset references. The native mutex, fences and event protocol remain in use. |
| Time and process accounting | Linux and Solaris separate POSIX wall time from their elapsed clocks and derive process CPU seconds from `times`. Core keeps the existing DOS high-resolution counter and its fallback policy and uses kLIBC for wall time and process accounting. |
| Native search paths and environment | Use the executable module and configured OS/2 LIBPATH for native library lookup, the Java home for its extension directory, and bounded kLIBC environment reads. IBM's Toolkit defines `pib_hmte` as the executable module handle returned through `DosGetInfoBlocks` and `DosQueryModuleName` as its path query. |
| Exception entry and diagnostics | Keep synchronous exception routing and saved-context continuation together. The DOS stack guard handler already handles stack overflow. SafeFetch, fatal error reporting, optional fast JNI accessors and the remaining Windows SEH scopes require separate verification of their continuation and delegation paths. |
| Memory and host services | Complete the remaining mappings, polling/protection, directory and stream operations, process diagnostics, console ingress and host capability queries at their OS/2 resource boundaries. The Core JDK process implementation is outside this work. |

#### Direct import measurements

The incremental links on physical ArcaOS 4.50 revision 14.103 preserved the 253 export records of the approved split build. The [per-target inventory](F2-odin-residual-imports.csv) includes the hybrid ownership and migration contracts.

| Increment | Odin targets | Odin fixups | JVM SHA-256 |
|---|---:|---:|---|
| Approved split | 50 | 229 | `b637e744d90d12d7b2c544fda914b1312edbb7ef1e20964ad3d33666259488fd` |
| Console diagnostics | 48 | 134 | `739efc58af2bcbea17324dc027491cbdd41806a663209711bd1afe8ce7751989` |
| Native clock, environment, search paths and interrupt ownership | 39 | 108 | `53329c9eece38d1e30fd37d76d0b7d8be98d0b4f146b1cbd220e80ced1b51739` |
| Host capability queries | 34 | 96 | `7b3b4e8112169b08a345a5f4b548ca6d0401da1f12813036a42192a97df4d80f` |
| Console diagnostic loaders | 27 | 78 | `d13fe8c5ebf37d7a62feb108ae2b660c09c59dd48a67388c48d566fee2118789` |
| Directory and file queries | 21 | 67 | `1ea94da5fb311bc50f07f0c5c5b5f430c6bbddb22c977924b77fcc5c6ecb0167` |
| Native diagnostic subprocesses | 18 | 62 | `045ff4248eb12609ac46f050c15c60155f3b1697f56736ff76d94633027761a9` |
| Private archive regions and mapping ownership | 12 | 42 | `acc94e1e98c3237842e7a27325b8edb3f36c6ef8a788a4e5df3b073a94069653` |
| Stack limits, page protection and safepoint polling | 8 | 21 | `f905d0610413c05adda024eb51f339a0ca645d43dfee43425d7324d1f680b911` |
| File availability, DBCS and archive timestamps | 3 | 15 | `3a8a14650baaa76759245829b950169b4132d246a37a6ee3d7939cc10d4e0c01` |
| Scoped console control ingress | 2 | 14 | `b531008a2c890708d494b181879298d5b36c0b724d15a06028ac1c0d783fe860` |
| Native LX exception routing and launcher smoke | 0 | 0 | `8b58c4934e2aa2bf99d0964f4d650b7e90409ac37db367da9707033210ec8113` |
| Initial x87 normalization experiment | 0 | 0 | `cbec9602ea49a2533ada5fd88b4ada1779c949a3701e1f8c322d9d4515a177b9` |
| Scoped x87 recovery during VM creation | 0 | 0 | `178d6dea3bd45671217c980d09d1d6072e83e2aaa9d81abf3ee8405ca0522f9f` |

The first cut drops the USER32 import library and its sole `MessageBoxA` fixup. Startup, console signals and SMP passed. The runtime snapshot on the clock and path build still contained USER32. The same snapshot resolved 88 modules, including the staged JVM and the compatibility JDK. It establishes that removing HotSpot's direct USER32 edge is insufficient for process-wide independence. Snapshot SHA-256 `614bf5fdabc2c12f1b4421a59c7327d13761bbfef6be6d2e03dace93bd2b9832`.

The native host queries use the IBM `DosQuerySysInfo` page size, kernel version, installed memory and resident memory values. The SMP extension's CPU count at index 26 is also used by the pinned Odin 0.8.9 backend. The native report uses the system count and leaves thread affinity with OS/2. The 64 KiB allocation granularity is retained for fixed-address allocations. The optional Windows DbgHelp and diagnostic Winsock loaders are excluded. The native frame reporter retains LX module names and offsets. Directory enumeration uses kLIBC streams and preserves the HotSpot entry-name contract. Temporary directory lookup reads `TMP`, `TEMP` and `TMPDIR`. The diagnostic subprocess uses the IBM `DosExecPgm` synchronous contract and the `CMD.EXE` argument convention. [Native resource helpers](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [LX frame reporting](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [Linux diagnostic launch](../../openjdk/hotspot/src/os/linux/vm/os_linux.cpp) · [Solaris diagnostic launch](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp)

At the 18-target link the LX table contained KERNEL32, GCC452, LIBC063 and DOSCALLS. The Odin targets at that checkpoint fell into these functional groups.

| Remaining contract | Targets | Fixups |
|---|---:|---:|
| Synchronous exception entry, SafeFetch and fatal reporting | 2 | 14 |
| Stack inspection, polling and virtual memory protection | 4 | 25 |
| Archive file and mapping ownership, plus shared handle disposal | 6 | 16 |
| Console control ingress and input availability | 4 | 4 |
| Filename byte boundaries and archive timestamp normalization | 2 | 3 |

The 18-target link and ABI comparison logs have SHA-256 `cbedf51d74c91d42f3c6b644ef06316749223324b235e33746527e1b1fdaaeab` and `4328e085ae9fa37c4f3d4357a86e285d68c623a38d6938a299a571bc36e2c8a7`.

The final diagnostic launch build terminates the OS/2 argument block with the extra null byte used by the existing console fixture. Its SHA-256 is `a90c6aad7d968e9e754320c041856f3418fddec2fb9617831e47b10966d1fa87`. The 253 export records and all 18 Odin targets with 62 fixups match the preceding build. The ABI comparison log has SHA-256 `9d04512491e82320dcecf0a0306249241b63f762f95597f2e8853647d448eaaf`. [OS/2 console fixture](../../test/f2/console-signal.c)

#### Zero direct import candidate

The Core reads archive regions into native private reservations at the required addresses. It preserves the input file position and applies protections to the copied pages. An isolated ArcaOS probe verified read and execute access, fixed-address ownership, rejection of a conflicting reservation and of a short file, data isolation, and release. F2-004 still requires exercising creation and loading of a complete CDS archive. Core derives stack limits from the TIB and commits and decommits its private polling page through the DOS memory backend. The separate profile still requires the safepoint fence. [Linux file mapping](../../openjdk/hotspot/src/os/linux/vm/os_linux.cpp) · [Solaris file mapping](../../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp) · [OS/2 virtual memory](../../openjdk/hotspot/src/os/os2/vm/os2_virtual_memory.cpp)

Core acknowledges Ctrl+C and Ctrl+Break through its active DOS exception record and uses the existing native event to notify the Java signal dispatcher. The isolated kLIBC signal registration distinguished both events. Under the compatibility JRE, registration alone lost Ctrl+Break and the scoped DOS handler restored the thread dump and one Ctrl+C notification. Signals outside an active JVM scope follow the host exception chain. Regular-file availability uses the current file position and native file size. For streams where the available byte count cannot be determined, Core returns the conservative lower bound of zero. [IBM OS/2 Toolkit](F2-exception-and-guard-entry.md) · [Console test](../../test/f2/console-signal.c)

The native Java-call and worker scopes interpret the DOS context for stack guard, implicit null, divide and polling faults. Fast JNI accessors recover at the registered slow path. SafeFetch recognizes its exact load PC and resumes with the supplied fallback. Fatal reporting adapts the DOS context for the existing VMError path. The bootstrap TLS code-generation helper calls the Java wrapper with no thread and bypasses the Java guard scope. The Invocation API test also found an x87 underflow during class initialization. Setting the control word at OS initialization reproduced the same failure at `fieldDescriptor::double_initial_value`. The native creation wrapper scopes x87 recovery to bootstrap, restores the HotSpot control word in the saved context when needed, and unregisters the DOS record before returning. [OS/2 exception routing](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [x86 call wrapper](../../openjdk/hotspot/src/os_cpu/windows_x86/vm/os_windows_x86.cpp)

The four direct LX import modules are DOSCALLS, NLS, LIBC063 and GCC452. The isolated loader probe loaded the zero-import candidate through `DosLoadModule`, resolved the three JNI Invocation exports, queried zero running VMs and unloaded it. It observed 16 modules before the load, 17 during it and 16 after it. The only added module was JVM.DLL. The 18-target control reached 80 modules during the load and included KERNEL32, USER32 and ODINCRT. The native and control probe logs have SHA-256 `17a1ac8d1fb7da93eb2e6a90e802037577276af630bfee589c9d97ccc820e999` and `934f2abdcaa43ac3be5f99caef6912297264a7afad601d946c154f9d1dea3af4`. This verifies the standalone load in the pinned environment. Full attribution of core runtime loads with the compatibility JRE and the complete F2 regression remain open. [Runtime module capture method](../baseline/F0/dependencias-transitivas.md#carga-comprobada-en-arcaos)

| Initial x87 experiment evidence | SHA-256 |
|---|---|
| Physical ArcaOS build | `d7f6847696bb57a848dc27a75c7d73524f31ef228828401ea38aee925d5ce46f` |
| Static LX comparison | `e5a7d1340fff7c462be1bc6324fd5b0fe6b8f883d0ea456f81cbd6cb7d6906e2` |
| Isolated load and unload, 16 / 17 / 16 modules | `3db0bc75aab8caf1d153b4e9403cd99ba4a395f9bc5398b8dce07834f292be1e` |

The scoped recovery build passed direct JNI Invocation on ArcaOS. The invoker recovered from two stack overflows. It verified the same OS/2 exception-chain head and original page protections after detach and after `DestroyJavaVM`. The corresponding isolated load again added only JVM.DLL. The rebuilt hybrid preserves the 253 export records and has 99 Odin import targets and 374 fixups, recorded separately in the per-target inventory. [Primordial guard fixture](../../test/f2/primordial-guard.c)

The native campaign passed version, console Ctrl+Break and Ctrl+C, Java signal delivery, SMP, concurrent external-thread JNI attachment and detach, and Serial, Parallel Old, CMS and G1. The VMThread observer recorded 256 safepoint samples and saw `DestroyJavaVM` return while the CRT exit callback was held, with zero running VMs and continued suspension of Java execution. All three Parallel Old workers completed tasks. CMS recorded eight mark and remark pairs and both concurrent workers acknowledged shutdown. All three G1 workers finished each of eight recorded young pauses. The rebuilt hybrid passed version, SMP and console controls. Switching from the hybrid back to the native profile reproduced the scoped recovery JVM byte for byte. The native build still uses the existing Odin SDK headers and build configuration. [VMThread observer](../../test/f2/shutdown-risk-agent.c) · [GC worker fixture](../../test/f2/VMWorkerContract.java)

| Scoped recovery build evidence | SHA-256 |
|---|---|
| Native build | `cb45c4ddb6f5f79573a5e5537c0e3340eef235c0eb860c18deb4b94e5e4d95f3` |
| Native LX comparison with the approved 50-target split | `3cb927ee7774b74ad49eebe503698c555f971e8d2aae453f9eb86a1430ab2a50` |
| Native isolated load and unload | `1d4d8b3720d2150c9829f08c4bee5fb7024fde0941bb6c9086c2d463a740fd09` |
| Primordial JNI Invocation and guard restoration | `91bda1c66f81c6d64e8c79ffbfc7c3178740cf1ae6df9cbe52f2122caa7e7e4b` |
| Hybrid JVM | `7343210c2181aec62f6ad9ad2ae6cb8cce92e1111929b286f5039ba2cd142986` |
| Hybrid build | `4a879b3f7f862517a5c5e2a9377ac8856d63508aafe9f670ebd44f367f960e2a` |
| Hybrid LX comparison | `d61a01766f3d34d42c3941a09d1d04b6ca7fb06840e34a6406960b82a0a13cc9` |

The scoped build also passed all eight primitive JNI field accessors with the fast path enabled and disabled, the original GA5 JNI load and 64-bit invocation cases, and the Java exception workload. The launcher rejected `-XX:-UseMembar` with the expected code 1. The manifest records 17 successful native cases, that expected rejection and three successful hybrid cases. It hashes the commands, logs and watchdog statuses. SHA-256 `373370d700466bf26ce91d1e5dd771c8aa56ab6048c9d2bcc92b5b56c9eaffbf`. [GA5 matrix](../baseline/F0/pruebas.md)

#### Native closure and compatibility JRE startup

The owner approved the binary independence milestone for HotSpot Core and the Python evidence tools. The accepted ArcaOS image is `178d6dea3bd45671217c980d09d1d6072e83e2aaa9d81abf3ee8405ca0522f9f`, with zero direct Odin imports, a resolved native LX dependency graph and the 253 approved export records. The rebuilt hybrid remains the comparison control. The owner directed that F3 and performance work remain frozen until formal F2 closure. [Evidence tools](../../tools/f2/README.md)

The isolated load gave the physical paths used to resolve the LX module graph. Recursive inspection of the verified copies reached ten modules including JVM and the kernel's virtual DOSCALLS. GCC452 leads to GCC1 and LIBCN0. LIBC063 leads to LIBC066 and LIBCN0. LIBCN0 also imports KBDCALLS, VIOCALLS and NLS. The graph contains no Odin module. Closure edges SHA-256 `827fdd01859340292592257b7edb0226e69de0cbda961b1f6e3f9f3d5417d3b5` and remote file checksums SHA-256 `8e2ba049a971d70fec7d1c501cdacca3f81b9dd38afe4760a5282fc4bf7adf4b`.

The compatibility JRE startup snapshot contained 88 modules including eight from the pinned Odin distribution. The captured `java.exe` imports KERNEL32 and NTDLL. The captured `java.dll` imports KERNEL32, ADVAPI32 and NTDLL. `jzip.dll` also imports KERNEL32. Resolving those edges covers all eight observed Odin modules, including USER32. The runtime capture, edge inventory and runtime file hashes have SHA-256 `4ad81d34a8cd1d516cf7ed5f5c25229b512cec8381400a6fd9844ee845882138`, `228d3f0ae0c19d95d422d8cc564a49d0f96592d3444afdf70762cf798a08b50f` and `8ef5f82a26cb5f9d056fcc3fab20646817a739209e3c366dda7228795baf1d76`, respectively. Additional dynamic execution paths, the clean rebuild without the Odin SDK, CDS and the remaining F2 regression belong to the full acceptance campaign.

#### F2 closure verification

The owner approved the clean build and regression increment and directed the remaining work to the native SDK boundary, strict loader isolation, the outstanding runtime regression and a bounded CDS diagnosis. ProcessImpl and F3 remain frozen until F2 closure is approved.

The native link excludes the Odin import libraries and static FS-switching wrappers. The first relink exposed 18 unresolved references to those wrappers. The native path now calls the existing DOS APIs directly and restores the incoming FS around the same operations. This change keeps the hybrid wrapper path. The resulting ArcaOS image, SHA-256 `38ca8d9b9c4c616dc999aef598246e9d7a0ef47a0704051cd7376b1595c0be72`, has zero Odin imports and preserves the 253 export records. The Python evaluator recorded 17 successful native cases and the expected rejection of `-XX:-UseMembar`. The results include primordial JNI, concurrent JNI attachment, console ingress, the VMThread safepoint, four GC modes and the original GA5 JNI checks. Report SHA-256 `f5be2ac0f1a0eae19821cca24ed2a643d533d9a2cc5062164566b697b2c5702d`.

The clean ArcaOS build with the SDK headers available and the Odin development libraries excluded completed. Its SHA-256 is `f413045eb38dfa26b1aadeae11c09b602cc291f0f3c6832e33af992bee665809`. The LX audit found zero Odin targets, all 253 export records and the same ten-module native closure. The ordinary isolated load and unload passed with the exact candidate hash. The Python evaluator recorded 17 passing cases and the expected fence rejection. Build log, loader audit and runtime report SHA-256 values are `d07e872f06df1168747eea4d4cd519671f39709deaedf4785bc0ec9e231f1ca5`, `9ed18c63ed1eb39de5d86d38028dc85f653e5288ae2f866cd5d2bb0013e51037` and `066f592aa66c876632ed8105a6283ec02d7b68d98cd3ec6551ff17308a25329d`, respectively. A clean hybrid control from the shared-header source tree retained 99 Odin targets, 374 fixups and 253 export records, and passed version, SMP and console. Its SHA-256 is `9093513823d79b1903f025d20e6181388f5bb6480aaa54a77f90bc487566ac83`.

Clean builds with the SDK header paths removed first stopped on the shared inclusion of `excpt.h` and then on `windows.h`. Excluding the shared SEH header and the Windows-only declarations from the native interfaces advanced compilation through the shared VM sources. The remaining observed blocker is the SDK's `os2wrap2.h` referenced by `os_windows.cpp`. The changed platform objects compile with the SDK headers available. The SDK-free build and the final F2 regression, including the two-reporter fatal-error case, remain open.

The loader fixture has a strict search control. With a private empty `BEGINLIBPATH`, an empty `ENDLIBPATH` and `LIBPATHSTRICT=T`, the physical host still resolved six Odin modules from `C:\USR\LIB` through the system `LIBPATH`. The ordinary probe separately loaded and unloaded the approved JVM and resolved all three JNI Invocation exports. The strict search control stopped before JVM load. The IBM OS/2 Toolkit Control Program Guide, *Specifying an Extended LIBPATH*, documents that the extensions add to the startup-configured system path. The alternative EclipseOS2 VM booted and obtained its verified address, but refused SSH after reaching the desktop. The strict loader test remains open. Search evidence manifest SHA-256 `29ad475759cc392b75c606aabbd70ad14aa5a4473062b95db20b27d33da3cde2`. [Loader fixture](../../test/f2/load-jvm.c)

The approved native JVM continued when `hsdis-i386.dll` was absent and reported that assembly output was disabled. Large pages, `ForceTimeHighResolution` and the diagnostic Attach Listener took their documented native fallback paths. The module capture still attributed the eight observed Odin modules to the compatibility JRE's startup graph. A missing absolute `-agentpath` stopped the VM with code 1 and the native `DosLoadModule` error. The Win32 PSAPI, DbgHelp, Winsock, large-page privilege and scheduler-resolution loaders remain outside the native Core selection. Dynamic fallback evidence manifest SHA-256 `55eef15e0a24bf063184d00ed290d0010effd5e44da30d4ee20348709b4e3342`. [HotSpot loader](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [Optional disassembler](../../openjdk/hotspot/src/share/vm/compiler/disassembler.cpp)

#### Native OS/2 headers

The native profile now gets DOS declarations from kLIBC's `os2.h`. The OS/2 runtime and `ThreadCritical` use the native names directly. The mixed Windows translation unit uses namespace-qualified kLIBC declarations and aliases its existing OS/2 references to the native types and constants. The FS helpers install the documented 32-bit TIB selector for DOS calls and restore the caller's selector. The hybrid keeps its existing wrappers in the shared Windows source and retains the compatibility event mirror. The native sources no longer include `os2wrap2.h` or `os2sel.h`. The build still needs the Windows headers for the remaining shared Windows source and diagnostic context adapter.

The ArcaOS candidate SHA-256 is `fbb2cfebd64da8f8140eb4e11d2e8f4faf58b027301455acd494ea0e73101806`. The Python LX audit recorded 253 unchanged exports and zero Odin targets. The Python campaign recorded 17 native passes and the expected mandatory-fence rejection, plus three passing hybrid cases. The hybrid retained 253 exports and 99 distinct Odin targets. The native and hybrid report hashes are `4637fa5f9243d2a246eea4d5d37dbd6a74816d493da5bce633ba482c916d197a` and `ce21986200b2ed4366ae0ffdb1718b43353227ea50c9f379cc6b60ceb0fa4422`. [Audit and campaign tools](../../tools/f2/README.md)

The strict loader scenario was packaged as a read-only ISO with the exact candidate and verified native runtime copies. OldPC accepted the ISO in its existing optical drive. Its headless desktop did not provide an executable command session during the attempt. SSH was left as found and the original optical medium was restored. The strict loader scenario still requires an OS/2 session whose effective search cannot resolve Odin. The physical host's global configuration was untouched.

#### Permanent native test VM evaluation

The local VirtualBox inventory contains one registered guest, an eComStation installation used for EclipseOS2. The host advertises an ArcaOS x86 guest profile and has free storage for a separate test disk. No working ArcaOS virtual disk was identified in that inventory. The physical ArcaOS host remains the build and regression reference.

The owner prefers a fresh ArcaOS installation in a separate VM for the persistent guest. A full clone of a suitable ArcaOS installation is an alternative. For either option, preserve the native OS/2 and kLIBC runtime, mount the test inputs on read-only media or a verified share, and record the system and process loader paths. The Odin probes must report module absent and the positive LX load must pass on the same guest. Preserve that tested guest state as the baseline for later native runtime work. The eComStation guest remains available as a tooling control.

[F2 closure report](F2-closure-report.md)
