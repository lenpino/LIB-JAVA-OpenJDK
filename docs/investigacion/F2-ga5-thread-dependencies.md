# F2 · GA5 dependencies on Odin thread services

This audit uses the actual GA5 LX libraries shipped in the isolated regression JRE. The import tables distinguish a direct binary dependency from a possible transitive use. The function-level check below ties the most important dependency to the shipped executable code. [F0 runtime closure](../baseline/F0/dependencias-transitivas.md) · [Isolated thread probes](F2-native-thread-probes.md)

| Component | Evidence and implication |
|---|---|
| `java.dll` | The export `Java_java_lang_ProcessImpl_waitForInterruptibly` is at LX object 1 offset `0xeb90`. Fixups at `0xeb9d` and `0xebc3` call `JVM_GetThreadInterruptEvent` and Odin `KERNEL32.#721` (`WaitForMultipleObjects`). The code places the returned interrupt handle beside the process handle for a wait-any. The matching JDK sources then clear and report the Java interrupt. A DOS event handle cannot be substituted in that binary interface. [GA5 import inventory](../baseline/F0/imports.csv) · [Process wait implementation](../../openjdk/jdk/src/windows/native/java/lang/ProcessImpl_md.c#L284) · [Java wait contract](../../openjdk/jdk/src/windows/classes/java/lang/ProcessImpl.java#L142) |
| `jnet.dll` | The binary imports Odin `RegisterLxDll` and `UnregisterLxDll` through ordinals 1238 and 1239. The corresponding OS/2 initialization code registers the Windows `DllMain`. Its documented source branches initialize and clean up WinSock for process attach/detach. It has no explicit thread-attach or thread-detach branch. Registration establishes a process lifecycle dependency. It is not evidence by itself that GA5 networking requires Odin DLL notifications per Java worker. [OS/2 init](../../openjdk/jdk/src/os2/native/java/net/net_util_md_init.c) · [WinSock lifecycle](../../openjdk/jdk/src/windows/native/java/net/net_util_md.c#L113) |
| `jnio.dll` | The binary uses `jnet.dll` and `WS2_32` plus other Win32 APIs. The audited KERNEL32 imports contain no direct registration, thread creation, TLS or wait calls. The networking backend still has a transitive dependency during coexistence. |
| `jzip.dll` | The binary imports KERNEL32 and is used during the VM's boot-classpath loading. Its audited KERNEL32 imports contain no direct registration, thread creation, TLS or wait calls. This supports keeping ZIP out of the first thread-lifecycle unblocker. |

The F0 desktop evidence identifies a separate coupling to Odin's PM thread initialization and SWT. It remains outside the console Core acceptance. The observer in the isolated thread probe demonstrated the notification difference between the tested bridge and Odin-created workers. The audit of the four shipped GA5 LX libraries does not establish that all third-party or desktop DLL callbacks can be removed. [F0 desktop evidence](../baseline/F0/cierre.md) · [Observer results](F2-native-thread-probes.md#observations)

## F2 and F3 ordering

The independent F2 services can migrate with the existing Odin-owned workers and a valid Odin interrupt handle for the historical JVM export. That resolves the immediate integration dependency. A strict F2 exit that removes Odin completely while preserving unmodified GA5 process waiting has an ordering cycle with a strictly deferred F3. GA5 needs an Odin waitable object from HotSpot, even after HotSpot's internal interrupt wait and completion use native objects.

Advance the smallest Core JDK change needed to break that cycle, the OS/2 `ProcessImpl` subprocess wait and ownership path in `java.dll`. Evaluate it against the working hybrid Core first, with normal child completion, a waiting Java thread interrupted while the child is alive, interruption clearing, child exit status and owned resource cleanup. Establish the native process-wait contract before removing the compatibility event for that configuration. The verified `jnet.dll` process registration is the next separate boundary to assess for a fully native console runtime. Treat its WinSock process initialization and termination separately from replacing the Java worker implementation. Keep both native thread creation candidates for the later comparison after dependent services are removed.

| GA5 image | SHA-256 |
|---|---|
| `java.dll` | `662b964f75097de22586d9235d0e2675a554a38ecc22f5259294a19021c079bd` |
| `jzip.dll` | `a7ae46f0986148f37e37eff232abcb677db772c183d4c98490558fabfc62cb2a` |
| `jnet.dll` | `e1bd81f1a48941fdeb481c6b6c4002a653c26c84b271763c0e4222bcf48b547d` |
| `jnio.dll` | `85441280a06479c1300ac04b5e6058b9cf48bb7370f7fc3403e7c0d53abcbc44` |
