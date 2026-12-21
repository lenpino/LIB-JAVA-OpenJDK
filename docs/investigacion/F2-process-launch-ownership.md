# F2 · Process launcher ownership and Java stream contracts

The DOS launcher remains a ProcessImpl candidate. This increment exercised an isolated controller, helper and payload with five named pipes, three for the standard streams and two for control and terminal status. The GA5 Java test exercised the current `ProcessBuilder` and `Process` on the same payload. The production ProcessImpl remains on the established GA5 path. [Named-pipe mechanism](F2-process-named-pipes.md) · [ProcessImpl proposal](../especificaciones/F2-native-processimpl.md)

## Ownership, failure and release

The controller creates private server endpoints before launching the helper. The helper independently reads its own PID and parent PID from the DOS process information block. Its response must match the PID returned by the controller's own `DosExecPgm` and the launch identifier. The three channel headers carry the same launch identifier plus their own stream roles. The controller permits the helper to start the payload only after accepting all three headers. The payload independently reports its PID and parent PID in the lifecycle cases. The helper reports the same payload PID in startup and terminal messages, reaps its own child exactly once, and leaves the controller to reap the helper separately. [Native fixture](../../test/f2/process-launch-owner.c)

On ArcaOS 14.103 the controller rejected a crossed stream role and a mismatched launch identifier. It also handled a partial connection before spawn and a payload executable missing after all endpoints had connected. The helper returned an error before publishing a payload PID in each case. The controller collected the helper, closed all five server handles and recreated each pipe name to confirm namespace retirement. The header handshake covers cooperative peer association. The documented `DosQueryNPipeInfo` and readiness APIs do not attest the connecting process's PID. Production use therefore still requires a channel association with a stronger provenance guarantee than these test headers.

The [semaphore fixture](F2-process-named-pipes.md) separately verified overlapping launches, availability and peer-close events, cancellation, and 16 transitions on each side of the event reset for each I/O direction. The ownership fixture uses bounded sampling for control messages and data exchange. A production wait loop still needs the readiness protocol integrated with terminal status and cancellation.

## Payload and Java contract results

The helper launched a native payload and a separate Java payload, with their real standard handles mapped to distinct named-pipe clients. Both sent 262,144 verified bytes on stdout and on stderr while receiving 262,144 verified bytes on stdin. The Java payload used `System.in`, `System.out` and `System.err`. Both runs reported native termination reason 0 and payload exit code 37. The helper collected the payload result, and the controller collected the helper result. [Payload fixture](../../test/f2/process-contract-payload.c) · [Java fixture](../../test/f2/ProcessContract.java)

With the GA5 `java.dll`, `ProcessBuilder` delivered those three streams separately, supported an early stdout close with continuing stdin and stderr transfers, and delivered the combined stdout and stderr bytes with EOF on the error stream when merging was requested. A missing executable raised `IOException`. During a live subprocess wait, interruption ended one waiter and cleared its interrupt status. Two remaining waiters and `exitValue()` agreed on the terminal result after destroy. GA5 returned 127 for the held kLIBC payload in this run, even though its source calls `TerminateProcess` with argument 1.

The DOS helper also collected raw code 127 when directed to destroy the live payload. For a payload reaped before a destroy request, it returned the same cached natural code 37 and left the raw result intact. Earlier DOS runs also recorded forced termination with reason 3 and result 0. Preserve raw fields until a full comparison establishes the Java-visible mapping for each supported termination mode. [Earlier destroy results](F2-processimpl-probes.md#launch-ownership-and-destruction)

## Remaining acceptance conditions

IBM CP1 describes `DosKillProcess(DKP_PROCESS)` as accepting any process PID. Serializing destroy with the helper's own reaper avoids a kill after that owner has consumed the result. A gap remains between the nonblocking child observation and the numeric kill. The limited PID churn runs retained pending child results; they did not establish that the kernel leases the original PID across this gap. Require an identity-bound destruction operation or a verified kernel lifetime guarantee before replacing the current GA5 process backend. A process-tree kill would change the scope of Java destroy.

The native probe validates both sides of the helper contract and the real payload streams. The Java parent contract was tested on the existing GA5 ProcessImpl. The candidate still needs a Java parent adapter, the target-process identity guarantee, end-to-end startup cancellation and failure recovery after a helper or controller exits unexpectedly, and final comparison of terminal codes and waiter behavior. The named pipes remain the candidate transport. Keep F2-005 and F2-006 open and preserve the final HotSpot safepoint ordering. [Issue register](../incidencias.md)

## Evidence

The probes ran on physical ArcaOS 14.103. GCC 4.5.2 built the native fixtures with `-std=gnu99 -Wall -Wextra -Werror -O2 -Zomf`. GA5 `javac` compiled the Java fixture for Java 6. The named-pipe owner and GA5 Java runs both returned 0 and emitted every expected completion marker. Transfers were verified by SHA-256 at both ends.

| Verified artifact | SHA-256 |
|---|---|
| Build log | `32a9738e690473e67b32880378f8cffa7d92fa1ec3333aff557b569a9a7120ae` |
| Native launcher fixture | `776c18bb2625f2ea7bbf96b53bef443e9422a22d2b841d27f3736a179ce843c8` |
| Native payload fixture | `61cd37f89f177862bc7300eff65774fad907e3ffa28d02d1ae5b4351dd94cf5f` |
| Launcher ownership and rollback log | `7cda160d7942975393b82dafa627a859b25e88d44a4660e2892e99a070c80305` |
| GA5 Java process contract log | `5881e575420a7d291c3fb6f90297dade94bf0c425e89a155b1b481602c86c87f` |
