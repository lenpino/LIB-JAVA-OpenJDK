# F2 · High-resolution timing as an independent service

`QueryPerformanceCounter` and `QueryPerformanceFrequency` in Odin 0.8.9 forward to `DosTmrQueryTime` and `DosTmrQueryFreq`. The verified route offers a small native substitution for elapsed timing once the HotSpot call boundary is checked. It is independent of process ownership, Odin DLL detach and the kernel TID wait. HotSpot uses these calls for elapsed counters and Java `System.nanoTime`. Its wall clock and thread CPU-time paths have separate contracts. [HotSpot elapsed time](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp#L737) · [HotSpot high-resolution Java time](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp#L939)

The [isolated probe](../../test/f2/high-resolution-clock.c) ran on physical OS/2 4.50 revision 14.103 with GCC 4.5.2, the approved kLIBC runtime and the pinned Odin 0.8.9. IBM CP1 and Toolkit `BSEDOS.H` and `OS2DEF.H` define the frequency and the two 32-bit halves of the native count. The LX audit verified the direct 32-bit `DOSCALLS` imports at ordinals 362 and 363. Odin's comparison imports were `KERNEL32` ordinals 564 and 565. Odin source `src/kernel32/hmdevio.cpp` confirms that both wrappers expose the same native values on success.

- Both frequency queries returned 1,193,167 ticks per second.
- Three kLIBC workers made 10,000 comparisons each. Every Odin count fell between the direct native readings taken immediately before and after it. The sampled native comparisons showed no regressions.
- The elapsed counter advanced by the equivalent of 118 ms across a requested 100 ms sleep. The spread across worker brackets includes scheduling delays and is distinct from syscall overhead.

This verifies equivalence on the measured path. The installed toolkit notes that the native counter can stall or step backward with an active `TIMER0$` client, a system state outside this run. CPU-time accounting and priority are separate. Odin's priority setter updates the TEB's cached Win32 priority after the native call, and its getter reads that cache. Any future native priority path must preserve compatibility for Odin-owned workers that still use it.

| Verified artifact | SHA-256 |
|---|---|
| Build log | `4cdb2cc7a9a170e6721034bfec574b89aa981f657669e2f9c1d26d7e30648a26` |
| Executable | `3673548e40b8d6d6f1ac631690c53118d4a762143f3341723c0f18d565645e4e` |
| Probe log | `9e26ec2d63358173bf4f38154ef621175f000b643305ac75aed36c17ac4a8a27` |

## Integrated HotSpot Core

The Core now calls 32-bit `DosTmrQueryFreq` and `DosTmrQueryTime` directly. Each call switches to the native OS/2 FS selector through the existing OS/2 selector helpers and restores the caller's selector before proceeding. Other HotSpot variants keep their existing timer path. The LX audit found `DOSCALLS` ordinals 362 and 363 in the integrated image. The Odin performance counter and frequency imports are absent from that image. [Core implementation](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp#L737)

The first successful native reading establishes the origin for elapsed counters. The existing Java nanosecond conversion uses the full native count and its frequency. If initialization cannot obtain a valid frequency and first sample, the existing wall-clock route supplies the elapsed counter and Java time. A later sample failure projects elapsed wall time from the initialization snapshot into the published native origin and scale. JVMTI describes the possible forward and backward jumps on Core, since a wall-clock adjustment or a source transition can change a projected reading. The interrupt mutex and the CPU-time and priority paths retain their respective contracts.

On physical ArcaOS 14.103, two separate builds injected 535 at frequency initialization and 536 after the first native count. Both preserved FS across the DOS call with entry, in-call and restored selector `0x150b` in the instrumented HotSpot startup. The production binary uses the same save and restore sequence for mixed entry contexts. The startup-failure build exposed the wall-clock origin and measured 270 ms elapsed against 270 ms of wall time. The sample-failure build retained the native origin and measured 269 ms against 270 ms of wall time. Both builds completed 40,000 Java worker samples, and the original candidate was restored by hash afterward. [Timing regression fixture](../../test/f2/ClockContract.java)

Three runs with the reference measured 227, 251 and 214 ms of monotonic elapsed time against 280, 250 and 270 ms of wall time. Three runs with the candidate measured 214, 253 and 205 ms against 270, 250 and 270 ms of wall time. Both exhibit a spread between the hardware counter and wall time in this workload. Each run passed the conversion and 40,000 worker sample checks. The isolated raw-counter comparison above establishes agreement at the tick level.

The accumulated matrix passed both on the approved interrupt/shutdown reference and on the candidate. It included private heap commitment and shrink, stack guard recovery, Java SMP and Serial GC, interrupt events, GA5 subprocess interruption, JVMTI state, sequential external JNI attach/detach and normal shutdown. The candidate also passed LX load/unload, JNI calls and both fast and slow field access paths. F2-003, F2-005, F2-006, G1 and CDS retain their existing dispositions. [Issue register](../incidencias.md)

| Verified integration artifact | SHA-256 |
|---|---|
| Core reference JVM | `7e9806ae6bbdcb33c380a2cebc41732fc83dc0619d64f84dab1fda8952287b7b` |
| Native timing candidate JVM | `2b84bf989a30e93d4190c74c481533a2613d6e8fc63ebf2cd4401b2f3eedaba3` |
| Candidate build log | `12516fff662d23fc877dd0b8d529bdc9132dc2ec1c1a6bb7e775723a663d40bd` |
| Reference regression log | `033572978b77dcb57e4ac869d5150e0f4087b23f7a994466b72cbd4847d1ebc8` |
| Candidate regression log | `13d950485d585a200dce79427075e0fc2e4630fe2af4558ba13e33249c7f41de` |
| Event and GA5 process wait log, identical for both | `abad701347b8ca97fc05a5c5e499851312ff909f8efc09f5a66b7d4a456315c6` |
| Candidate JNI and JVMTI log | `57902caa1073a9c9e04cd7aa9c5930f77e78f668ac3567d0458aa116aae44c8a` |
| Candidate LX load and unload log | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |
| Candidate fast JNI log | `ff168509921c30c8b348e50b163f8b53214746eb175fef66721ea7512f15caf7` |
| Candidate slow JNI log | `aec5612839d1f5340aab309acdddf789afce284bc763ca42a081f9a1d8f72ea3` |
| Startup failure injection log | `64fd5f6fa47e8938ff705e596bbf4146128f45847dbd7f26fbb595e5ff7feb8c` |
| Later sample failure injection log | `037208754fd2d4078bf344653b155f9a20a5f24bb77003e845bbdccfc8376da6` |
| Reference focused timing runs, in execution order | `29943ee3b86e5eeef9665272cb9765a2915be8d640cb336928e918154d2dd4fb`, `12b8eb9abc81b3007cd460beadea22ef183c93f97a8066e3bf22203519682377`, `b56c4e9f6210f9786829d53922227e7286ddb91ea3bdc504f344386452f71383` |
| Candidate focused timing runs, in execution order | `b56c4e9f6210f9786829d53922227e7286ddb91ea3bdc504f344386452f71383`, `ad6ddf3fc9b25d3c7ac4088dc8e8248857d4a14eecda8a32f9781232ba549330`, `e0c4167c66d78523988507ef60f450fa86edc150ebae40542633811813d58236` |

## Per-thread CPU accounting follow-up

The native HotSpot work resumed after the [ProcessImpl wait increment](F2-process-identity-and-wait.md#integrated-wait-with-odin-process-ownership). The historical GA5 and hybrid Core JREs reported thread CPU time unavailable through `ThreadMXBean`. A native probe used the kLIBC `os2emx.h` layouts to query `DosQuerySysState(QS_PROCESS)` for its own PID and identify each worker by its live TID. The workers remained gated until after the final read. The idle worker blocked for 1,600 ms and the busy control executed a volatile computation over the same interval. ArcaOS 14.103 returned zero `QSTREC.usertime` and `systime` before and after for both. The counters in this configuration cannot establish elapsed CPU time for the waiter or serve as the HotSpot backend. Historical reports describe the same observation on SMP. IBM `DosPerfSysCall` documents processor-wide, rather than per-thread, utilization counters. [Native probe](../../test/f2/thread-cpu-accounting.c) · [SMP report](https://groups.google.com/g/comp.os.os2.programmer.porting/c/3aFYCzul50s) · [DosPerfSysCall](https://www.edm2.com/index.php/DosPerfSysCall)

Priority stays with thread ownership. The owner approved retaining Odin's setter and getter during coexistence and revisiting priority with the native thread lifecycle. [Thread priority contract](../especificaciones/F2-native-thread-lifecycle.md#thread-priority-contract)

The CPU probe was built with GCC 4.5.2 using `-std=gnu99 -Wall -Wextra -Werror -O2 -Zomf`.

| CPU accounting artifact | SHA-256 |
|---|---|
| Native executable | `f4bd5612205c8453d5a4fe00fb498dbd24e2c8a6357a65b288465e4d1b879c16` |
| Idle and busy control log | `e229ef23824c16d85b79e6c62c874d82a25743483d3c23c5cf63f5df9ec433f6` |

## Noninterruptible delays in Core

Odin 0.8.9 `src/kernel32/thread.cpp` forwards `Sleep` to `OSLibDosSleep` in `oslibdos.cpp`. That implementation invokes `DosSleep` and discards its result. IBM CP1 defines the milliseconds and clock-tick rounding, and Toolkit `BSEORD.H` identifies the 32-bit entry as DOSCALLS ordinal 229. Core now routes the noninterruptible sleep branch, the repeated delay in `os::infinite_sleep`, and the startup diagnostic pause directly through that entry. Each call restores native OS/2 FS for the call and restores the caller's selector afterward. The path forwards the original interval and discards the native result, matching Odin's wrapper. The interruptible event path and Odin's multimedia timer resolution operations remain in place. [Core source](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [IBM Control Program Guide](https://www.edm2.com/index.php/CPGuide_-_Timers) · [Odin 0.8.9 source](https://svn.netlabs.org/repos/odin32/tags/0.8.9/)

Compared with the native-clock reference, the candidate LX image preserves all 253 export name and ordinal pairs and the set of imported modules. The three `KERNEL32` ordinal 679 fixups (`Sleep`) are gone. The number of DOSCALLS ordinal 229 fixups increases from one to four.

The incremental Core build finished in 9.07 seconds on physical ArcaOS 14.103. The two JVMs ran against the same isolated JRE with the F2 `ProcessImpl` wait increment, using `-client -Xint -Xms8m -Xmx64m`. With `-XX:-ConvertSleepToYield -XX:+ConvertYieldToSleep`, the eight converted `Thread.sleep(0)` and `Thread.yield()` calls took 191 ms on the reference and 198 ms on the candidate. The fixture also verified that converted yield preserves a pending Java interrupt. The startup pause held both JVMs until the test controller removed the diagnostic file, after which the Java main class ran. No fatal-error path was injected for `os::infinite_sleep`. [Converted delay fixture](../../test/f2/NativeDelay.java)

Both JVMs passed 128 interruption rounds, normal shutdown, SMP, stack overflow, Serial heap commitment and shrink, Parallel GC and CMS. The `ProcessImpl` suite passed all 12 rounds with exit codes 37 and 127 for natural exit and destroy and retained the process handle across forced GC and finalization. [Thread services](../../test/f2/ThreadServices.java) · [Process wait](../../test/f2/ProcessWait.java)

| Native delay artifact | SHA-256 |
|---|---|
| Native-clock reference JVM | `2b84bf989a30e93d4190c74c481533a2613d6e8fc63ebf2cd4401b2f3eedaba3` |
| Candidate JVM | `3de52ee23ef1c2f886ebeaccae7230b59b1eabd4073953bf012368bb47e830dc` |
| Candidate build log | `12516fff662d23fc877dd0b8d529bdc9132dc2ec1c1a6bb7e775723a663d40bd` |
| Reference regression log | `edfe39333e0c4529e498e7607de04ec628b9e6c1057a8c851b671032e6359494` |
| Candidate regression log | `ed71323706335a2acc054f0cac5288a8364311c803d1522277d30328443a57e0` |

## Delay edge cases and scheduler yield

The approved noninterruptible path and both Core scheduler-yield entry points now share `os2_delay`. Both scheduler paths retain a 1 ms request. IBM CP1 distinguishes zero, which yields the current time slice to equal or higher priorities, from 1 ms, which also gives lower-priority ready threads an opportunity. `NakedYield` still reports success from the native return value. The noninterruptible path discards the result as Odin `Sleep` did. [Shared delay adapter](../../openjdk/hotspot/src/os/os2/vm/os2_delay.hpp) · [Core scheduler source](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [IBM Control Program Guide](https://www.edm2.com/index.php/CPGuide_-_Program_Execution_Control)

The [delay contract probe](../../test/f2/delay-contract.cpp) compared direct DOSCALLS and Odin 0.8.9 on ArcaOS 14.103. Both zero-duration calls returned in the same millisecond-clock tick. A controller waited for its own child to register a signal-exception handler and post a ready event before issuing `XCPT_SIGNAL_INTR`. Both paths returned early from a 2,500 ms request, the direct path in 152 ms and Odin in 155 ms. The direct path returned `322` (`ERROR_TS_WAKEUP`) and restored the saved FS. The Odin path returned through its `void` interface. Earlier self-directed and child-to-parent attempts returned `1` and `205` respectively from signal delivery and completed the normal finite delay.

Both paths also entered a wait using the all-ones 32-bit interval and remained blocked until the external 12-second watchdog expired. This establishes bounded agreement for the maximum input. The existing HotSpot `os::infinite_sleep()` instead repeats 100,000 ms waits, including when an individual call returns early. The secondary-reporter case is scheduled in the [fatal-error validation matrix](../especificaciones/F2-hotspot-core.md#fatal-error-validation).

### FS selector contract

The shared adapter depends on the 32-bit OS/2 TIB selector convention. Each caller must enter with a valid caller-specific FS selector. The pinned Odin SDK's `RestoreOS2FS` saves that selector and installs native selector `0x150b`; `SetFS` restores the saved value after `DosSleep` returns. This applies to success and error returns, including `ERROR_TS_WAKEUP`. The direct probe used valid data selector `0x0053` as a synthetic caller FS and verified restoration after zero-duration and early-return waits. The adapter has no cleanup hook for nonlocal exception unwinding, so callers must not bypass its return path while native FS is installed. No other Odin runtime state is established by this helper. [Adapter](../../openjdk/hotspot/src/os/os2/vm/os2_delay.hpp) · [Odin 0.8.9 source](https://svn.netlabs.org/repos/odin32/tags/0.8.9/)

The probe did not validate the fatal-error use of `os::infinite_sleep()`. That function currently repeats finite 100,000 ms requests, including after early returns. Its two-reporter validation remains in the fatal-error matrix and is independent of closing this delay and scheduler-yield increment.

The incremental Core build completed in 10.48 seconds. It preserves all 253 LX export name and ordinal pairs and the imported modules and entry points of the approved delay Core. Direct DOSCALLS ordinal 229 fixups increase from four to five. The initial reference SMP run reported an intermittent guard-page fault. Both the reference retry and the scheduler candidate passed the full matrix on the same isolated JRE and VM flags. This covered converted yield and zero sleep, ordinary yield in the interruption suite, startup pause, shutdown, SMP, stack recovery, Serial heap commitment, Parallel GC, CMS and the existing `ProcessImpl` regression. F2-008 remains open and is a required antecedent for the later migration and acceptance of exception handling and stack guards; independent Core services can proceed. [F2-008](../incidencias.md#f2-008--intermittent-guard-page-exception-in-the-smp-control)

| Delay contract artifact | SHA-256 |
|---|---|
| Probe executable | `e5dc9fb6d3dd05e9576338c20eea3f17c8b333f87fa9eedb798d3b1b791e23e6` |
| Zero request logs, direct and Odin | `e418a12f53eecc41e99e54250dafa589ca611b7616513a7b92ae425532046b9b`, `fe4f79034c44ad114711337cb3215287d9cb07c51b046b6f370472affc629194` |
| Early wake logs, direct and Odin | `8fbc90e27ccae17dec38e8aedb3c387055b090f78c37deda9cbbdcd0857d7870`, `f9df3607f62f94933e0da6357a4c452939f8a63859cc864c5b9be82dd38aa6a6` |
| Maximum request logs, direct and Odin | `ff38144112283dea5207c2ff84d41a61451bf217bb23bc46d8dc6d508ef25bdc`, `e0ada7401cb0477abc803f07c4af353d120fc173ead2d7603244b618a3f9dc6a` |
| Scheduler candidate JVM | `c5eab3f652c00e3b6090f05607962c096f49f368198d28c73470be5001af2ec1` |
| Scheduler candidate build log | `ef5caae706b8f560fe1eb59500fd11b301664a693298b1b4c8fcd090290afd4c` |
| First reference log and fatal report | `dafa350a2230716eeab54819cff28119c503e1516e22cbfb5df8a547664bf783`, `37e4aeb8c9c874c742c0bcebbeb54d656d029b774b6619e85a6ea4783b6d210d` |

## Local time in thread dumps

**Status** · Closed within the approved thread-dump timestamp scope. The owner kept the clock-call failure test pending.

Core obtains the local date and time in `os::local_time_string` from `DosGetDateTime`. IBM CP1 documents this call and CP2 defines the fields of `DATETIME`. The Core installs native OS/2 FS for the call, restores the caller's selector, and renders the returned fields in the existing `yyyy-MM-dd HH:mm:ss` format. An unsuccessful call prints `Local time unavailable`. The thread dump uses whole seconds. The Java wall clock, elapsed clock and process accounting have separate call paths. [Core implementation](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp) · [Thread dump caller](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp#L3966) · [IBM CP1](https://www.edm2.com/index.php/DosGetDateTime)

The incremental build took 8.81 seconds on physical ArcaOS 14.103 with GCC 4.5.2, kLIBC and Odin 0.8.9. The LX audit matches all 253 export names and ordinals and all imported modules. The import change is the removal of `KERNEL32` ordinal 341 (`GetLocalTime`) and addition of `DOSCALLS` ordinal 230 (`DosGetDateTime`, Toolkit `BSEORD.H`). Both Odin priority imports are present. [Odin export definition](https://svn.netlabs.org/repos/odin32/tags/0.8.9/src/kernel32/kernel32.def)

In the same isolated JRE, both JVMs passed with `-client -Xint -Xms8m -Xmx64m`. A JNI fixture resolved and invoked the existing `JVM_DumpAllStacks` export from a running Java process. It logged an OS/2 local timestamp immediately before and after invocation. For each image, the first line of the dump matched both reference readings to the second, and the process continued into Java and exited successfully. The regression also covered converted delays, startup pause, interrupts, shutdown, SMP, stack overflow, heap commitment, Parallel GC, CMS and the existing subprocess wait. [JVM dump export](../../openjdk/hotspot/src/share/vm/prims/jvm.cpp#L2997)

| Artifact | SHA-256 |
|---|---|
| Scheduler-yield control | `c5eab3f652c00e3b6090f05607962c096f49f368198d28c73470be5001af2ec1` |
| Local-time candidate | `ff1f1a8e17182c0408ce78c24f158cd879e43e5a55663d12f1e2fc2227a48a96` |
| Control dump and regression log | `e59d1ec9dd1e6b1ad3fa0d24f52ab8d130a3dbc7529b5766af42d4a34b678bc3` |
| Candidate dump and regression log | `5a37f8ac2b026a1247e9dd8857c9a0a6bac974b0e797bbda707936f536a21f88` |

### Pending clock-call failure test

Keep time acquisition best effort. In the current source, the caller's FS is restored before the return code is checked. A nonzero result formats `Local time unavailable` in the caller's buffer and returns without reading the date fields. `Threads::print_on` prints that line and continues through the full diagnostic. [Clock error path](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp#L1055) · [Thread dump continuation](../../openjdk/hotspot/src/share/vm/runtime/thread.cpp#L3966)

In an isolated test build, substitute a controlled nonzero return for the date query at the same FS boundary and leave the output structure unwritten. Invoke `JVM_DumpAllStacks` using the same JNI fixture. Verify restoration of the saved FS, the placeholder followed by the full thread dump and expected thread records, a return to Java and a successful process exit. Compare with the successful-query control and record the build and both logs. Keep the failure injection in the test build.
| Passing reference and candidate regressions | `cbcffcad998a3ef1c8269dd9d01d36ce71ef60b9ed2bc2e815462838b02efb5d`, `4f9863aa24d10c3c7d45e9a71706a1fe8e6c0f2bbdab51240f0195c32da7f2f1` |
