# F3 native console startup libraries

**Status: native startup increment approved. Strict eComStation accreditation
remains open independently of the [file and SDK increment](F3-console-files-and-tools.md).**

The owner approved the [first executable candidate](F3-console-bootstrap.md)
and prioritized removing Odin from the `java.dll` and `jzip.dll` startup
paths. This slice retains the frozen F2 JVM and the GA5 Java class library.

## Startup consumers

| Consumer | Required native path |
|---|---|
| `System.initializeSystemClass` | Read OS/2 startup properties, initialize the standard descriptors, load `jzip` and set the current process error mode |
| `Launcher.ExtClassLoader` | List the extension directories. The VM reported `WinNTFileSystem.list` as missing before the native directory implementation was added |
| `URLClassPath.FileLoader` | Query file attributes, length and canonical path and read the loose class. The first loose-class run identified `WinNTFileSystem.getLength` as a required entry point |
| `ZipFile`, `JarFile` and `URLClassPath.JarLoader` | Open and seek in the ZIP with the POSIX descriptor path, query file modification time, decode its contents and load the application class. The launcher reads `Main-Class` through `JarFile` |
| JVM version reporting and class verification | Resolve the version entry on the JVM already bound by LX and retain the existing `jverify.dll` |

The OS/2 build retains the GA5 drive and UNC parsing classes and binds their
startup methods to the OS/2 Control Program and kLIBC. The stream code uses
the Solaris/OpenJDK POSIX implementation with the GA5 descriptor field and
OS/2 binary opens. ZIP keeps the shared OpenJDK reader and uses its descriptor
path. The OS/2 port retains non-mapped ZIP reads. The IBM Control Program
reference documents `DosQueryPathInfo`, `DosQueryCp`, `DosQuerySysInfo`,
`DosError` and the module manager contracts used here.
[Native bindings](../../openjdk/jdk/src/os2/native/java/lang/bootstrap_md.c) ·
[ZIP reader](../../openjdk/jdk/src/share/native/java/util/zip/zip_util.c) ·
[F2 module lookup evidence](F2-odin-residual-dependencies.md)

## Verification

The isolated ArcaOS 14.103 image passed `-version`, a loose `Hello` class
with `-Xint -cp`, and a JAR with `Main-Class: Hello` using `-Xint -jar`.
The instrumented launcher recorded 16 modules before JVM load, 17 after
load and 22 after VM initialization and the application entry point.
The captured paths contain no Odin modules. A missing manifest entry and a
missing class both returned exit 1. Hashing the
staged JVM before and after the run yielded the approved F2 SHA-256
`ae36d12580d52fffdb9853d9956976b39e73315e94832c7601ad84b264b4a7bd`.

| DLL | Direct LX imports |
|---|---|
| `java.dll` | `JVM`, `JVERIFY`, `GCC452`, `LIBC063`, `DOSCALLS` |
| `jzip.dll` | `JVM`, `JAVA`, `GCC452`, `LIBC063` |

The [isolated link recipe](../../tools/f3/link-bootstrap-libraries.sh) uses
clean F0 shared objects and generated JNI headers and recompiles the startup
sources. Use the
[bootstrap launcher recipe](../../tools/f3/build-bootstrap.cmd) for the
normal and instrumented launchers. The strict ISO includes the frozen JVM,
the isolated runtime, two Hello formats, kLIBC/GCC runtime DLLs and the
recompiled F2 search probe. The [guest command](../../tools/f3/validate-bootstrap.cmd)
runs the Odin absence gate followed by all three launch cases and saves the
logs in `C:\F3AUDIT`.

The original strict VM registration lacked the clone's two differencing
disks. A temporary copy restored the `F2 strict loader verified` snapshot
and its 4OS2 screen. The restored console did not accept commands with
either VirtualBox frontend, and a cold boot stopped while loading OS/2.
The strict guest run therefore remains pending. The ArcaOS run establishes
the modules actually used at startup. The strict guest run will establish
absence of Odin from the loader's effective search paths.

The local evidence archive is
`LIB-JAVA-OpenJDK-F3-evidence/native-bootstrap-20261229`. It contains
`F3BOOT.iso`, the ISO manifest, ArcaOS output and watchdog records, LX import
tables and the guest recovery captures.

This slice records startup evidence for F3-A02 and F3-A03. The console SDK,
general file operations and the remaining subsystem acceptance cases require
their own validation. [F3 acceptance matrix](../especificaciones/F3-console-jdk-acceptance.md)
