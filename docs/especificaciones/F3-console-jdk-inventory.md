# F3 inventory · OS/2 console SDK

**Status: stage-one deliverable for review.** The inventory uses the GA5
manifest and LX imports, the current makefiles and the recorded F2 loader
evidence. Package membership below defines the proposed F3 acceptance scope.
Direct GA5 imports describe the reference distribution. Runtime evidence is
identified separately. [GA5 manifest](../baseline/F0/manifiesto-ga5.csv) · [GA5 imports](../baseline/F0/imports.csv) · [Execution order](F3-core-jdk-execution.md) · [Acceptance matrix](F3-console-jdk-acceptance.md)

## Package boundary

| Area | Required for the F3 console SDK | Outside the F3 package and acceptance scope |
| --- | --- | --- |
| Executables | `java`, `javac`, `jar`, `javah`, `javap`, `javadoc`, `keytool` and `jarsigner`. The standalone runtime exposes `java`. The development kit exposes all eight tools. | `javaw`, splash, applet or web launchers, JPDA tools and transports, Attach and management tools, profiling agents, RMI service launchers and other historical SDK tools. |
| Java archives and data | `rt.jar`, `resources.jar`, `charsets.jar`, `jce.jar`, `jsse.jar`, `ext/localedata.jar`, `ext/sunjce_provider.jar` and SDK `lib/tools.jar`. Supply the console profile's `jvm.cfg`, security configuration, policies and trust store, charset/locale/time-zone and network configuration data, licensing, and the `jni.h`, `os2/jni_md.h` and `classfile_constants.h` development headers. Audit the exact data-file manifest from the clean image. | Desktop service data, optional extensions such as the JNDI DNS provider archive, deployment packages, debugger and native-agent development kits. Shared Java classes can remain in `rt.jar` when their native features are outside the SDK's supported workloads. |
| Native JDK components | Launcher and `jli.dll` where linked, `java.dll`, `jverify.dll`, `jzip.dll`, `jnet.dll`, `jnio.dll` and the HPI services actually required by the console profile. `jhpi.dll` is the historical implementation to replace or retire if its consumers permit. Record the final disposition of each required component in the image manifest. | Desktop libraries including AWT/Java2D, font, sound, print and splash components. Optional native providers and tools such as `jsmscapi.dll`, `j2pkcs11.dll`, `jdtsock.dll`, `jinstr.dll`, `jnpt.dll` and `jmngmnt.dll` are outside the selected workload. Any required reachability discovered during integration must be reviewed before the package changes. |
| JVM and native runtime | The approved F2 Core `jvm.dll`, SHA-256 `ae36d12580d52fffdb9853d9956976b39e73315e94832c7601ad84b264b4a7bd`. Its direct imports are `DOSCALLS`, `GCC452`, `LIBC063` and `NLS`. Record the selected GCC/kLIBC files and OS/2 system modules separately, including `GCC1`, `LIBC066` and `LIBCN0` from the approved F2 closure. Confirm the JDK's toolchain inputs and actual resolved paths before sealing the combined runtime manifest. | JIT profiles, Odin SDK and runtime files, replacement JVM binaries. HotSpot changes require specific approval. |
| Security and other providers | Supported JCA/JCE/JSSE providers are `SUN`, `SunRsaSign`, `SunJCE` and `SunJSSE`. Qualify keystore and certificate operations, signed JAR verification and local TLS with these providers. Support the selected console charset and locale providers, `java.net` through OS/2/kLIBC, and one native console selector provider chosen from the shared I/O review. | MSCAPI, PC/SC and PKCS#11 native providers. SunJGSS, SunSASL and XMLDSig are outside the qualified provider set. Their shared classes can remain in the runtime archive. Verify the resulting default provider configuration and any lazy native loads from the selected operations. |
| Build and comparison inputs | Pinned GA5 and hybrid controls, GCC/G++ 4.5.2, kLIBC, ILINK 5.0, the verified Make and shell, IBM OS/2 toolkit headers and the recorded Java toolchain inputs. Retain the F0 hashes for the Java 6 bootstrap, patched Ant and JAXP/JAX-WS/JAF drops where the build uses them. Audit the native SDK's compile and link inputs independently of the bootstrap and control setup. | Toolchain modernization and host or system configuration changes as part of the port. |

