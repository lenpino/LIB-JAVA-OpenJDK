# F3 cancellation contracts and LIBCx qualification

On 2026-12-30 the owner approved the large-offset validation and regular
file channels. F3-A04 still has a pending-read cancellation gap and
F3-A05 still requires a mapping backend qualified on ArcaOS. The approved
F2 JVM remains frozen.
[Regular-file evidence](F3-console-files-and-tools.md#regular-file-channels-and-offsets)

## Cancellation and stream ownership

| Boundary | Contract for the OS/2 implementation |
| --- | --- |
| Plain `java.io` streams | Preserve ordinary EOF, short reads and write errors. These streams do not implement `InterruptibleChannel`. In particular, a caller's `Thread.interrupt()` has no general promise of releasing a blocked `FileInputStream.read()`. A transport that offers cancellation must coordinate it with the stream's owning descriptor and release the handle after active I/O retires. |
| Interruptible NIO channels | Close from another thread must release a pending operation and report `AsynchronousCloseException`. Interrupting the blocked thread closes the channel, retains the interrupt status and reports `ClosedByInterruptException`. I/O already completed can report its result. The channel owns the Java exception mapping. Native code distinguishes EOF, progress, interruption and cancellation. |

The inherited anonymous-pipe test returned from close and interruption
while the read was still pending. The read then consumed a byte released
about 3.5 seconds later. That transport fails the NIO pending-read check.
F2 already qualified nonblocking DOS named pipes with a separate
cancellation event and a wait-any mux. Reuse its recheck after event
rearming and its shutdown order. Signal cancellation, let the operation
retire, then close the owning handle. Treat an empty connected pipe
separately from peer EOF. The F2 results cover endpoints created and
owned by that transport. An arbitrary inherited anonymous descriptor
cannot acquire the same cancellation guarantees by changing its Java
wrapper alone.
[Plain stream reference](../../openjdk/jdk/src/share/classes/java/io/FileInputStream.java) ·
[NIO contract](../../openjdk/jdk/src/share/classes/java/nio/channels/InterruptibleChannel.java) ·
[Native pipe evidence](F2-process-named-pipes.md)

## Installed LIBCx on ArcaOS

The isolated JNI diagnostic loaded the installed `LIBCX0.DLL` by
absolute path. Four Java threads called its exported `pread` and
`pwrite` concurrently on one kLIBC descriptor. Two reader lanes checked
an immutable block and two writer lanes repeatedly wrote disjoint
blocks. The 8,000 positioned calls passed, the final blocks matched and
the ordinary descriptor position remained at byte 7. This qualifies the
specific positioned workload as a candidate for F3. Integration still
requires mixed positioned and ordinary JDK I/O and shared-close tests.
The production dispatcher and its library selection are unchanged.
[LIBCx positioning documentation](https://github.com/bitwiseworks/libcx#libcx---klibc-extension-library)

The same process inspected each thread's OS/2 TIB exception chain and
resolved the handler addresses to loaded modules. The links were
observed from the head to the end-of-chain marker.

| Thread | Observed handler order | LIBCx handlers |
| --- | --- | --- |
| Launcher JVM thread | `JVM → LIBCN0` | 0 |
| Worker created by `java.lang.Thread` | `JVM → JVM → LIBCN0` | 0 |
| Native control created through LIBCx's exported `_beginthread` wrapper | `LIBCX0 → LIBCN0` | 1 |

The wrapper installs its handler before invoking the thread callback and
removes it afterward. Upstream returns `XCPT_CONTINUE_SEARCH` for
exceptions it does not handle. The control establishes installation and
chain order on the target. Forwarding semantics come from source review.
The diagnostic did not raise faults or touch mapped pages. The Java worker
result rules out qualifying LIBCx mappings by loading its DLL into the
unchanged launcher/JVM pair.
[LIBCx thread wrapper](https://github.com/bitwiseworks/libcx/blob/master/src/beginthread.c) ·
[LIBCx exception dispatch](https://github.com/bitwiseworks/libcx/blob/master/src/main.c) ·
[Mapping startup and thread requirements](https://github.com/bitwiseworks/libcx#notes-on-mmap-usage)

## Scope of a mapping integration proposal

Keep the current mapping guard active. If LIBCx remains the backend
choice, qualify its supported startup hook in the launcher first. For
a worker that still lacks the handler, the narrowly scoped VM option is
a separate mapping-enabled candidate that routes the OS/2 thread-entry
path through LIBCx's supported wrapper. That option requires explicit
approval before implementation and preserves the approved F2 binary.
Limit qualification to handler order and forwarding, JNI entry and
thread exit, the existing F2 guard regression, and the F3 read-only,
shared and private mapping cases. Shared `force()` must exercise
synchronous writeback through `msync(MS_SYNC)`. Recheck stack creation,
FPU setup and the exception chain with the wrapper in the selected
candidate. No VM change is needed for the positioned-I/O control.
[Mapping acceptance](../especificaciones/F3-console-jdk-acceptance.md) ·
[F2 worker baseline](F2-native-thread-probes.md)

Carry `poll` and `select` into the network backend review for sockets and
regular-descriptor readiness. They do not replace the verified DOS
named-pipe semaphore and cancellation mux. Carry `spawn2` into the
process-backend review for selective standard-stream redirection.
Assess executable launch, rollback and status ownership alongside the
already approved shared-service worker cap.
[LIBCx services and pipe limits](https://github.com/bitwiseworks/libcx#libcx---klibc-extension-library) ·
[Shared process service](../especificaciones/F3-console-io-contracts.md#process-completion-and-the-shared-service)

The diagnostic exited normally under the watchdog with no Odin modules
in the captured process. Its source, build, binary, module paths and
watchdog evidence are archived in
`LIB-JAVA-OpenJDK-F3-evidence/libcx-cancellation-20261230`.
