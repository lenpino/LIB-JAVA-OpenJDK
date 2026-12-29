# Hoja de ruta

| Fase | Objetivo |
|---|---|
| F0 | Inicialización y reconstrucción del port original. [Cerrada con limitaciones documentadas](../baseline/F0/cierre.md). |
| F1 | Investigación y validación de mecanismos nativos mediante sondas. [Cierre técnico entregado](../investigacion/F1-cierre.md). |
| F2 | Native HotSpot Core. [Closed with owner approval on 2026-12-29](../investigacion/F2-closure-report.md), including strict loader accreditation on eComStation. |
| F3 | Native JDK Core. Stage one approved and closed. [Stage two in progress](../especificaciones/F3-console-io-contracts.md) with the approved [first executable bootstrap](../investigacion/F3-console-bootstrap.md) and approved [native startup libraries](../investigacion/F3-native-bootstrap-libraries.md). [File and SDK tool validation](../investigacion/F3-console-files-and-tools.md) is in progress under the approved [inventory](../especificaciones/F3-console-jdk-inventory.md), [implementation order](../especificaciones/F3-core-jdk-execution.md#implementation-order) and [acceptance matrix](../especificaciones/F3-console-jdk-acceptance.md). |
| F4 | Incorporación y validación de HotSpot JIT, C1 y C2. |
| F5 | Validación de SWT y Eclipse. |
| F6 | AWT y Java2D nativos. |
| F7 | Componentes restantes, multimedia, auditoría y distribución de OpenJDK 6. |
| F8 | Evolución hacia versiones posteriores de OpenJDK. |

El propietario autorizó el inicio de F2 el 19 de diciembre de 2026. [Registro del primer control](../investigacion/F2-inicio.md)

## Approved F2 and F3 sequencing

F2 brought forward the interruptible subprocess wait in `java.dll`'s `ProcessImpl`, with Odin ownership and the GA5 compatibility event. F3 proposes full native process management after implementation approval, with a comparison of Odin, kLIBC and OpenJDK Solaris/Linux and a joint review with `java.io`. Named pipes and an auxiliary launcher remain candidates. Networking belongs to F3. [ProcessImpl architecture proposal](../especificaciones/F2-native-processimpl.md) · [GA5 binary evidence](../investigacion/F2-ga5-thread-dependencies.md)

The preferred F3 waiter reference is the Linux and Solaris design with a dedicated native process reaper and interruptible Java monitor waits. F3 requires a functional Odin-free backend followed by a scalable shared process service. The F2 comparison uses the previously approved wait-only `ProcessImpl` and leaves process ownership with Odin. [F3 reaper reference](../especificaciones/F2-native-processimpl.md#f3-architecture-review)

F2 accepts the native HotSpot Core only after effective execution and static and dynamic evidence that the JVM has no Odin dependencies of its own. F3 accepts the complete Odin-free console runtime. A JDK dependency that prevents F2 runtime validation requires a scoped proposal before bringing its migration forward. [F2 acceptance boundary](../especificaciones/F2-hotspot-core.md#approved-f2-and-f3-boundary)