[GA5 package](../baseline/F0/manifiesto-ga5.csv) · [F2 binary closure](../investigacion/F2-closure-report.md#binary-independence) · [F0 build inputs](../baseline/F0/entorno.md) · [Provider configuration and selection](../../openjdk/jdk/make/java/security/Makefile) · [Shared provider list](../../openjdk/jdk/src/share/lib/security/java.security)

## GA5 edges and migration owners

The direct Win32 edges below are the distinct modules classified `WIN32`
in the F0 `imports.csv`, grouped by GA5 executable or DLL. Names are
normalized to uppercase. The F2 bootstrap capture separately attributed the
eight observed Odin modules (`ADVAPI32`, `GDI32`, `IMM32OS2`, `KERNEL32`,
`NTDLL`, `ODINCRT`, `USER32`, `WGSS50`) to the compatibility JRE. That
observation covers interpreted startup. Each selected tool and feature still
needs its own runtime check during migration.
[Static inventory](../baseline/F0/imports.csv) · [F2 startup attribution](../investigacion/F2-odin-residual-dependencies.md#native-closure-and-compatibility-jre-startup)

| Owner | Direct GA5 Win32 modules and relevant Java edges | Source and contract to review |
| --- | --- | --- |
| Console launch and tool entry points | `java.exe` and each of the seven other selected executables import `KERNEL32`, `NTDLL`. The seven tools also import `JLI`; `jli.dll` imports `NTDLL`. `java.exe` appears in both SDK and JRE layout. | Preserve the OS/2 launcher search and command-line behavior from the Windows-derived port. Compare the Solaris launcher for shared argument processing and use the native OS/2 loader for platform calls. [OS/2 launcher source](../../openjdk/jdk/src/windows/bin/java_md.c) · [Solaris launcher](../../openjdk/jdk/src/solaris/bin/java_md.c) · [JLI build](../../openjdk/jdk/make/java/jli/Makefile) |
| Bootstrap, JNI and verification | `java.dll` imports `ADVAPI32`, `KERNEL32`, `NTDLL`, plus `JVERIFY` and `JVM`. `jverify.dll` has no direct Win32 edge in GA5 and imports `JVM`. `java.dll` also owns file and process JNI entry points. | Keep the verified OS/2 LX binding to the loaded JVM and use the existing shared verifier and F2 JNI evidence. Review remaining platform utility, environment, library initialization and provider entry points by caller. [F2 LX binding](../investigacion/F2-odin-residual-dependencies.md) · [JDK library build](../../openjdk/jdk/make/java/java/Makefile) |
| HPI and `java.io` | `jhpi.dll` imports `KERNEL32` and `DOSCALLS`. File JNI edges are part of `java.dll` above. The OS/2 build selects `HPIS=windows`, Windows platform sources by default and OS/2 sources where selected. | Inventory HPI consumers before deciding how much needs replacement. Use Windows/GA5 for OS/2 drive and path compatibility, Solaris for shared Unix file paths, and IBM Toolkit or kLIBC for host operations and resource ownership. [OS/2 build selection](../../openjdk/jdk/make/common/Defs-os2.gmk) · [Windows filesystem](../../openjdk/jdk/src/windows/native/java/io/WinNTFileSystem_md.c) · [Solaris filesystem](../../openjdk/jdk/src/solaris/native/java/io/UnixFileSystem_md.c) |
| ZIP/JAR | `jzip.dll` imports `KERNEL32`, plus `JAVA` and `JVM`. JAR tools inherit the launcher/JLI edges. | Retain the shared ZIP/zlib code where possible. Own file access and platform initialization through the same I/O contract as the console JDK. [ZIP build](../../openjdk/jdk/make/java/zip/Makefile) |
| `ProcessImpl` | GA5 process ownership and pipes use the Windows path inside `java.dll`. The approved F2 increment changes interruption of the wait while preserving Odin process ownership. | Use GA5/Windows for behavioral comparison, Linux/Solaris for reaper and Java waiter contracts, and the previously studied DOS and kLIBC options for backend selection. [Process architecture](F2-native-processimpl.md) · [F2 wait evidence](../investigacion/F2-process-identity-and-wait.md#integrated-wait-with-odin-process-ownership) |
| `java.net` and `java.nio` | Both `jnet.dll` and `jnio.dll` import `KERNEL32` and `WS2_32`. `jnio.dll` also imports `JNET`. The OS/2 makefiles still select Winsock libraries. | Preserve the Java/GA5 behavior. Use Solaris shared POSIX socket and dispatcher code and the Solaris poll selector as references. Use Linux's selector as a comparison for wakeup and registration behavior. Choose OS/2 or kLIBC primitives with verified semantics and share socket ownership between `java.net` and socket channels. [Net build](../../openjdk/jdk/make/java/net/Makefile) · [NIO build](../../openjdk/jdk/make/java/nio/Makefile) · [Solaris dispatcher](../../openjdk/jdk/src/solaris/native/sun/nio/ch/SocketDispatcher.c) · [Poll selector](../../openjdk/jdk/src/solaris/classes/sun/nio/ch/PollSelectorImpl.java) · [Linux selector reference](../../openjdk/jdk/src/solaris/classes/sun/nio/ch/EPollSelectorImpl.java) |
| Excluded native boundaries | GA5 `jsmscapi.dll` imports `ADVAPI32`, `CRYPT32` and `KERNEL32`. `j2pkcs11.dll` imports `KERNEL32` and `NTDLL`. `jdtsock.dll` imports `KERNEL32` and `WS2_32`. The desktop, profiling and attach edges have their own recorded dependencies. | Exclude these features from the console image contract. Audit for accidental activation through packaging, class initialization or provider registration. [F0 subsystem map](../baseline/F0/mapa-subsistemas.md) |

## Evidence still required during implementation

HPI consumer reachability, the exact final JDK/runtime file manifest, lazy
provider loads, and per-tool LX and runtime closure remain qualification tasks.
The approved process studies fix the known ownership constraints. Backend
selection must use that evidence and focus new checks on integration or open
contracts. No process probe was repeated for this inventory. F4 and later
phases are outside this stage and F3 implementation remains subject to review.
[Process evidence](../investigacion/F2-process-identity-and-wait.md) · [F2 closure](../investigacion/F2-closure-report.md)
