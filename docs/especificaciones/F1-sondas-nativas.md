# SPEC-F1 · Validación de mecanismos nativos para HotSpot

**Estado** · Ejecución autorizada el 18 de diciembre de 2026. [Cierre técnico entregado para revisión del propietario](../investigacion/F1-cierre.md).

## Objetivo

Determinar qué mecanismos de OS/2 x86 de 32 bits pueden satisfacer los contratos que necesita HotSpot Core para operar sin Odin. F1 entrega sondas de consola independientes, resultados reproducibles en ArcaOS y una decisión técnica por contrato. La integración en HotSpot corresponde a F2. La aprobación de esta especificación y la autorización para ejecutar F1 corresponden al propietario. [Hoja de ruta](../arquitectura/roadmap.md) · [Decisiones D-002 a D-008 y D-013 a D-015](../arquitectura/decisiones.md)

## Referencia y alcance

- Usar el SDK histórico GA5 y la reconstrucción limpia aceptada en F0 como referencias del port híbrido. Partir del commit y el entorno fijados en el cierre de F0. Compilar las sondas con GCC 4.5.2, ILINK 5.0 y kLIBC en una copia aislada de ArcaOS. [Cierre de F0](../baseline/F0/cierre.md) · [Procedimiento de build](../baseline/F0/procedimiento-build.md)
- Limitar la experimentación a memoria virtual, hilos y sincronización, TLS, excepciones y protección de pila, y un control de carga de DLL y ABI. Usar las fuentes de HotSpot que selecciona el build OS/2 para identificar los contratos y sus consumidores. Mantener los cambios en las sondas, su infraestructura y su documentación. [Mapa de subsistemas](../baseline/F0/mapa-subsistemas.md) · [Informe preliminar y contraste con F0](../baseline/F0/contraste-informe.md)
- Preparar F2 para una JVM de consola interpretada. `Variant=core` es el candidato de compilación que se debe evaluar en el diseño de F2. `-Xint` en GA5 y en el SDK reconstruido sirve como control del comportamiento interpretado del port híbrido. [Informe técnico](../investigacion/REPORTE_PORT_OPENJDK6_OS2.md) · [Regresión F0](../baseline/F0/pruebas.md)
- El Core JDK, `HPIS=windows`, C1/C2, SWT/Eclipse, AWT/Java2D, multimedia y distribución se rigen por sus fases de la hoja de ruta. El fallo NIO y el conflicto de cola PM registrados en F0 siguen como observaciones de referencia. [Hoja de ruta](../arquitectura/roadmap.md) · [Cierre de F0](../baseline/F0/cierre.md)

## Matriz mínima de sondas

Antes de implementar cada sonda, identificar el consumidor concreto en HotSpot, consultar `know q` y verificar el contrato del mecanismo candidato con los manuales y headers de IBM localizados por rol con `os2-lib`. Para una alternativa de kLIBC, identificar también la versión y la implementación probadas. Registrar libro, sección y header, junto con los atributos pertinentes de cada interfaz, como convención de llamada, propiedad de recursos y errores. La matriz especifica el comportamiento que se quiere comprobar y deja la elección de API a esa investigación.

| ID | Contrato | Casos y resultado que se debe verificar |
|---|---|---|
| F1-MEM | Reserva, compromiso, protección y liberación de páginas | Reservar una región y comprometer una parte. Medir granularidad y verificar qué rangos admiten lectura y escritura. Cambiar y restaurar protección, descomprometer y volver a comprometer, y liberar toda la región. Verificar el efecto sobre páginas vecinas y registrar el comportamiento ante parámetros inválidos o un rango indisponible. Distinguir dirección preferida de dirección obligatoria si el consumidor pide una dirección y comprobar qué se puede garantizar en memoria alta con la configuración disponible. |
| F1-HIL | Ciclo de vida de hilos, exclusión y espera | Crear hilos con parámetros de pila registrados, coordinar su inicio, esperar su terminación y repetir el ciclo. Verificar exclusión bajo contención, señal antes y durante la espera según el contrato de cada primitiva, retorno por tiempo agotado y progreso bajo carga SMP. Si se necesitan suspensión y reanudación para Core, identificar el consumidor y verificar por separado su semántica y sus riesgos. |
| F1-TLS | Estado por hilo y ciclo de vida | Verificar estado inicial, lectura y escritura en el hilo principal y en trabajadores, aislamiento entre hilos concurrentes y estado de nuevos hilos tras terminar los anteriores. Cubrir un acceso desde una DLL de prueba si el consumidor cruza esa frontera. Repetir para detectar fugas o reutilización incorrecta de estado. |
| F1-EXC | Registro de handlers, fallos de memoria y límites de pila | Verificar instalación, ámbito por hilo, retirada y propagación. Aislar en procesos hijos los accesos a páginas protegidas, la aproximación controlada al límite de pila y un fallo deliberadamente no manejado. Registrar el código de excepción, dirección y contexto disponibles, secuencia de handlers y resultado externo del proceso. Verificar recuperación y rearmado únicamente en casos respaldados por el contrato. Relacionar los resultados con las necesidades de guardas, diagnóstico y coordinación de safepoints de Core. |
| F1-ABI | Carga de DLL LX, inicialización y frontera de llamada | Construir un ejecutable y una DLL de prueba. Verificar carga y resolución por nombre, inicialización y terminación observables en ciclos de carga y descarga, y errores por módulo o símbolo ausente. Inspeccionar los nombres exportados y comprobar por separado argumentos y retornos de 32 y 64 bits con los headers y la convención pertinentes. Reutilizar las pruebas JNI de F0 como control en los runtimes de referencia y registrar el resultado de IBM Java por separado cuando se repita ese control. |

