# Investigación

El [informe técnico original](REPORTE_PORT_OPENJDK6_OS2.md), fechado el 2 de diciembre de 2026, se incorporó sin cambios a partir del Markdown facilitado por el propietario. Su SHA-256 es `41d65568e4612bb3033d7932348fc03e3cdae4fa74bd7c75c468beb1ed77940f`. [F0-001](../incidencias.md#f0-001)

El [contraste con F0](../baseline/F0/contraste-informe.md) recoge lo confirmado y las verificaciones pendientes en ArcaOS. El [cierre técnico de F1](F1-cierre.md) reúne la matriz de sondas nativas, su evidencia y las pruebas de integración que corresponden a F2.

El [registro de inicio de F2](F2-inicio.md) documenta el build de control de HotSpot Core. La [validación del cargador LX](F2-cargador-lx.md) cubre la ruta propia de la JVM, JNI histórico y los ciclos de carga y descarga.

The F2 Core reports cover [native page commitment](F2-page-commitment.md), [reservation and release](F2-virtual-reservation.md), [thread-local storage](F2-thread-local-storage.md), and [scheduler yield](F2-thread-yield.md).

The [native thread lifecycle proposal](../especificaciones/F2-native-thread-lifecycle.md) records the transition and its acceptance cases.

The [isolated thread probes](F2-native-thread-probes.md) compare suspended DOS and gated kLIBC creation. The [GA5 compiler recovery](F2-regression-javac.md) records fresh compilation of the regression fixtures.

The [interrupt and logical completion event report](F2-thread-events.md) and [GA5 binary dependency audit](F2-ga5-thread-dependencies.md) track the independent services and the Core JDK boundary.

The [interrupt and shutdown audit](F2-interrupt-shutdown-audit.md) traces the consumers of interrupt state and the VMThread's physical join. The [ProcessImpl proposal](../especificaciones/F2-native-processimpl.md) covers the first approved Core JDK dependency boundary.

Additional [shutdown risk probes](F2-shutdown-risk-probes.md) cover TID reuse, Odin detach progress and JVMTI interrupt snapshots.

The [isolated ProcessImpl results](F2-processimpl-probes.md) compare direct DOS and kLIBC launch, the helper alternatives, and pipe behavior under concurrency.

The [shutdown ordering analysis](F2-shutdown-ordering.md) records the coexistence limits and the ordering required for native thread acceptance.

The [named-pipe transport probes](F2-process-named-pipes.md) exercise overlapping clients, helper-local standard streams and cancellation before endpoint close.

The [high-resolution timing probe](F2-native-timing-probe.md) compares the native and Odin counters as an independent HotSpot service.

The [launcher ownership and Java stream report](F2-process-launch-ownership.md) records named-pipe association, rollback cases, real Java payload streams and the outstanding identity condition for destroy.

The [process identity and wait-only comparison](F2-process-identity-and-wait.md) covers PID retention, queue sender identity, launcher failure cases and interruptible waits on the original Odin process handle.

The [integrated ProcessImpl wait results](F2-process-identity-and-wait.md#integrated-wait-with-odin-process-ownership) record the LX import change, handle reachability and the GA5 and hybrid Core regressions. The [follow-up CPU accounting probe](F2-native-timing-probe.md#per-thread-cpu-accounting-follow-up) records the negative result for native per-thread counters on physical ArcaOS.
