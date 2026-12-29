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

The ArcaOS SSH session became unavailable during the instrumented file
rerun. The target rerun of the time-zone and data changes and the complete
tool matrix are pending. F3-A02 and F3-A04 therefore remain open.
[Acceptance matrix](../especificaciones/F3-console-jdk-acceptance.md)

The separate local evidence archive is
`LIB-JAVA-OpenJDK-F3-evidence/console-files-tools-20261229`.
