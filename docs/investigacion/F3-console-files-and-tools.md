# F3 console file operations and SDK tools

This increment follows the approved [native bootstrap](F3-native-bootstrap-libraries.md).
Its build uses the frozen F2 Client JVM and a copy of the GA5 class library.
The strict eComStation accreditation remains an independent infrastructure task.

## File and tool changes

The native SDK image uses the Solaris `FileDescriptor` Java class and JNI
implementation. The integer field owns the kLIBC descriptors used by
`java.io`. The existing shared stream implementation retains binary opens,
and the Windows-derived Java classes retain GA5 drive and pathname behavior.
The OS/2 file backend uses the IBM Control Program functions for volume
information, drive-relative paths, attributes and rename. Its kLIBC calls
supply exclusive creation, directory operations, access checks and
modification times. The Windows contract exposes OS/2's shared read-only
attribute through `File.setWritable`. Free space and usable space both report
available allocation units on local drive volumes.

The native executable selects the existing tool main class by its filename
under SDK `bin`, or runs the normal console command in either SDK or JRE
layout. It forwards application and tool arguments through the JDK's default
charset, and looks up the staged JVM by its absolute path. The
[SDK staging script](../../tools/f3/stage-console-sdk.sh) takes absolute OS/2
paths and a new destination. Compile the unmodified Solaris `FileDescriptor.java`
with GA5 `javac -source 1.6 -target 1.6 -d <classes>`, then pass that classes
directory as the last argument. Use the existing
[library link recipe](../../tools/f3/link-bootstrap-libraries.sh) and
[launcher build recipe](../../tools/f3/build-bootstrap.cmd) for the JNI
library and launchers.

The tool matrix uses the real `javac`, `jar`, `javap`, `javah`, `javadoc`,
`keytool` and `jarsigner` entry classes from GA5. The JAR and doclet timestamp
paths use the existing shared `TimeZone.c` bridge with the native OS/2
`TZ` and kLIBC offset lookup. The staged `zi` database supplies Java named
zones, and `currency.data` supplies the currency formatter used by
`keytool`. This work leaves provider entropy qualification to F3-A09.

[Windows path behavior](../../openjdk/jdk/src/windows/classes/java/io/Win32FileSystem.java) ·
[Solaris descriptor](../../openjdk/jdk/src/solaris/classes/java/io/FileDescriptor.java) ·
[OpenJDK tool entry points](../../openjdk/jdk/make/launchers/Makefile) ·
[OS/2 file fixture](../../test/f3/ConsoleFileIO.java)

## Target evidence

The first ArcaOS build ran `java -version`, compiled the Hello, JNI and file
fixtures with `javac`, displayed the Hello class with `javap` and generated
the JNI header with `javah`. All four commands exited normally with status
0. The version capture recorded 22 initialized modules and no Odin DLLs.
The file fixture reached its watchdog deadline. Jar creation and Javadoc
identified the missing time zone path. The JKS listing reached the SUN
provider and identified the missing currency data while formatting output.
The dependent JAR listing, launch and verification cases could not use the
failed JAR output.

The original ArcaOS SSH session became unavailable during the first
instrumented file rerun. The local archive
`LIB-JAVA-OpenJDK-F3-evidence/console-files-tools-20261229` preserves those
results.

## Native time zone and SDK data rerun

The same source candidate, `a4b9b547`, built and staged in a new ArcaOS
directory. The staged JVM matched the approved F2 hash. The rebuilt
`java.dll` imported `JVM`, `JVERIFY`, `GCC452`, `LIBC063` and `DOSCALLS`.
The version and SDK data runs each recorded 22 loaded modules after VM
initialization, with no Odin modules in either capture.

| Check | ArcaOS result |
| --- | --- |
| Zone and currency data | Default `GMT-04:00` and a raw offset of `-14400000` ms. Resolved `America/Santiago` from the packaged zone data and two fraction digits for USD |
| SDK compilation and inspection | `javac` compiled the Java 6 fixtures, `javap` reported class-file version 50, and `javah` exited 0 with the requested output path |
| Build and run a JAR | `jar` created and listed the manifest and `Hello.class`. `java -jar` ran the application and printed `F0 Hello` |
| Documentation and security tools | `javadoc` generated `Hello.html`. `keytool` listed the packaged empty JKS using the SUN provider. `jarsigner -verify` recognized the test JAR as unsigned |

