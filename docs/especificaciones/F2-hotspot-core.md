# F2 · HotSpot Core nativo para OS/2 x86

**Estado** · Iniciada el 19 de diciembre de 2026 por autorización del propietario. [Cierre técnico de F1](../investigacion/F1-cierre.md)

## Objetivo

Construir una `jvm.dll` LX para OS/2 x86 de 32 bits con GCC 4.5.2 y kLIBC, arrancar HotSpot Core en consola y ejecutar bytecode interpretado. Mantener los puntos de entrada y las convenciones JNI de GA5. Usar `Variant=core` para la variante de prueba y GA5 y el SDK reconstruido como controles históricos. [Cierre de F0](../baseline/F0/cierre.md) · [Decisiones](../arquitectura/decisiones.md)

## Secuencia de integración

1. Construir el Core híbrido con el toolchain de F0. Localizar los requisitos específicos de la variante y probar con el mismo JDK de referencia. Auditar módulos y exports para usar este binario como control de la sustitución posterior.
2. Integrar la inicialización de DLL LX, el descubrimiento de su propia ruta y la búsqueda de sus dependencias. Probar carga, resolución de las tres entradas de invocación JNI y descarga desde un ejecutable de consola OS/2. Cotejar los exports con los consumidores de F0.
3. Portar memoria virtual, TLS, creación y coordinación de hilos y protección de pila a las primitivas probadas en F1. Probar la correspondencia con CodeCache y los stubs x86, los hilos adjuntos mediante JNI, el intercambio de señales entre hilos, las guardas, la recuperación de desbordamiento y los fallos fatales. Conservar los negativos observados en ArcaOS.
4. Probar el arranque con el JDK de referencia y registrar el origen de cada módulo cargado. `os::native_java_library` y `ClassLoader::load_zip_library` cargan bibliotecas del JDK durante el arranque. `java.dll` y `jzip.dll` de GA5 traen imports Win32. La auditoría debe atribuir estos imports al componente que los introduce y documentar, antes del cierre, cualquier dependencia del Core JDK cuya eliminación corresponda a F3. [Inventario de GA5](../baseline/F0/imports.csv) · [Carga de bibliotecas Java](../../openjdk/hotspot/src/share/vm/runtime/os.cpp#L372) · [Carga de ZIP](../../openjdk/hotspot/src/share/vm/classfile/classLoader.cpp#L599)
5. Ejecutar regresión en ArcaOS físico con Java en consola, GC, safepoints, contención, JNI y diagnóstico. Cotejar imports LX, exportaciones y módulos en ejecución frente al control híbrido. Repetir el build y las pruebas desde un directorio limpio.

## Evidencia de aceptación

- La JVM candidata se compila y enlaza con el entorno nativo sin SDK de Odin. Sus imports, el cierre transitivo y la carga de la JVM desde un proceso nativo se auditan contra el control de F0.
- Un caso en consola verifica invocación JNI, arranque y ejecución interpretada de bytecode. Los escenarios registran si intervienen bibliotecas del JDK híbrido y qué módulos incorporan al proceso.
- La regresión cubre arranque y terminación, asignación y GC, progreso con varios hilos, safepoints y desbordamiento de pila. Se repiten T-F0-021 y T-F0-022 con la DLL JNI de referencia y se conservan versiones, parámetros, códigos de salida y hashes. [Regresión F0](../baseline/F0/pruebas.md)

## Current integration gates

The approved Core reference includes native private memory, TLS, and scheduler yield. The approved [thread lifecycle proposal](F2-native-thread-lifecycle.md) authorizes isolated experiments. [Probe results](../investigacion/F2-native-thread-probes.md) inform the recommended order before HotSpot integration. Concurrent JNI attach/detach is an explicit thread acceptance case. G1 and CDS remain pending validation. [Open incidents](../incidencias.md#f2-001--g1-regression-interrupted)

The isolated lifecycle results were approved. Odin remains the thread owner while independent services migrate. The tested context bridges lack Odin's thread-exit signaling and DLL notification behavior. Both native creation alternatives remain candidates for a reduced dependency set. [Thread probe results](../investigacion/F2-native-thread-probes.md) · [Independent event services](../investigacion/F2-thread-events.md)

The GA5 binary audit identified interruptible subprocess waiting as the Core JDK change needed in F2. The wait-only increment passed on the hybrid Core and on the historical GA5 Client JVM, with Odin as process owner and the borrowed Odin interrupt handle preserved in the GA5 compatibility profile. Full process lifecycle and streams move to F3. The remaining HotSpot Core services have priority. [ProcessImpl scope](F2-native-processimpl.md) · [Integrated wait evidence](../investigacion/F2-process-identity-and-wait.md#integrated-wait-with-odin-process-ownership)

Thread acceptance also covers identity-bound completion under immediate DOS TID reuse and the progress dependencies of callbacks during the final safepoint. The coexistence limitations are recorded separately from the final lifecycle requirements. Both remain open while ProcessImpl and independent HotSpot services advance. [TID identity](../incidencias.md#f2-005--vmthread-physical-wait-can-follow-a-reused-tid) · [Odin callback progress](../incidencias.md#f2-006--odin-exit-callbacks-can-depend-on-stopped-java-threads) · [Lifecycle acceptance](F2-native-thread-lifecycle.md#shutdown-acceptance)

The native high-resolution clock is integrated in Core. Physical ArcaOS validation covers the elapsed conversion, FS restoration, both wall-clock fallback paths and the accumulated regression. Priority translation and per-thread CPU accounting remain separate services. The first CPU accounting probe saw zero native counters even for its busy control on the physical target. [Timing integration](../investigacion/F2-native-timing-probe.md#integrated-hotspot-core) · [CPU accounting follow-up](../investigacion/F2-native-timing-probe.md#per-thread-cpu-accounting-follow-up)

Core routes internal noninterruptible delays and the startup diagnostic pause through `DosSleep`. The LX comparison preserves the export set and removes the Odin `Sleep` import. The full native process-management proposal remains architectural input for F3 after Core acceptance. [Native delay evidence](../investigacion/F2-native-timing-probe.md#noninterruptible-delays-in-core) · [F3 architecture proposal](F2-native-processimpl.md)

The internal delay and scheduler-yield increment is closed for this scope. Its adapter's FS contract and the unvalidated fatal-error use of `os::infinite_sleep()` are recorded in the timing evidence. F2-008 remains open and must be revisited before migrating or accepting native exception handling and stack guards. It does not block independent Core services. `ProcessImpl` remains frozen until F3. [FS selector contract](../investigacion/F2-native-timing-probe.md#fs-selector-contract) · [F2-008](../incidencias.md#f2-008--intermittent-guard-page-exception-in-the-smp-control) · [F3 process proposal](F2-native-processimpl.md)

## Fatal-error validation

Add a two-thread failure case in an isolated VM to validate `os::infinite_sleep` from `VMError::report_and_die`. Hold the primary reporter at a controlled point, let a second thread enter fatal reporting, and verify that the second thread remains blocked while the first retains ownership of the report. Observe the repeated finite `DosSleep` calls using debugger instrumentation or a bounded test build, including an early return followed by another delay. Capture the secondary reporter marker, the primary error log, the process outcome and the target's availability independently. An external watchdog bounds the test. This case belongs to the fatal-error matrix and does not gate the current delay and scheduler increment. [Fatal reporting path](../../openjdk/hotspot/src/share/vm/utilities/vmError.cpp) · [Delay contract evidence](../investigacion/F2-native-timing-probe.md#delay-edge-cases-and-scheduler-yield)