Las sondas de hilos y TLS deben incluir al menos un escenario conjunto con trabajadores concurrentes y ciclos de creación y terminación. Los ensayos de memoria y excepciones deben ejercitar juntos un fallo de protección y su tratamiento. Estos resultados delimitan los mecanismos que podría usar F2 para coordinar hilos y tratar fallos. La integración con GC, el intérprete y los safepoints de la JVM se valida en F2.

## Ejecución y evidencia

1. Definir para cada caso la precondición, los pasos, el resultado esperado, el tiempo límite y el número de repeticiones. Incluir controles positivos y negativos. En los casos de contención registrar el número de hilos e iteraciones y repetir con al menos dos CPU visibles. En los casos que provocan fallos, el proceso supervisor debe distinguir el fallo esperado de una terminación inesperada y de un tiempo agotado.
2. Compilar los ejecutables y DLL desde un directorio limpio en ArcaOS. Registrar versión del sistema, número de CPU visibles, configuración de memoria relevante, herramientas, flags, rutas de búsqueda de DLL y hashes de los binarios. Usar `LocalEnv.cmd` local cuando corresponda. Cualquier instalación de sistema, cambio global o reinicio se coordina con el propietario. [Entorno F0](../baseline/F0/entorno.md)
3. Auditar los EXE y DLL de las sondas mediante las tablas LX y el inventario de dependencias transitivas. Comprobar además los módulos cargados durante cada escenario que ejecute una ruta de carga dinámica. Las sondas nativas deben compilar sin SDK de Odin, enlazar sin `libwrap` y ejecutarse sin DLL de Odin. Usar la captura de F0 como control para comprobar que el método de auditoría detecta las dependencias del port híbrido. [Auditoría F0](../baseline/F0/dependencias-transitivas.md)
4. Registrar salida, código de retorno, incidencias y hashes de evidencia. Repetir los casos obligatorios desde una segunda compilación limpia de las sondas. Para comparar alternativas o usar GA5 y el SDK limpio como controles, mantener constantes los parámetros del caso y documentar diferencias de entorno. En rutas frecuentes, como acceso a TLS, espera y cambios de protección, registrar el costo observado cuando haya un escenario comparable. Anotar la carga, las unidades y las repeticiones. [Metodología de rendimiento F0](../baseline/F0/rendimiento.md)

El control JNI de F0 documenta que GA5 y el SDK limpio superaron las pruebas de carga y llamada, y que IBM Java superó los casos de argumentos y devolvió cero en la prueba de retorno de 64 bits con la DLL ensayada. Conservar esa distinción al interpretar F1. Una coincidencia de nombres exportados tampoco demuestra por sí sola compatibilidad de llamada ni de ordinales. [Regresión JNI](../baseline/F0/pruebas.md) · [Cierre de F0](../baseline/F0/cierre.md)

## Entregables

- Fuentes de las sondas y comandos de compilación y ejecución reproducibles.
- Matriz por caso con contrato, referencia documental, plataforma, resultado esperado, resultado observado y enlace a la evidencia. Registrar los fallos reproducibles y las condiciones que limitan cada observación.
- Inventario LX y de módulos cargados, logs, configuración y manifiesto de hashes. Conservar binarios voluminosos y datos locales fuera del repositorio.
- Informe para F2 que relacione consumidor de HotSpot, mecanismo probado, alternativa evaluada, evidencia, decisión propuesta y riesgo pendiente. Indicar qué pruebas se deben repetir al integrar los mecanismos en la JVM.

## Criterios de aceptación

1. Cada contrato de la matriz tiene al menos un caso ejecutado en ArcaOS para cada comportamiento obligatorio, con evidencia suficiente para repetirlo. Los escenarios SMP, de error y de terminación quedan identificados en la matriz.
2. Las dos compilaciones limpias producen sondas ejecutables. Los casos obligatorios tienen resultados consistentes en ambas ejecuciones, y la auditoría confirma la independencia de Odin dentro de los escenarios probados.
3. Cada contrato tiene un dictamen. **Validado** exige cumplir la expectativa con evidencia repetible. **Descartado** exige una incompatibilidad reproducida y documentada. **Bloqueado** identifica el requisito de entorno, herramienta o diagnóstico que impide decidir. Una alternativa descartada puede cerrar su ensayo si el contrato queda cubierto por otro mecanismo validado.
4. El informe identifica los mecanismos con los que puede empezar F2 y los contratos críticos pendientes. Si un contrato crítico queda bloqueado o carece de mecanismo validado, el informe registra la limitación y la decisión de alcance necesaria. El propietario revisa el cierre de F1 y decide por separado el inicio o alcance de F2.