All eleven SDK and runtime commands completed without a watchdog timeout and
exited 0. The keystore listing and unsigned JAR check cover tool startup
and formatting. Signing and provider entropy remain under their existing
acceptance criteria.

The instrumented file fixture compiled and its launch was dispatched with
a 30-second watchdog. SSH stopped responding before the logs could be
retrieved. The owner confirmed that the physical ArcaOS console was frozen
on the screen saver and required a forced reboot. The trace and watchdog
status files existed after reboot and both were empty. The records
establish a host hang during the test window. They provide no persisted
checkpoint, watchdog verdict or evidence identifying a specific operation.
The physical-host file test is paused. Preserve the candidate and compare
any operation identified in a future diagnostic with the Windows, Linux
and Solaris references before changing it. F3-A04 and strict eComStation
accreditation remain open.
[Acceptance matrix](../especificaciones/F3-console-jdk-acceptance.md)

The rerun evidence is retained separately in
`LIB-JAVA-OpenJDK-F3-evidence/console-files-tools-rerun-20261229`. The
previous candidate archive and the frozen F2 artifacts remain available
under their original manifests.

## Isolated file operations after the host hang

The diagnostic streamed its checkpoints to macOS. Startup, directory
creation, directory attributes and listing, exclusive file creation,
write access, an ordinary write and stream closure passed in separate
processes. The first blocked call was `FileDescriptor.sync()`. The
watchdog recorded its 15-second deadline and terminated the Java process.
That run retained SSH access and does not establish the cause of the
earlier host-wide freeze.

Solaris exposes the integer descriptor and calls `JVM_Sync`. Linux
selects the Solaris native source. Windows dispatches native handles to
`FlushFileBuffers`. IBM Control Program documentation describes
`DosResetBuffer` as the per-handle buffer flush for OS/2. The independent
kLIBC `fsync` control wrote one file and returned 0. The native OS/2 JDK
now calls `fsync` on the kLIBC descriptor and preserves
`SyncFailedException` on failure. A separate SDK copy passed the Java
sync test with the frozen F2 JVM. The LX table replaced `JVM_Sync` with
`LIBC063` ordinal 779 (`__std_fsync`) and retained the five native module
imports. [Solaris descriptor](../../openjdk/jdk/src/solaris/native/java/io/FileDescriptor_md.c) ·
[Linux source selection](../../openjdk/jdk/make/common/Defs-linux.gmk) ·
[Windows handle sync](../../openjdk/jdk/src/windows/native/java/io/io_util_md.c)

The broader file fixture passed the stream checks through append and read,
then reached a separate watchdog deadline in the random-access block.
Per-process probes passed opening, seeking, writing and querying position
and length. The truncation probe reached `RandomAccessFile.setLength(3)`.
SSH stopped responding after its entry marker and before its completion
marker or watchdog result. The independent kLIBC truncation control could
not be started over SSH. Solaris and Linux delegate file resizing to
`JVM_SetLength`; Windows uses `SetFilePointer` and `SetEndOfFile` for
native handles. The shared Java native path adjusts the file position
after resizing. The diagnostic establishes the Java operation active at
the transport interruption. It provides no post-call checkpoint or proof
of the cause of the transport interruption. Preserve the original and
sync-corrected candidates separately. The full F3-A04 case remains open.
[Shared resize path](../../openjdk/jdk/src/share/native/java/io/RandomAccessFile.c) ·
[Solaris file I/O bindings](../../openjdk/jdk/src/solaris/native/java/io/io_util_md.h) ·
[Windows handle resize](../../openjdk/jdk/src/windows/native/java/io/io_util_md.c)

Evidence is retained in
`LIB-JAVA-OpenJDK-F3-evidence/console-file-steps-20261229`.

## Native truncation and file regression

On 2026-12-30 the independent kLIBC control reduced a six-byte file to
three bytes, retained its descriptor position and confirmed an eight-byte
`off_t`. The OS/2 console JDK now uses `ftruncate` for the resize itself.
The shared `RandomAccessFile` code still adjusts the Java file position
and reports I/O exceptions. The LX import table replaced `JVM_SetLength`
with `LIBC063` ordinal 783 (`__std_ftruncate`). The five native module
imports and the frozen F2 JVM hash were verified.

