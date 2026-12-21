# F2 · Subprocess identity, launcher failure and interruptible wait

## Termination identity

IBM CP1 defines a specific-child `DosWaitChild(DCWA_PROCESS, DCWW_NOWAIT)`. It either returns a terminal record and consumes it, reports that the child is still running, or returns an error. It provides no documented reservation or handle to transfer into the next call. `DosKillProcess(DKP_PROCESS)` accepts any process PID. The narrower caller relationship documented for `DKP_PROCESSTREE` comes with descendant termination, which would change `Process.destroy()`. A helper can serialize its own wait and destroy decisions. The kernel can still end the payload naturally between those decisions and a numeric kill.

IBM CP1 explicitly describes `ERROR_ZOMBIE_PROCESS` for an ended process whose parent has yet to collect the result. The IBM reference gives the same description in the original OS/2 2.0 API. The documented outcome establishes a zombie case. It does not specify how long the allocator excludes that PID or how the target is pinned between lookup and delivery. `DosVerifyPidTid` resolves numeric identifiers at the instant of the query. A second check, poll or shorter interval leaves the observation-to-action gap. [IBM Control Program Programming Reference, `DosKillProcess`](https://bitsavers.trailing-edge.com/pdf/ibm/pc/os2/OS2_2.x/IBM_OS2_2.0_Technical_Library_1992/S10G-6263-00_OS2_2.0_Control_Program_Programming_Reference_199203.pdf#page=160)

The ArcaOS 14.103 probe synchronizes the original child behind a shared event, observes it while live, releases it to exit naturally, and leaves its result uncollected while a separate process launches and reaps its own children. It records comparisons with an already retired control PID. The probe sends no numeric termination requests. In the completed short run, the independent parent launched 256 children. No repeat of the retained PID or of the released positive control was observed. The original result remained reason 0 and code 37. [Native probe](../../test/f2/process-pid-identity.c)

The log recovered after the owner rebooted ArcaOS records a wrap in assigned PIDs between samples 45,056 and 47,104. At the last progress sample, child 61,440 received PID 14,892. The fixture then rejected a churn child's result and the controller returned 1 before it could collect the original child. The mismatched raw fields were absent from this version's diagnostic. Neither the released control PID 18,646 nor the retained PID 18,647 was reported as reused. This shows a wrap and leaves the identity requirement open. The owner observed that the kLIBC-based SSH service stopped operating during the run. The reason for the unexpected child result and the mechanism of the SSH failure remain unverified. Suspend high-volume churn on the physical regression system. The fixture has pacing, a time limit and a read-only `DosVerifyPidTid` observation for controlled runs. [Regression host incident](../incidencias.md#f2-007--ssh-loss-during-the-pid-stress-probe)

Accept arbitrary-payload destruction only with an identity-bound operation or authoritative evidence that the kernel reserves this exact PID through every relevant termination and collection path. Retain the raw native reason and result fields, including normal `(0, 37)`, the measured post-destroy `(0, 127)`, and the earlier forced case `(3, 0)`. A synthetic Java status in place of these observations would obscure the distinction between natural exit and a successful destroy request. [Prior native and GA5 results](F2-process-launch-ownership.md#payload-and-java-contract-results)

## kLIBC and other alternatives

The installed LIBCN0 image exports `__std_kill` and `___libc_Back_signalSendPid`. Its positive-PID path calls the latter, and the target branch has imports for `DosVerifyPidTid` and `DosKillProcess`. The referenced LIBC Next source queues supported signals by numeric PID in its own process database. On the native fallback, after separate numeric verification, SIGKILL calls `DosKillProcess(DKP_PROCESS, pid)`. This is a concrete reason to keep the same identity acceptance criterion for a kLIBC helper. A C runtime record and a successful `waitpid` do not supply an identity-bound termination API for arbitrary OS/2 executables. [LIBC Next signal source](https://github.com/bitwiseworks/libc/blob/a505565664ac43843f6cb5363755675f2f9c16c1/src/emx/src/lib/sys/signals.c#L2071) · [LIBC Next process database](https://github.com/bitwiseworks/libc/blob/a505565664ac43843f6cb5363755675f2f9c16c1/src/emx/src/lib/sys/sharedpm.c#L1781)

The tested kLIBC `posix_spawn` file actions temporarily change a parent standard handle. That change can be isolated inside a helper to address descriptor handling. LIBCx `spawn2` documents selective inheritance via `P_2_XREDIR` and child-local setup via `P_2_THREADSAFE`, which uses an intermediate process. This is a candidate for simplifying bootstrap descriptor transfer if the additional library is accepted and its behavior is verified. Its asynchronous interface returns a numeric PID, and in thread-safe mode recent versions return the final grandchild PID and rely on LIBCx's wait support. This leaves the destruction identity requirement open. OS/2 debugging facilities change exception processing and startup and exit behavior. Session termination changes the ownership and termination scope. [Existing kLIBC launch observations](F2-processimpl-probes.md#launch-ownership-and-destruction) · [LIBCx spawn interface](https://github.com/bitwiseworks/libcx/blob/master/src/spawn/libcx/spawn2.h)

## Channel association and loss of an owner

An OS/2 queue supplies stronger bootstrap evidence than a PID written into a named pipe. IBM CP1 describes the queue owner returned by `DosOpenQueue`, and the kernel-populated writer PID in `REQUESTDATA` returned by `DosReadQueue`. In the short ArcaOS probe, the second process supplied the expected helper PID 18250 as its ordinary message data. The kernel reported sender 18251. After the gate opened, the expected process sent its own message and the kernel identified it as 18250. Both writers independently verified the controller PID returned when opening the queue. The queue checks are candidates for binding the startup control exchange to the launched helper. Stream association must still bind the actual connected endpoint to that exchange. Pipe names, a public role marker or an independently reported PID prove only cooperative matching. The queue is a separate mechanism and does not solve the process termination race. [Queue probe](../../test/f2/process-pid-identity.c) · [Prior named-channel tests](F2-process-launch-ownership.md#ownership-failure-and-release)

| Case | Required disposition |
|---|---|
| Failed startup before a payload exists | Reject publication, collect the helper and retire partial channels. The prior ArcaOS run verified missing executable and missing or crossed streams. |
| Unexpected helper exit before payload creation | Observe helper exit plus loss of its status channel, report startup failure and retire the channels. The helper code is an infrastructure result. |
| Unexpected helper exit after creation but before startup confirmation | Treat startup as failed or indeterminate when no valid startup record arrived. A payload may remain alive. EOF on the helper's status channel cannot stand in for payload completion. Preserve the discrepancy as a failure and avoid a numeric kill based on the last reported PID. |
| Intentional controller close before start | Cancel publication and retire partial endpoints. This is a protocol cancellation and can be distinguished from unexpected helper death. |
| Intentional controller close after start | Releasing the Java controller abandons the process observation. The helper should continue to own and reap the payload without an implicit kill. A controller that keeps its status reader can still receive the raw terminal result. |
| Completion delivered before normal helper exit | Keep the cached payload result and collect the helper separately. A second destroy remains idempotent. |

All four cases passed on physical ArcaOS after the owner restored SSH. Unexpected launcher exit before payload creation left no payload. Unexpected launcher exit after creation closed the status connection before a startup record was delivered. The controller reaped the launcher, then received a reply from the still-running payload through its data channel. A cooperative command released that payload, and no launcher-supplied terminal status was available. Intentional controller close before startup left no payload. Intentional controller close after startup, with the status reader still attached, let the launcher reap the child and return its natural result. The fixture reclaimed the channels after each case. This covers deliberate closure of the command channel and does not simulate the simultaneous loss of every controller endpoint. [Launcher fixture](../../test/f2/process-launch-owner.c)

## Recommended independent F2 increment

Prototype only the interruptible wait change in the Core JDK. Keep GA5 process creation, waiting for Odin's process object, destruction, result retrieval and stream ownership with Odin. The wrapper waits in bounded slices on the original process handle and checks Java interruption before and after each wait and immediately before using the terminal result. This preserves interruption even when completion is already observable. It eliminates this caller's need to combine two foreign handles. Keep the current borrowed `JVM_GetThreadInterruptEvent` export for GA5. Audit remaining users of that export and compare import tables before retiring the mirrored event from any native-only profile.

The isolated JNI bridge used a 20 ms requested slice and imported Odin `WaitForSingleObject` and `GetLastError`. It had no JVM interrupt-event import. On the current Core with GA5 `java.dll`, both the original and bridge paths passed preexisting interruption, interruption while two other waiters remained active, natural exit code 37 for both waiters, cached terminal status and interruption after completion. The observed cancel latency in this single run was 0 ms for GA5 and 31 ms for the bridge. It reflects scheduling and timer granularity and is not a hard latency bound. The probe uses reflection only to reach the existing Odin handle. A product change would use the existing instance field directly. [Java wait fixture](../../test/f2/ProcessWaitBridge.java) · [JNI wait fixture](../../test/f2/process-wait-bridge.c)

The wait-only increment can decouple an F2 dependency without taking ownership of arbitrary processes. The complete named-pipe backend remains gated on verified destruction identity and ownership recovery. No change to the final HotSpot safepoint is involved.

## Evidence

| Verified artifact | SHA-256 |
|---|---|
| Initial PID and queue executable | `5a873fbb12423a4f2f20bd72fc7113cc85514eeda15e2a4f06c652673f9a6be0` |
| Completed 256-child PID and queue log | `9e05a9d2b8df95a0953011cab82731dee826504505f8edfcecbb16b1383b4f22` |
| High-volume PID log recovered after reboot | `6685501cc6855cff44d39a00da1cf2dcba7be335a053328caba6436e36897356` |
| Launcher-loss probe executable | `e15d7a3ca63f20eaa786302e209836303264901c563657857f16df8cbc459b9b` |
| Launcher-loss payload executable | `6bb2b3fcf21b9af54310d19a30d1ba76cc342b05af50854524dbf83c6a08d43b` |
| Four launcher-loss and controller-close cases | `553bea0091d44324ab6ccd1f3c58be41dd083ec996892709ce53f3b7b28e4c0f` |
| Installed LIBCN0 image | `bdfead400fb6e8a4ac317c37c84dd1ee7edcb908fc2a446e5910dd78aa091f45` |
| Single-handle wait JNI library | `28b1a849f788397e38eee9d478ecf82ba72d2ab62ea30ea353ea3ecc271be8b0` |
| GA5 and single-handle wait log | `47dc1120c2ff9dbaa8f1062b0015d8e167ed7adb024fe8889214b124eb3c7d86` |

## Approved scope and follow-up on ArcaOS

The owner approved the isolated results and retained named pipes as the candidate transport. Keep PID-based destruction gated on either an identity-bound operation or a supported guarantee covering natural exit, every consumer of the native result, PID reuse and the kernel's lookup and termination sequence. In the 16-launch confirmation, `DosVerifyPidTid` returned `303` after natural exit and the parent subsequently collected `(0, 37)`. Neither test PID was seen again, and no kill was issued. A future isolated churn run needs both observed reuse of a released control PID and the original child's separately verified terminal record. It can falsify an assumed lifetime rule. Acceptance still needs authoritative support for the applicable launch and exit paths. The follow-up did not repeat high-volume churn on the physical system.

### kLIBC can consume a directly launched child's result

In the pinned kLIBC source, the wait worker calls `DosWaitChild` with PID zero. It stores translated completion records and can replace details with those from kLIBC's shared process database. This means serializing explicit calls in the launcher is insufficient if the same process also starts kLIBC's background reaper. [LIBC Next wait worker](https://github.com/bitwiseworks/libc/blob/a505565664ac43843f6cb5363755675f2f9c16c1/src/emx/src/lib/sys/b_processWait.c#L316)

On ArcaOS 14.103, the isolated fixture first launched a child with `DosExecPgm` and collected `(0, 4660)` through `DosWaitChild`. It then started and held a separate `posix_spawn` child while repeating the direct DOS launch. This time `waitpid` returned the directly launched PID and exit status `0`, and subsequent `DosWaitChild` for that PID returned `128` (`ERROR_WAIT_NO_CHILDREN`). The held kLIBC child retained its own intended exit code `37`. An initial run without a held kLIBC child failed to establish the observation. A first held-child run rejected `0` because the fixture expected a low-byte truncation to `52`. The final run initialized the status to a sentinel, checked reaper ownership independently from the value, and reproduced `0`. The mechanism that produced that particular POSIX status was not traced. Keep a single wait backend per launcher and preserve the original DOS result before any translation. [Mixed ownership fixture](../../test/f2/process-pid-identity.c)

### Associate the connected channels with the helper

The follow-up joined the queue and pipe probes. Before allowing spawn, the controller compared a word transferred on each actual connected pipe with a scalar report whose `REQUESTDATA.pid` OS/2 attributed to the launched helper. The helper checked the queue owner's PID returned by `DosOpenQueue`. The exchange ran in the correct direction for all five channels. Both sides retained the same pipe instances through validation and launch. An independent process submitted a copy of the expected word and the controller rejected it by sender PID. With an incorrect stderr word in the helper's queue report, the controller withheld spawn, collected the helper and retired the endpoints. The accepted case launched the payload and transferred all three data streams. [Association fixture](../../test/f2/process-launch-owner.c) · [IBM Control Program Guide, queues](https://www.edm2.com/index.php/CPGuide_-_Queues)

The fixture uses predictable words and the independent sender writes to the queue only. Production association still needs fresh per-launch, per-endpoint values, a binding to the expected helper instance, and a test where a different process actually takes a pipe connection. Validate the agreed local peer boundary before treating the exchange as sufficient. Release all endpoints if association fails and never accept a reconnect under an earlier association.

### Distinguish disappearance from normal release

All six disappearance cases returned zero on ArcaOS 14.103. The new post-publication case collected the failed launcher and observed status EOF, then exchanged data with the still-live payload and let it exit cooperatively. Startup had succeeded, but the payload's terminal result was unavailable. The new complete-release case closed all five controller endpoints, with stdin last. The cooperative payload exited on stdin EOF, the helper collected raw `(0, 37)` once and handled the failure to send it to the closed status pipe. This case proves deliberate endpoint release with a cooperative child. An actual controller crash and production policy for a noncooperative child remain outside this run. [Launcher fixture](../../test/f2/process-launch-owner.c) · [Payload fixture](../../test/f2/process-contract-payload.c)

### Preserve Odin ownership for the wait-only increment

The expanded Java comparison passed for two simultaneous waiters after a third waiter was interrupted and cleared its interrupt status. Both paths returned `37` on normal exit and `127` after Odin destroy. Both returned the same result after another destroy and honored a pending interrupt after completion. In this run the GA5 cancel measurement was `0 ms` for both cases. The 20 ms poll request measured `31 ms` for natural exit and `37 ms` in the destroy case. The bridge's LX fixups import Odin `KERNEL32` ordinals 340 and 723 (`GetLastError` and `WaitForSingleObject`) and have no JVM interrupt-event import. These results support a wait-only Core JDK increment while continuing to return Odin's process status. They do not establish a mapping for DOS `RESULTCODES`. [Java wait fixture](../../test/f2/ProcessWaitBridge.java)

The native fixtures used GCC 4.5.2 with `-std=gnu99 -Wall -Wextra -Werror -O2 -Zomf`. The Java fixture used GA5 `javac` and ran under the hybrid Core with GA5 `java.dll`. Transfers and retrieved artifacts were checked by SHA-256.

| Follow-up artifact | SHA-256 |
|---|---|
| Launcher build log | `43029b3b38b0590f0810bcb4e42df2aaa9d2df56417d87a6f5e1f4d7241ed7cb` |
| Launcher executable | `124b79b826f6ec71d701108ac9bd18928d2ea9be57d3430d980f45273a5f385c` |
| Launcher payload executable | `ab1353dce526b2ab383822c4554f5e0f403dd4b3cfffb83d0a59bf3932b1a1bd` |
| Six disappearance and release cases | `f94b4e6c87a8b81c1992e286793d7ade39085e4e8ff8dfc79e4f1e608acb2d01` |
| Channel association and rejection cases | `bbf3c7a97951dc9068ab0fd7618a5c3f1ddbc548ba3bfa4e60641c6002c32bdf` |
| Expanded GA5 and single-handle wait log | `011a1971441a56a9bf1693dbfb371341fc11fa783befa429688b8341d3e855db` |
| Expanded wait bridge DLL | `8850b2260d64ca039dba6d9f2ab112835bdd845c79dd6396c3e6a8c9fa3c7d53` |
| Mixed kLIBC and DOS ownership executable | `134da8a7456254fd998008d4e028fb078aef025607ae56a7b5e584fbafd5c4c6` |
| Mixed kLIBC and DOS ownership log | `5416f09541248b47e57f9eadaf31244df8fd755ea6b2fa9914cc6d8759897dc1` |
| Initial mixed ownership logs, without and with an active kLIBC child | `a34bfe8c33bfce251a00533354d1c9530af540145734e0408025de1c7bfbabbd`, `3b10151a6c2aa750027c981a9e626dee8c61e5123c0308311f5cc882d959166c` |
| Confirmation executable for both PID cases | `955e7a60a1fc13125c5bfe786fa9e49982218e80d458be16e94e6561729edaa8` |
| Repeated mixed kLIBC and DOS ownership log | `2545537965f617477e6a653d7919cf49b279b06119f89d0c55e81cb6bc64df20` |
| Bounded 16-launch PID retention log | `1cf6ad23d4b47b37bc508953501ef24c002399cbaf2082dc294a3de1aa9534db` |

## Integrated wait with Odin process ownership

OS/2 `ProcessImpl` uses `WaitForSingleObject` with a 20 ms timeout on the original Odin process handle. It obtains the current Java thread once and observes its interrupt bit before each blocking wait. A signaled handle returns immediately. On timeout the loop checks the bit again. The existing Java check clears a pending interrupt and throws `InterruptedException` before returning an exit code, including when the process is already complete. A wait error follows the existing JNI I/O error path. The Windows build retains its existing wait implementation. [Native wait](../../openjdk/jdk/src/windows/native/java/lang/ProcessImpl_md.c) · [Java wait and handle ownership](../../openjdk/jdk/src/windows/classes/java/lang/ProcessImpl.java)

The Java `ProcessImpl` owns the handle and its finalizer closes it. Wait, exit query and destroy receive the owner as their JNI instance receiver, keeping it live during each use of the handle. A wait timeout or interruption leaves that ownership intact. `destroy()` still requests Odin termination and each waiter retrieves the result through the existing exit query. The unmodified GA5 JDK continues using the historical JVM export and mirrored Odin event. The replacement OS/2 `java.dll` imports `WaitForSingleObject` and drops the imports of `JVM_GetThreadInterruptEvent` and `WaitForMultipleObjects`. All 316 export name and ordinal pairs and the imported module list match the clean F0 build. GA5 also has the same 316 export names. [GA5 dependency audit](F2-ga5-thread-dependencies.md)

The isolated build used GA5 `javac` and `javah`, GCC 4.5.2, and the F0 `java.dll` compile and link commands. It generated the JNI header from the updated class, rebuilt `ProcessImpl_md.obj`, and relinked the library with the remaining objects from clean F0. The isolated candidate JRE used that library, the recompiled `ProcessImpl` classes in its `rt.jar`, and the verified F2 native-clock Core JVM. This was a targeted build of the affected components. The historical and Core control JREs used unmodified GA5 classes and `java.dll`.

Physical ArcaOS 14.103 ran the three configurations with `-client -Xint -XX:+UseSerialGC -Xms8m -Xmx64m`. Each completed 12 rounds with three simultaneous waiters on a live child and one independently interrupted. They covered pending interruption before and after completion, natural exit `37`, Odin destroy `127`, repeated destroy, and forced GC and finalization during a wait. All three passed the stream, merge, early stream closure, failed launch, threads, SMP and Java subprocess regressions. [Process wait fixture](../../test/f2/ProcessWait.java) · [Stream and lifecycle fixture](../../test/f2/ProcessContract.java) · [Baseline fixture](../../test/regression/Baseline.java)

| Configuration | Observed interrupt latency in ms (min / median / max) |
|---|---|
| GA5 | `0 / 0 / 0` |
| Hybrid Core with GA5 JDK | `0 / 0 / 1` |
| Hybrid Core with updated ProcessImpl | `27 / 30 / 36` |
| GA5 Client JVM with updated ProcessImpl and C1 enabled | `24 / 30 / 34` |

The C1 run used a separate candidate JRE with a hash-verified historical GA5 Client `jvm.dll`, `-Xbatch -XX:CompileThreshold=12` and `-XX:+PrintCompilation`. It compiled `ProcessImpl.waitFor`, exercised the instance native, and passed the same 12 rounds and the forced-GC handle test. An earlier `-XXaltjvm` run resolved the historical classes as well and was excluded from candidate coverage.

The 20 ms interval is a blocking wait request. The observed latency includes timer granularity and scheduling. The first candidate run measured `25 / 30 / 38 ms`. Its baseline subprocess case lacked the required `Hello` fixture. The repeat compiled that fixture and verified the subprocess success markers. The idle waiter remained waiting for approximately 1.2 seconds. Thread CPU time is unavailable through the management API in these configurations, so this test did not quantify idle CPU consumption. The pinned Odin 0.8.9 `src/kernel32/handlemanager.cpp` forwards finite waits on this process handle to `O32_WaitForSingleObject`.

| Integrated wait artifact | SHA-256 |
|---|---|
| Candidate `java.dll` | `b278cdd1ec7855e7122a27867c1827b49b5d0ef9521f719ab07c267d5fe8353a` |
| Clean F0 `java.dll` | `26f97e34353d5f3ae744c980a829900813f6e04f285c119739e03eb2fd42fc60` |
| Candidate `rt.jar` | `a0726120ec586795b6fec281bd20af10e884e1bc74775946811d604144a4ec77` |
| Candidate `ProcessImpl.class` | `8fd442e8bf5bb92c5d4cba4358ad51c13005f7f09ddbb58e1e0c82d745389fe5` |
| Targeted build log | `6e1286bd0e671b2a1c1b2768cb742e38b821f310b60095935dce4e5fb6ccc796` |
| GA5 regression | `e7a6e3f92fb3d3e9651fdd227182deb4b887c4d7eddf897c48abe994b4dcee66` |
| Hybrid Core control regression | `29fb1cd15dc86d81d3409750aee31c0d8804484fbf0025a7ff5c8208502dbba5` |
| Hybrid Core candidate regression | `9cd9a67dee386fd3e3ad08fb5a5fec1a2cb6b5bb72803ddecf07c154f1fdb5e3` |
| Candidate on historical GA5 Client JVM with C1 | `0f64d383a1bd98e9348498a44452576443f63c472953165015b03ae3e3ff6acc` |
