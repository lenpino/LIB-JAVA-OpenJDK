# F3 execution proposal · Native OS/2 Core JDK

**Status: ready for review.** F2 closed on 2026-12-29. F3 planning is open and
implementation awaits approval of this proposal. [F2 closure](../investigacion/F2-closure-report.md)

## Deliverable and baseline

Deliver an OpenJDK 6 OS/2 x86 console SDK and runtime that builds and runs its
approved workloads with native OS/2 APIs, GCC and kLIBC. Use the frozen F2
`jvm.dll` as the runtime input. Keep pinned GA5 and hybrid controls for
comparison throughout migration. Preserve the OS/2 ABI and JNI conventions,
the existing LX export records and the behavior used by compatibility callers.
[Architecture decisions](../arquitectura/decisiones.md) · [F0 baseline](../baseline/F0/cierre.md) · [F2 candidate and hashes](../investigacion/F2-closure-report.md#evidence-hashes)

The proposed console scope covers launch and tool bootstrap, required JDK
libraries and HPI services, file and stream I/O, subprocesses, ZIP/JAR, JNI
and networking through `java.net` and console NIO. Review JPDA socket
transport and additional native providers against the proposed package and
workload list. The roadmap assigns HotSpot JIT, SWT/Eclipse, AWT and Java2D to
later phases. [Preliminary port inventory](../investigacion/REPORTE_PORT_OPENJDK6_OS2.md) · [Roadmap](../arquitectura/roadmap.md)

## Proposed order

| Stage | Deliverable and evidence |
| --- | --- |
| Confirm the runtime boundary | Reuse the GA5 LX inventory and F2 startup capture. Trace direct imports, transitive modules and runtime loads from `java`, `javac` and `jar`, including `jli`, `java.dll`, `jzip.dll` and HPI services reached by those entry points. Review `PLATFORM_SRC` and `HPIS=windows` per component. Attribute every Odin edge and agree on package contents, build inputs and workloads. [GA5 dependency graph](../baseline/F0/dependencias-transitivas.md) · [F2 module attribution](../investigacion/F2-odin-residual-dependencies.md#native-closure-and-compatibility-jre-startup) |
| Establish native console bootstrap | Stage an isolated native launcher and its bootstrap libraries. Reuse the F2 LX lookup and shared ZIP implementation where their contracts fit. Prove `java -version`, interpreted startup, class and JAR loading, `javac`, `jar` and the GA5 JNI fixtures against the frozen JVM. Capture resolved module paths for each command. |
| Review `java.io` and `ProcessImpl` together | Define ownership and lifetime for OS/2 `HFILE`s, kLIBC descriptors and Java stream references. Settle open, inheritance, duplication, cancellation, close and error translation before integrating a coherent process backend. Exercise regular files, paths, redirection and subprocess streams through those contracts. Apply the process conditions below. [Process and I/O architecture](F2-native-processimpl.md) |
| Port networking and console NIO | Review native or kLIBC sockets against the reached Java API, file-dispatcher and selector paths. Qualify TCP and UDP loopback, bind/listen/connect/accept, shutdown, interruptible close, nonblocking I/O, selector wakeup, file channels and mapping. Repeat T-F0-019 on the historical controls and check mapped data explicitly in the native result. [F0 console tests](../baseline/F0/pruebas.md) |
| Qualify the complete package | Produce an isolated clean build, audit compiler search paths and link inputs, verify the package's LX edges, and run the agreed console tests with Odin absent from the effective loader paths. Record module paths during workloads and at startup. Run compatibility controls on the same inputs and retain repeatable failures. |

## Process review conditions

- Use the Solaris/Linux dedicated reaper and interruptible Java monitor waits as the reference contract. Give each child one completion owner. The F2 probe showed that a kLIBC reaper can consume a directly launched DOS child's result. Qualify one wait backend per launcher. [Reaper reference](F2-native-processimpl.md#f3-architecture-review) · [Mixed ownership evidence](../investigacion/F2-process-identity-and-wait.md#klibc-can-consume-a-directly-launched-childs-result)
- Compare direct DOS launch, kLIBC spawn and helper-owned launch against child-local cwd and standard handles, selective inheritance, quoting and rollback. Named pipes and an auxiliary launcher remain candidates. Require verified association of every connection with its helper instance, plus EOF, readiness, cancellation under contention and recovery if either owner disappears. [Named pipes](../investigacion/F2-process-named-pipes.md) · [Ownership evidence](../investigacion/F2-process-launch-ownership.md)
- Require an identity-bound `destroy()` or an established kernel lifetime guarantee across natural exit, PID reuse and result collection. Preserve native termination reason and result until the Java mapping is verified. Treat loss of an acknowledged launcher without a terminal record as an unknown payload outcome. [Identity and lifecycle evidence](../investigacion/F2-process-identity-and-wait.md)
- Compare merged stderr, concurrent waiters, interruption around exit, exit status, cancellation and `destroy()` races with GA5 and the F2 wait-only control. Retain the historical borrowed Odin interrupt-event export for the compatibility profile. Use Java interruption with the native completion state. [Integrated F2 wait](../investigacion/F2-process-identity-and-wait.md#integrated-wait-with-odin-process-ownership) · [Compatibility contract](F2-native-processimpl.md#compatibility-during-coexistence)

## Review decisions and acceptance evidence

Approve the console package, the test matrix and the first stage before
implementation. Select a process backend after reviewing its identity,
waiter, stream and failure contracts. Keep high-volume PID churn on an
isolated guest under the F2-007 disposition. Use physical ArcaOS for build
and GA5 comparisons. The verified eComStation clone is the proposed strict
loader guest. Record the actual guest and effective search paths for each
campaign. [F2-007](../incidencias.md#f2-007--ssh-loss-during-the-pid-stress-probe) · [Validated guest](../investigacion/F2-closure-report.md#verified-ecomstation-result)

For each accepted stage, retain source revisions, tool versions, commands,
return codes, workload results, resolved module paths and SHA-256 manifests.
For F3 closure, verify the frozen JVM hash, a complete native console package
and successful workloads with Odin absent from the effective search and the
observed dependency graph. Keep the existing dispositions for F2-004 and
F2-008 and retain their evidence for comparison.
[Historical issues](../incidencias.md) · [Build baseline](../baseline/F0/procedimiento-build.md)
