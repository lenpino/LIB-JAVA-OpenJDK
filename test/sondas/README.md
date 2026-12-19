# Sondas para OS/2

Las sondas implementan la matriz de [SPEC-F1](../../docs/especificaciones/F1-sondas-nativas.md). Las pruebas del port de referencia se guardan en [regression](../regression/).

## F1-MEM · Memoria privada

Desde un directorio nuevo en ArcaOS, copiar `memoria.c`, `memcasos.c`, `modulos-f1.c`, `modulos-f1.h` y `build-memoria.cmd`. Preparar un `LocalEnv.cmd` local con GCC 4.5.2, ILINK 5.0 y kLIBC del [entorno F0](../../docs/baseline/F0/entorno.md). Configurar `EMXOMFLD_TYPE=VAC308`, `EMXOMFLD_LINKER=ilink.exe`, las rutas del compilador y `LIBPATHSTRICT=T`. Limitar las rutas locales de búsqueda de DLL a las del enlazador y los runtimes utilizados. Transferir los CMD con CRLF y verificar SHA-256 de las entradas.

Ejecutar `build-memoria.cmd ordinary > build.log 2>&1` para el ciclo básico y los casos `placement` y `exact`. El script compila `memoria.exe` y `memcasos.exe` y ejecuta tres iteraciones. Cada escenario corre en su propio proceso. Durante el caso básico, la reserva alta y la reserva exacta se captura el conjunto de módulos mientras la región de prueba sigue activa. El script sin argumento incluye también los casos conjuntos de excepciones. Conservar el log y el código de salida. Repetir en otro directorio limpio y auditar los ejecutables con `lx_export.py --imports`.

`memoria.exe` reserva tres páginas privadas, compromete solo la central, cambia su protección a lectura y restaura escritura, comprueba los rangos vecinos, verifica el rechazo de flags incompatibles, descompromete y vuelve a comprometer la página y libera el objeto. El programa comprueba lectura y escritura donde se permiten y consulta los flags de protección.

`memcasos.exe` añade cuatro escenarios, ejecutables individualmente pasando su nombre como argumento.

- `placement` compara reservas por defecto y con `OBJ_ANY`. Comprueba compromiso y escritura por encima de 512 MiB en la configuración ensayada.
- `exact` usa `DosAllocMemEx` con `OBJ_LOCATION` y libera la reserva obtenida con `DosFreeMemEx`. Comprueba el rechazo de la dirección ocupada y la asignación exacta tras liberarla.
- `write` y `read` son casos conjuntos F1-MEM/F1-EXC. Prueban una escritura en una página de solo lectura y una lectura en una página descomprometida. Un handler de OS/2 en el hilo actual verifica el tipo de acceso y la dirección, habilita el acceso y permite repetir la instrucción. Cada caso restaura la restricción y vuelve a comprobar el fallo.

Las operaciones corresponden a `os::reserve_memory`, `os::commit_memory`, `os::uncommit_memory`, `os::protect_memory` y `os::release_memory` del [backend usado por F0](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp). Los contratos se verificaron en IBM OS/2 Warp Toolkit, *Control Program Programming Reference* (CP1), secciones de parámetros, retornos y observaciones de `DosAllocMem`, `DosSetMem`, `DosQueryMem` y `DosFreeMem`, y en los headers `BSEDOS.H` y `BSEMEMF.H` del Toolkit. Tras liberar el objeto, la sonda registra el resultado de la consulta posterior y admite el código documentado `ERROR_INVALID_ADDRESS` o un rango marcado libre.

[Resultados de las ejecuciones en ArcaOS](../../docs/investigacion/F1-memoria.md)

## F1-EXC · Excepciones y pila

