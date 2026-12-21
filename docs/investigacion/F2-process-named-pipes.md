# F2 · Named pipes for ProcessImpl transport

Use DOS byte-mode named pipes as the next candidate for isolated subprocess streams. The JVM-side server handles are created with `NP_NOINHERIT | NP_NOWAIT` in their respective open-mode and pipe-mode fields. A helper opens its own blocking client endpoints by name. It can map those endpoints onto its payload's standard handles and close its own copies after launch. The JVM does not need to make its pipe endpoints inheritable or restore its standard handles after launch. [Probe source](../../test/f2/process-named-pipes.c) · [Prior launch and anonymous-pipe probes](F2-processimpl-probes.md)

## ArcaOS evidence

The physical ArcaOS 14.103 run used the F0 GCC 4.5.2 and kLIBC environment. The executable was compiled with `-std=gnu99 -Wall -Wextra -Werror -O2 -Zomf`. The parent created distinct one-instance pipe pairs for two overlapping launches. Each opened the pipe names passed only for its lane. On entry, both DOS server handle numbers from that lane were invalid in the child. The parent independently checked the non-inheritance flag on every server handle.

- Two direct clients each transferred 262,144 verified bytes in both directions, using lane-specific byte patterns and 4,096-byte requested buffers. The common exchange loop serviced both lanes and collected each specific child.
- Two helper-backed clients repeated the same transfers through payload stdin and stdout. The payload verified that both mapped handles remained blocking. The helper reaped its payload and the original parent reaped the helper. Each lane transferred 262,144 bytes in each direction with its own patterns.
- All four lanes returned a successful read of zero bytes after their last byte was drained and the peer was reaped. The empty connected state instead returned 232 during cancellation testing.
- A nonblocking read on an established empty pipe returned 232 (`ERROR_NO_DATA`) and zero bytes. A nonblocking write on an established full pipe returned success and zero bytes after accepting 4,096 bytes. The fixture waited on a separate event at each no-progress point, signaled cancellation, waited for the operation to retire and then closed the handle. This avoids the anonymous-pipe behavior where a cross-thread close did not release a blocked read.
- Before the client connected, the initial iteration observed 109 (`ERROR_BROKEN_PIPE`) from a premature I/O attempt. The verified code establishes the listening state, confirms the connection, then processes I/O. Treat waiting for a client, no progress on a connected pipe, and disconnection as separate states.
- A shared event attached with `DosSetNPipeSem` reported input data, write space and peer closure. A private wait-any mux combined that event with a separate cancellation event. In each direction, 16 transitions posted after rearm and 16 transitions arrived before reset. In the latter case the reset cleared the notification while `DosQueryNPipeSemState` still reported available data or space. The combined protocol can recheck pipe state after resetting and before waiting. Check cancellation again before retrying I/O if both events are ready.

IBM CP1 and CP3 document `DosCreateNPipe`, `DosConnectNPipe`, `DosOpen`, `DosQueryNPHState`, `DosSetNPipeSem`, `DosQueryNPipeSemState` and the mux wait. The Toolkit `BSEDOS.H` and `BSEERR.H` define the flags and return codes. The successful fixture exited with code 0.

## Integration boundary

The fixture uses local pipe names derived from the parent PID and lane. Production acceptance still requires verification of peer ownership and startup rollback after a partial connection. A partial startup must retire its helpers, payloads and channels. Keep control and terminal status ownership from the earlier helper probe. Validate EOF, the verified rearm protocol under contention, pending close and stream adapters through the real Java contract, including separate stderr or merging as requested. [ProcessImpl contract](../especificaciones/F2-native-processimpl.md)

| Verified artifact | SHA-256 |
|---|---|
| Build log | `58c3bc2f9cd2f07710bf9c676b2a36e8bc7579190ce9280c8422dccf905e07b3` |
| Executable | `7b040e01bc9bb490221566feaae96513be58ec37a61b3ff08c1198fd2bd4577c` |
| Probe log | `95cd4857bad0a6ebdcf04f5ffadfb9803417ae31c7b0a12cbfa22bbaac6d9233` |
