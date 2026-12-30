# F3 LIBCx mapping qualification proposal

The proposal requires explicit approval before any HotSpot relink. Keep
the current map guard and the approved F2 JVM available throughout the
qualification. Its SHA-256 is
`ae36d12580d52fffdb9853d9956976b39e73315e94832c7601ad84b264b4a7bd`.
The backed-up F2 source and binary remain read-only inputs.

## Link scope

The archived F2 JVM has one LX fixup to `LIBC063.#446`, the existing
`_beginthread` forwarding chain through LIBC066 to LIBCN0. The installed
LIBCX0 exports the wrapper as `__beginthread` at ordinal 14. The
unchanged Java worker had no LIBCx exception registration. The native
control using the wrapper had LIBCX0 ahead of LIBCN0. The wrapper
registers the exception frame before calling the thread entry point and
forwards exceptions it does not handle.
[Observed exception chains](../investigacion/F3-libcx-and-cancellation.md#installed-libcx-on-arcaos) ·
[kLIBC forwarding chain](../investigacion/F2-native-thread-probes.md) ·
[LIBCx wrapper](https://github.com/bitwiseworks/libcx/blob/master/src/beginthread.c) ·
[Exception dispatch](https://github.com/bitwiseworks/libcx/blob/master/src/main.c)

If approved, first verify that the complete approved F2 object and library
inputs are recoverable from its isolated build output and recorded link
command. Relink into a new qualification directory with an explicit
import binding for the existing OMF symbol `__beginthread` to
`LIBCX0.__beginthread`, using the module definition or a scoped import
library. Verify the link map and LX fixups show the replacement of the one
old target, every other import is retained and the 253 exports retain
their names, ordinals and calling convention. Also verify the approved
LIBCX0 hash and closure. Stop for review if the objects are unavailable,
the linker selects the old binding, or the change needs broader
rebinding or source edits. Rebuilding the VM from source would require
a separate decision. Compare the approved F2 hash before and after.

## Thread entry and launcher coverage

| Entry | Candidate wiring and evidence |
| --- | --- |
| SDK and standalone JRE launchers | Link each launcher path that can start a mapping-enabled VM through the supported LIBCx `___init_app` startup hook, exported at ordinal 13, including the instrumented launcher used for qualification. Confirm the hook in LX before launch. Inspect registration on the primordial thread and the first Java-calling thread because some launcher paths move Java startup onto a worker. Measure the x87 control word across startup and JNI entry. |
| HotSpot-owned native workers | Confirm that the relink routes born-in-Java threads through the wrapper. Capture the active chain with JVM handlers ahead of the LIBCx frame and a valid downstream runtime frame. Exercise worker start, cancellation and exit, the F2 guard fixture, stack overflow recovery and the existing FPU checks. Compare against the frozen image. |
| Borrowed JNI threads | Require a LIBCx-initialized embedding process and supported wrapper-created threads in the first qualified host. Inspect chains before attach, during Java execution and after detach, including a worker that maps, accesses and releases a view. Then attach a plain native control thread and inspect its chain independently. `AttachCurrentThread` alone provides no established LIBCx registration for an arbitrary external thread. Keep the guard in profiles where threads that may access a mapping cannot be qualified. |

Use the existing chain observer and forwarding controls. Exercise a
handled mapping page fault and an unrelated, controlled exception that
reaches the existing downstream observer. Run the fault cases under a
watchdog with isolated copies of the candidate and fixture data.
[LIBCx mapping startup requirements](https://github.com/bitwiseworks/libcx#notes-on-mmap-usage) ·
[F2 guard and borrowed JNI controls](../investigacion/F2-native-thread-probes.md) ·
[F3 acceptance matrix](F3-console-jdk-acceptance.md)

## Acceptance and rollback

Enable the LIBCx route only in the isolated candidate after the link and
handler checks. Verify read-only write rejection, synchronous shared
`force()` through LIBCx `msync(MS_SYNC)`, and private writes that remain
visible to their view while a separate open sees unchanged backing data
after `force()` and release. Exercise non-page-aligned offsets, Java and
qualified borrowed workers, an existing view after channel close, and
unmapping and cleanup. Retain the module snapshot, call results, thread
chain and FPU observations, watchdog status, import diff and candidate
hashes. Qualify with Odin unavailable in the effective loader paths.

If any gate fails, leave the mapping guard enabled and select the SDK
with the frozen F2 JVM. Both images can be selected from their own
directories with session-local loader settings.