En un directorio nuevo de ArcaOS, copiar `excepciones.c` y `build-excepciones.cmd`. Preparar el mismo `LocalEnv.cmd` local de F1-MEM y verificar SHA-256 de las entradas transferidas. Ejecutar `build-excepciones.cmd > build.log 2>&1`. El script construye `except.exe` y ejecuta tres iteraciones de cada escenario. Los argumentos `routine`, `guard`, `unhandled` y `stack` permiten reproducir los grupos en sesiones independientes. Conservar salidas, código de retorno y hashes. Repetir desde un segundo directorio limpio.

| Escenario | Resultado esperado |
|---|---|
| `chain` | Una excepción de prueba llega primero al handler interno, que la propaga, y luego al externo, que permite continuar. Tras retirar el interno, solo interviene el externo. |
| `thread` | El trabajador tiene su propia cadena, registra un handler y restaura la cadena anterior al retirarlo. Después, el hilo principal recibe la excepción en su propio handler. |
| `guard` | El primer acceso a una página `PAG_GUARD` genera `XCPT_GUARD_PAGE_VIOLATION`. La guarda se desarma y la instrucción continúa. Volver a armar la guarda repite el comportamiento. |
| `stack-control` | Un trabajador con pila de 64 KiB completa una recursión acotada y el proceso hijo sale normalmente. |
| `unhandled` | El hijo dispara un fallo real de escritura sin handler de prueba. El supervisor verifica el PID y el resultado `TC_EXIT/127` observado con LIBC Next en el entorno F0. Comprobar también el mensaje `LIBC: Killed by SIGSEGV` en el log. |
| `stack` | Un trabajador con pila de 64 KiB sobrepasa el límite con una secuencia acotada de marcos de 4096 bytes. El supervisor verifica el PID y el resultado `TC_EXCEPTION/5` observado en ArcaOS 14.103 con esta sonda. |

El supervisor espera al hijo con `DosWaitChild`, acota la espera a cinco segundos y, si se agota, finaliza y recoge solo el hijo que lanzó. Los cuadros de error se desactivan mediante `DosError` para cada proceso de prueba. Las referencias primarias son CP1 del IBM OS/2 Warp Toolkit, las secciones de las APIs usadas y los headers `BSEXCPT.H`, `BSEDOS.H` y `BSETIB.H`. El consumidor de referencia en HotSpot es `topLevelExceptionFilter` del [backend híbrido](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp).

[Estado de la ejecución de F1-EXC](../../docs/investigacion/F1-excepciones.md)

## F1-HIL y F1-TLS · Hilos, sincronización y estado local

En un directorio limpio de ArcaOS, copiar `hilos-tls.c`, `modulos-f1.c`, `modulos-f1.h` y `build-hilos-tls.cmd`, con el mismo `LocalEnv.cmd` de F1-MEM. Verificar SHA-256 de las entradas transferidas y ejecutar `build-hilos-tls.cmd > build.log 2>&1`. Conservar log, código de salida y hashes del ejecutable y del entorno local. Repetir desde un segundo directorio limpio.

Cada ejecución registra CPU visibles y tamaño de pila, comprueba espera, señal y rearme de un semáforo de evento y luego ejecuta una ronda con un trabajador creado suspendido, seguida de ocho rondas con cuatro trabajadores creados listos. El hilo principal verifica que el trabajador suspendido aún no se ha iniciado, lo reanuda y comprueba el rechazo de una segunda reanudación. Mantiene el mutex hasta que cada trabajador ha observado el tiempo agotado. Después libera el mutex y señala el inicio. Cada trabajador incrementa 1024 veces un contador compartido bajo exclusión mutua. Se captura el conjunto de módulos con cuatro trabajadores activos y después de completar las rondas.

La misma posición TLS se usa desde el hilo principal y los trabajadores. La sonda comprueba el valor inicial, escribe un valor propio en cada hilo y lo verifica tras la contención. Comprueba que el valor del principal se conserva y que los hilos nuevos reciben estado inicial aunque la posición siga asignada. Una señal de finalización precede a la comprobación de terminación y de recursos de cada trabajador.

