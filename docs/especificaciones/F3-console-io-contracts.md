# F3 stage two · Console I/O contracts

**Status: stage one closed with owner approval. Stage two is authorized.**
These contracts guide the native JDK migration with the frozen F2 JVM. They
reuse the accepted process evidence and the existing Java contracts.
[Execution order](F3-core-jdk-execution.md#implementation-order) · [Acceptance matrix](F3-console-jdk-acceptance.md)

## Resource ownership and shared operations

| Resource | Decision for the first native slice |
| --- | --- |
| Regular files and console streams | Use the existing integer descriptor field for verified kLIBC descriptors in the native console profile. Use the Solaris JDK descriptor layout and the existing `java.io` helpers and NIO dispatchers as reference points. Reuse the same descriptor access, open and close semantics, and error translation where `java.io` and NIO operate on the same resources. Preserve the Windows-derived GA5 path behavior for OS/2 drive-relative and rooted paths. Retain compatibility representations in their own build path. [Solaris descriptor](../../openjdk/jdk/src/solaris/classes/java/io/FileDescriptor.java) · [Solaris file dispatcher](../../openjdk/jdk/src/solaris/native/sun/nio/ch/FileDispatcher.c) · [GA5 filesystem reference](../../openjdk/jdk/src/windows/native/java/io/WinNTFileSystem_md.c) |
| Subprocess streams | Reuse regular file operations for file redirection. Keep native named pipe `HFILE`s in the process-stream adapter if that transport is selected. Transfer endpoints only through the verified descriptor or handle API. A Java wrapper sharing an endpoint participates in its existing owner. A duplicate gets its own close obligation. The launch owner retires every partial endpoint and transfers only the intended child endpoints. Preserve independent lifetimes for payload completion and the three stream ends. [Process architecture](F2-native-processimpl.md) · [Pipe evidence](../investigacion/F2-process-named-pipes.md) |
| Sockets and selectors | Use one socket representation and lifecycle policy for `java.net` and NIO channels. Select kLIBC socket calls where their open, nonblocking and close behavior fits the Java contracts. Use the Solaris socket dispatcher and poll selector as reference points and compare Linux selector wakeup. Keep socket and pipe readiness in their respective adapters. [Socket dispatcher](../../openjdk/jdk/src/solaris/native/sun/nio/ch/SocketDispatcher.c) · [Poll selector](../../openjdk/jdk/src/solaris/classes/sun/nio/ch/PollSelectorImpl.java) · [Linux selector reference](../../openjdk/jdk/src/solaris/classes/sun/nio/ch/EPollSelectorImpl.java) |

An in-flight operation retains access to its resource until it retires.
The close path marks the Java owner closed, uses the selected resource's
cancellation mechanism and prevents reuse of the same number by a pending
operation. Translate EOF, short progress, would-block and interruption at
the corresponding API boundary. Preserve the F2 named-pipe distinction
between a connected empty pipe, a full pipe and peer closure. Reuse concrete
helpers where semantics match. Select a conversion across descriptor types
only when the platform API documents the lifetime and close obligation.
[Pipe readiness and cancellation](../investigacion/F2-process-named-pipes.md#arcaos-evidence)

## File mappings

Use the shared Java `FileChannel` contract and existing `Unmapper`. Keep the
mapping valid after the channel closes and release it once, using the
original aligned base and full mapping length. Check the offset and length
at the x86 native boundary. Keep channel position independent of mapping
operations. [Java mapping contract](../../openjdk/jdk/src/share/classes/java/nio/channels/FileChannel.java) · [Shared mapping implementation](../../openjdk/jdk/src/share/classes/sun/nio/ch/FileChannelImpl.java)

| Java mode | Required semantics |
| --- | --- |
| `READ_ONLY` | Read the backing range and reject a buffer write. Use a read-only mapping. |
| `READ_WRITE` | Shared writable mapping. Changes propagate to the backing file and `MappedByteBuffer.force()` supplies the synchronization point under its file contract. Verify readback through a separate open after `force()`. |
| `PRIVATE` | Writable copy-on-write view. The view reads its own changes and the backing file and an independent reader retain the original bytes after `force()` and release. |

Solaris uses `MAP_SHARED` for read-only and read-write and `MAP_PRIVATE` for
copy-on-write. Windows distinguishes read/write from a write-copy view. Use
LIBCx file-backed `mmap` and `msync` as the first OS/2 integration candidate.
Its upstream contract requires startup and thread hooks in the executable.
Check the launcher integration and mapped-view access on a Java worker
with the frozen JVM as part of F3-A05. If these hooks cannot cover the
required execution paths, stop that integration and review the backend
choice. A private file copy cannot satisfy the shared writeback contract.
[Solaris mapping](../../openjdk/jdk/src/solaris/native/sun/nio/ch/FileChannelImpl.c) · [Windows mapping](../../openjdk/jdk/src/windows/native/sun/nio/ch/FileChannelImpl.c) · [LIBCx mapping requirements](https://github.com/bitwiseworks/libcx#notes-on-mmap-usage)

## Process completion and the shared service

The completion owner is logical. A child has one owning backend record,
which can be serviced by different workers. Only that owner can consume and
publish the terminal result once. Cache the result for all Java waiters.
An interrupted waiter leaves the child and its completion owner active.
Keep DOS and kLIBC result collection separate in the same launch path.
Use the existing named-pipe helper evidence if that backend fits. Identity-
bound destruction and helper-loss recovery remain adoption gates. Bootstrap
and file I/O can advance while those process-specific gates remain open.
[Recorded mixed ownership](../investigacion/F2-process-identity-and-wait.md#klibc-can-consume-a-directly-launched-childs-result) · [Destroy and helper-loss evidence](../investigacion/F2-process-identity-and-wait.md)

Qualify the functional Odin-free backend first. The later shared service
must enforce a worker cap at creation, independent of child concurrency.
The cap covers all service-owned waiting workers and helper workers,
including retries. Child processes and Java caller threads belong outside
that count. The service must continue collecting completions at the cap,
including when a child is slow. Select a bounded waiting mechanism that
can make progress for the whole owned set. Validate the cap from the
creation path and observed worker high-water mark under F3-A10. Leave the
numeric cap and wait mechanism to the service stage.
[F3-A10](F3-console-jdk-acceptance.md)

## SecureRandom source qualification

Record the effective `java.security.egd` override, `securerandom.source`,
provider and implementation selected by the shipped image. The Windows
reference uses a CryptoAPI native seed path, which also serves the Windows
NIO pipe helper. The Solaris input path is a reference for the interface.
Use an OS/2 source independent of Odin for the native profile. The archived
F2 `LIBCN0.DLL` exports `_arc4random_buf` and is the first integration
candidate. Its SHA-256 is
`bdfead400fb6e8a4ac317c37c84dd1ee7edcb908fc2a446e5910dd78aa091f45`.
The export establishes symbol availability in that exact DLL. Confirm the
supported input source and failure contract of the selected runtime before
enabling it in the provider. Record the loaded module and
source used for default `SecureRandom` initialization and seed generation
on the target. Verify the unavailable-source path and require an explicit
failure or a separately qualified source. Record diagnostics without seed
material. Keep the JDK provider implementation and avoid a new generator.
[Seed selection](../../openjdk/jdk/src/share/classes/sun/security/provider/SeedGenerator.java) · [Property precedence](../../openjdk/jdk/src/share/classes/sun/security/provider/SunEntries.java) · [Windows pipe dependency](../../openjdk/jdk/src/windows/native/sun/nio/ch/IOUtil.c) · [F3-A09](F3-console-jdk-acceptance.md)

## First executable handoff

Start the bootstrap migration with the isolated `java` launcher and its
smallest startup-library set. Use the frozen Core for `java -version` and a
fresh `-Xint` Hello class, then exercise file read/write through both Java
APIs. Capture actual loaded paths for each slice and retain the hybrid
control. Qualify mapping, processes and provider paths with the focused
acceptance cases above when their components are available. Keep F4 and
later phases outside this work. [F3-A02–A05](F3-console-jdk-acceptance.md)
