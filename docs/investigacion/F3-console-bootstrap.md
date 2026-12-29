# F3 first console bootstrap

The owner approved this first executable candidate and authorized the
[native startup libraries](F3-native-bootstrap-libraries.md) as the next slice.

On 2026-12-29 the native launcher started the frozen F2 Client JVM on
ArcaOS x86, OS/2 revision 14.103. This is the first executable slice of
stage two. It uses the existing compatibility copies of `java.dll`,
`jverify.dll` and `jzip.dll` and the release class library. The launcher
directly imports `DOSCALLS`, `GCC452` and `LIBC063`.

| Check | Result |
|---|---|
| `java -version` | OpenJDK `1.6.0_27`, GA5 runtime, VM `20.0-b12`, interpreted mode, exit 0 |
| `java -Xint -cp <classes> Hello` | Fresh Java 6 class built on ArcaOS, `F0 Hello`, exit 0 |
| `bootlog -Xint -cp <Hello.jar> Hello` | Same class loaded from a JAR, `F0 Hello`, exit 0 |
| Missing application class | `NoClassDefFoundError`, exit 1 |
| Historical launcher control | `-version` and the fresh loose class both returned exit 0 with matching output under the F2 compatibility profile |

The source frozen for F2 was outside this build. The staged test JVM and
the archived copy match the approved SHA-256
`ae36d12580d52fffdb9853d9956976b39e73315e94832c7601ad84b264b4a7bd`.
[Approved F2 candidate](F2-closure-report.md)

## Build and reproduction

The [isolated build script](../../tools/f3/build-bootstrap.cmd) compiles the
[launcher](../../openjdk/jdk/src/os2/bin/java_bootstrap.c) with the F0 native
GCC 4.5.2 and ILINK environment and the GA5 SDK's OS/2 JNI headers. Stage the
launcher source and [F1 module snapshot source and header](../../test/sondas/)
in the build working directory. Set `JAVA6_HEADERS` to the SDK's `include`
directory and use CRLF for the guest CMD file. The kLIBC headers require
GNU89 inline semantics when the audit build links two compilation units.
The build emits `java.exe` and the instrumented `bootlog.exe`.

Use the artifact's `image` directory as the JRE root. Its `bin` contains
the launchers and three compatibility libraries. Put the approved JVM in
`bin\client`. The `lib` directory contains `rt.jar` and `resources.jar`.
The image uses the host OS/2 and GCC/kLIBC runtime DLLs. For the tested
profile, set `LIBPATHSTRICT=T` and set `BEGINLIBPATH` to the image's `bin`
and `bin\client`, followed by the isolated Odin 0.8.9 compatibility directory
and the host runtime library paths. Clear inherited launcher and VM overrides.
The archived CMD files preserve the exact environment and watchdog arguments.

The launcher supports `-version` and `-Xint -cp <path> <main-class>` with
an empty Java argument array. It locates and verifies the loaded sibling
`client\jvm.dll` with the OS/2 module manager and invokes it through JNI.
The native launcher uses the F2 JNI invocation probe's OS/2 floating-point
setup and the shared OpenJDK launcher's Java version entry point.
[F2 invocation probe](../../test/f2/vmthread-invocation.c) · [Shared version entry point](../../openjdk/jdk/src/share/bin/java.c)

## Effective module loading

`bootlog.exe` uses the F1 process module snapshot at entry, after
`DosLoadModule`, after `JNI_CreateJavaVM` and after the Java entry point.
The compatibility-profile version and Hello snapshots each contain 16,
17, 85 and 85 resolved module paths at those boundaries. The JVM is the
sole addition at the second snapshot. The image's `JAVA.DLL`, `JVERIFY.DLL`
and `JZIP.DLL` appear after VM initialization.

At the same boundary the loader resolves `ADVAPI32`, `GDI32`, `IMM32OS2`,
`KERNEL32`, `NTDLL`, `ODINCRT`, `USER32` and `WGSS50` from the staged
Odin 0.8.9 runtime. The LX import tables identify `KERNEL32`, `ADVAPI32`
and `NTDLL` as direct imports from `java.dll` and `KERNEL32` as a direct
import from `jzip.dll`. The snapshots also list the OS/2 and kLIBC runtime
modules by path. The raw logs and five LX import tables are in the evidence
archive. In a second run without the explicit Odin directory in
`BEGINLIBPATH`, Hello still exited 0. All eight Odin DLLs resolved from
`C:\USR\LIB`. The successful exit therefore also demonstrates why
the effective module paths are part of the acceptance evidence.

The retained local archive is `LIB-JAVA-OpenJDK-F3-evidence/bootstrap-20261229`.
It holds the eight-file image, the Java 6 class and test JAR, SHA-256
manifests, raw snapshots, watchdog status and the compatibility control.

This records partial evidence for F3-A02 and F3-A03. Odin-free console
startup still depends on migrating the compatibility libraries. File and
stream I/O remain the subsequent slice. The accepted mapping persistence
and SecureRandom entropy checks apply when their respective backends are
implemented. [F3 acceptance matrix](../especificaciones/F3-console-jdk-acceptance.md)