Las referencias primarias son CP1 del IBM OS/2 Warp Toolkit, las secciones de `DosCreateThread`, `DosWaitThread`, `DosCreateEventSem`, `DosWaitEventSem`, `DosPostEventSem`, `DosResetEventSem`, `DosCreateMutexSem`, `DosRequestMutexSem`, `DosReleaseMutexSem`, `DosAllocThreadLocalMemory` y `DosFreeThreadLocalMemory`, junto con `BSEDOS.H`. Los consumidores de referencia son las rutas de creación y espera de hilos, `os::thread_local_storage_at` y `PlatformEvent` del [backend híbrido](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp).

[Resultados de F1-HIL y F1-TLS](../../docs/investigacion/F1-hilos-tls.md)

## F1-ABI · Carga de DLL, llamadas y TLS

En un directorio nuevo de ArcaOS, copiar `abi.c`, `modulos-f1.c`, `modulos-f1.h`, `f1abidll.c`, `f1abidll.def` y `build-abi.cmd`. Usar el `LocalEnv.cmd` de las sondas nativas y verificar por SHA-256 las entradas. Ejecutar `build-abi.cmd > build.log 2>&1`. Se generan `abi.exe` y `f1abidll.dll` y se ejecutan tres ensayos con dos ciclos de carga y descarga por ensayo. Repetir desde otro directorio limpio. Auditar imports y exports con `lx_export.py`.

Cada ciclo resuelve cinco entradas por nombre con la convención `APIENTRY`, comprueba argumentos de 32 y 64 bits y un retorno de 64 bits, e intercambia el valor de una posición TLS desde la DLL en dos hilos. El estado de la DLL y los marcadores de construcción y destrucción permiten verificar inicio y cierre. El ejecutable registra también el error al consultar una exportación ausente y el error al cargar un fichero ausente del mismo directorio.

El inventario de módulos reutiliza el método de F0, con `DosQuerySysState` y `DosQueryModuleName`. Comprueba la presencia de la DLL en el conjunto del proceso durante la carga y su ausencia antes y después. Conservar la lista de rutas, los códigos de salida y los hashes del ejecutable, la DLL y el log. [Método de auditoría de F0](../../docs/baseline/F0/dependencias-transitivas.md)

Los contratos del loader se verifican en el manual IBM CP1, secciones `DosLoadModule`, `DosQueryProcAddr`, `DosQueryModuleName` y `DosFreeModule`, y en `BSEDOS.H`. Para el ciclo de vida se usan las opciones `INITINSTANCE` y `TERMINSTANCE` del archivo de definición de módulo. La referencia de la frontera JNI de GA5 es el header `jni_md.h` y el control separado de carga y llamada de F0. [Regresión JNI](../../docs/baseline/F0/pruebas.md)

[Resultados de F1-ABI y TLS desde DLL](../../docs/investigacion/F1-abi.md)

## Costos de TLS, espera y protección

Copiar `costos.c` y `build-costos.cmd` a dos directorios limpios y preparar el mismo `LocalEnv.cmd` aislado que para F1-MEM. Verificar los hashes de las entradas y ejecutar `build-costos.cmd > cost.log 2>&1` en cada directorio. Registrar el código de salida y los hashes de `costos.exe` y del log. Auditar imports con `lx_export.py --imports`.

Cada ejecución registra CPU visibles, memoria física, límite de direcciones y frecuencia del contador. Los tiempos provienen de los ticks de `DosTmrQueryTime` y la frecuencia de `DosTmrQueryFreq`. Las referencias primarias son IBM CP1, secciones de ambas APIs, y `BSEDOS.H`. Hay una ronda de calentamiento y diez muestras por caso. Cada muestra mide cinco millones de pares escritura/lectura TLS, 200 000 esperas sobre un evento ya señalado o 20 000 pares de cambios R→RW sobre una página comprometida. Calcular microsegundos por unidad como `ticks * 1e6 / (frecuencia * count)`. [Resultados](../../docs/investigacion/F1-cierre.md#costos-observados)