The traced and plain `ConsoleFileIO` runs each exited 0 on ArcaOS. The
expanded fixture also exited 0. It verified position clamping after
truncation, preserved position after extension and read back the new
zero-filled bytes. The loaded module snapshots recorded 22 modules after
VM initialization, with no Odin modules. These results cover the
`java.io` regression fixture. The cross-API, concurrent-close and other
remaining F3-A04 acceptance cases stay open.

The control, expanded fixture logs, rebuilt `java.dll` and source inputs
are archived separately in
`LIB-JAVA-OpenJDK-F3-evidence/console-file-resize-20261230`.

## Regular-file channels and offsets

The owner approved the native `RandomAccessFile.setLength()` correction and
subsequently approved the large-offset and regular-channel results.
The separate Java offset probe sought to 2,147,483,685, 4,294,967,333
and 8,589,934,629 on ArcaOS. Each position round-tripped, reading there
returned EOF and the original one-byte file retained its size and content.
Together with the eight-byte `off_t` check, this establishes large
seek offsets without allocating a multi-gigabyte test file.

The [isolated channel build](../../tools/f3/link-file-channel.sh) selects
the Solaris-derived regular-file dispatcher and utilities, with kLIBC
read, write, seek, resize and force operations. Compile and stage
`sun.nio.ch.Util`, `sun.nio.ch.FileChannelImpl` and the Solaris
`sun.nio.ch.FileKey`, including their generated inner classes, alongside
the resulting `jnio.dll` in the native SDK copy. OS/2 regular channels load
`jnio` directly. Their startup has no eager `jnet` requirement.

The ArcaOS cases cover regular file position and size shared across
`java.io` and NIO, direct-buffer positioned I/O, short reads, EOF, append,
truncation and force, drive-relative paths, inherited standard input and
descriptor retirement on channel close. The interruption case starts
with the Java thread already interrupted and confirms the channel and
descriptor close. A delayed-writer control exercised both close and interruption while a
read was pending on inherited standard input. In each case the caller
returned but the read still waited about 3.5 seconds and then consumed
the byte released by the writer. Both cases failed with exit 1. This
reproduces the previously recorded limitation of anonymous pipes. The
qualified named-pipe cancellation protocol is the existing reference
for a backend that can retire an in-flight operation before closing its
handle. F3-A04 remains open for these cases. The sequential positioned
cases do not qualify concurrent access across a shared descriptor. Upstream LIBCx documents that the kLIBC
`pread`/`pwrite` fallback does not make the seek-and-I/O sequence atomic.
[Channel fixture](../../test/f3/ConsoleFileChannels.java) ·
[F2 pipe cancellation results](F2-process-named-pipes.md) ·
[LIBCx positioned I/O notes](https://github.com/bitwiseworks/libcx#libcx---klibc-extension-library)

## File mapping qualification

The [mapping fixture](../../test/f3/ConsoleFileMappings.java) passed on
the macOS reference JVM. It checks read-only protection, shared
persistence after `force()`, private write isolation, unaligned offsets,
unchanged channel position and mapping access on a worker after channel
close. This does not qualify the OS/2 mapping backend.

The installed `LIBCX0.DLL` exports `mmap`, `msync`, `munmap`,
`__init_app` and `_beginthread`. Its development headers were absent in
the inspected system include path. LIBCx requires its exception handler
on the launcher and every mapping-accessing thread. The frozen
JVM's Java-worker route has no verified installation of that handler.
The regular-file OS/2 build reports mapping unavailable before extending
the file. The ArcaOS guard test confirmed that rejecting the map preserves
file size and channel position.
F3-A05 remains open for mappings, and the F0 mapping failure remains the
historical control. [LIBCx mapping requirements](https://github.com/bitwiseworks/libcx#notes-on-mmap-usage)

The separate evidence archive is
`LIB-JAVA-OpenJDK-F3-evidence/console-channel-20261230`.

The [LIBCx and cancellation assessment](F3-libcx-and-cancellation.md) records
the worker exception chains and concurrent positioned-I/O control.
