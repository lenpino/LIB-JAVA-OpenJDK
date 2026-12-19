# Rendimiento

Para cada sesión de medición en ArcaOS, registrar hardware o tipo de VM, CPU asignadas y visibles, RAM y `VIRTUALADDRESSLIMIT`, versión de ArcaOS y Odin, modo JVM, opciones de heap y condiciones de carga. Comparar el mismo escenario en el mismo equipo.

| Magnitud | Método previsto |
|---|---|
| Arranque JVM | Tiempo externo de proceso desde su lanzamiento hasta la salida de Hello, con y sin `-Xint`. |
| Memoria del proceso | Medición externa mientras la JVM queda viva en un punto reproducible. Registrar la métrica y el instrumento de ArcaOS. |
| Hilos, locks y asignación | Repetir con cargas de trabajo definidas por lote, registrar tiempo, número de operaciones y modo de JVM. |
| Interpretado y JIT | Usar el mismo workload largo, registrar calentamiento y separar primera ejecución de estado estable. |
| Archivos y loopback | Medir transferencia de tamaños conocidos, volumen total y tiempo, y registrar estado de caché y tipo de filesystem. |

Conservar cada muestra y al menos diez repeticiones por condición. Calcular mínimo, máximo y mediana. Las pruebas de funcionalidad con un solo byte son comprobaciones de comportamiento, insuficientes para caracterizar transferencia.


## Primera serie comparativa

El 17-12-2026, entre las 22:58:49 y las 22:59:45, se ejecutaron GA5 y el segundo SDK limpio en el mismo equipo físico. ArcaOS reportó OS/2 4.50 revisión 14.103, 2567057408 bytes de memoria física mediante `DosQuerySysInfo` y `VIRTUALADDRESSLIMIT=1536`. La JVM de GA5 vio 6 procesadores. Se usó Odin 0.8.9 aislado, Client VM, `-Xms16m -Xmx64m` y las mismas clases compiladas previamente con GA5. La secuencia alternó el orden de los runtimes por ronda. Se descartó la primera ronda de calentamiento y se tomaron 10 muestras por condición y runtime. Las compilaciones y las transferencias de auditoría ya habían terminado. La carga ajena a la prueba no se instrumentó.

Los valores son milisegundos, como mediana (mínimo–máximo). El tiempo de proceso se midió desde REXX alrededor de la invocación con salida redirigida. El tiempo de carga se tomó de `System.nanoTime()` en `Baseline`. La prueba GC ejecutó 20 000 asignaciones de 8192 bytes. Los casos de monitor verificaron 40 000 incrementos con 4 hilos y 400 000 con 8 hilos.

| Escenario | GA5 | SDK limpio |
|---|---:|---:|
| Inicio con Client/JIT (proceso) | 510.00 (480.00–520.00) | 470.00 (460.00–480.00) |
| Inicio con Client/-Xint (proceso) | 490.00 (480.00–510.00) | 460.00 (450.00–480.00) |
| Asignación y GC (proceso) | 550.00 (530.00–580.00) | 520.00 (500.00–540.00) |
| Asignación y GC (carga) | 59.31 (59.15–73.53) | 58.81 (58.54–87.68) |
| Contención de monitor (4 hilos) (proceso) | 510.00 (490.00–540.00) | 480.00 (470.00–590.00) |
| Contención de monitor (4 hilos) (carga) | 22.58 (22.44–22.93) | 22.62 (22.26–24.52) |
| Contención de monitor (8 hilos) (proceso) | 530.00 (500.00–550.00) | 500.00 (490.00–520.00) |
| Contención de monitor (8 hilos) (carga) | 42.13 (41.78–44.12) | 41.75 (41.63–42.22) |

La mediana de inicio con JIT pasó de 510 a 470 ms en esta serie. Los tiempos internos de asignación y contención quedaron próximos en las medianas. La muestra con `-Xint` mide el inicio de Hello World. La serie siguiente amplía la comparación con cargas sostenidas y transferencias.

Las 100 muestras y el lanzador quedaron en `C:\jdkf0-1215\clean2\performance`. SHA-256 de `measurements.log` `0d0f2eab62ac202db1fbb43362d94a0aa07c42fc1b283680f3cd8ed2ae4a23d8`.


## Transferencias y carga sostenida

El 18-12-2026, de 07:24:25 a 07:26:36, se comparó GA5 con el segundo SDK limpio en el mismo ArcaOS físico con Client VM, Odin 0.8.9 aislado y `-Xms16m -Xmx64m`. Se usó la misma clase compilada con GA5. Se descartó la primera ronda de procesos y se alternó el orden de los runtimes en las 10 rondas medidas. Se confirmó con `DosQueryFSAttach` que la unidad `C:` usa JFS.

Cada transferencia comprobó los 16 MiB byte a byte. La escritura se midió hasta el cierre del archivo sin solicitar sincronización con el disco. La lectura se hizo inmediatamente después, sin vaciar la caché. TCP usó un emisor y un receptor en `127.0.0.1`. La carga de CPU hizo ocho lotes consecutivos de 12 millones de operaciones de mezcla por proceso. Se midió el primer lote y se calculó la mediana por proceso de los lotes 4 a 8. El resultado final coincidió con el cálculo de referencia en C en todas las muestras.

| Escenario | GA5, mediana (mín.–máx.) | SDK limpio, mediana (mín.–máx.) |
|---|---:|---:|
| Archivo, escritura en caché (MiB/s) | 3153.66 (3042.82–3210.67) | 3162.28 (3039.43–3186.56) |
| Archivo, lectura inmediata (MiB/s) | 22.62 (20.93–22.98) | 22.71 (22.24–22.91) |
| TCP loopback (MiB/s) | 89.52 (23.72–294.26) | 82.31 (16.02–223.71) |
| Modo mixto, primer lote (ms) | 26.99 (26.99–27.41) | 26.75 (26.74–27.35) |
| Modo mixto, lotes 4 a 8 (ms) | 25.80 (25.80–26.19) | 25.80 (25.80–25.80) |
| Interpretado, primer lote (ms) | 181.38 (181.37–185.04) | 181.37 (181.37–236.31) |
| Interpretado, lotes 4 a 8 (ms) | 236.30 (236.30–240.05) | 236.30 (236.30–236.33) |

Las medianas de archivo y CPU fueron similares en ambas versiones. La tasa de escritura describe esta prueba con caché del sistema y cierre sin sincronización. En TCP los rangos se solapan ampliamente, lo que impide distinguir una diferencia estable con esta serie.

Las 80 muestras se conservaron en `C:\jdkf0-1215\clean2\performance\throughput.log`, SHA-256 `691e9148b780daa8d274fb34c34c43a1d74167ff660e2aa465a99772c160da8d`. La medición externa por proceso se registra más abajo.


## Memoria virtual comprometida

El 18-12-2026, de 07:36:42 a 07:37:20, se ejecutaron GA5 y el segundo SDK limpio con Client VM, Odin 0.8.9 y `-Xms16m -Xmx64m` en ArcaOS físico. Se usaron la misma clase y DLL compiladas con el SDK de GA5 y GCC 4.5.2. Se alternó el orden por ronda y se conservaron diez procesos por SDK tras la ronda piloto. Se tomaron dos lecturas por proceso, al inicio de la prueba y después de retener y tocar 16 MiB en arreglos Java.

La sonda JNI consultó desde la JVM cada página alineada del intervalo de direcciones de 64 KiB a 1536 MiB, el límite configurado de dirección virtual. Sumó las páginas que `DosQueryMem` marcó como comprometidas, según fueran privadas o compartidas. Por separado registró las páginas rechazadas por el kernel y el subconjunto con errores distintos de `ERROR_INVALID_ADDRESS`. En los 20 procesos medidos, el control de 4 MiB concordó tanto al asignar como al liberar memoria privada. [Contrato de DosQueryMem](https://www.edm2.com/os2api/Dos/DosQueryMem.html)

| Métrica en MiB | GA5, mediana (mín.–máx.) | SDK limpio, mediana (mín.–máx.) |
|---|---:|---:|
| Privada comprometida, inicio | 43.27 (43.27–43.27) | 43.27 (43.27–43.27) |
| Privada comprometida, 16 MiB retenidos | 57.62 (57.62–57.62) | 57.62 (57.62–57.62) |
| Compartida comprometida mapeada, inicio | 44.64 (44.64–44.64) | 44.78 (44.78–44.78) |
| Compartida comprometida mapeada, 16 MiB retenidos | 44.64 (44.64–44.64) | 44.78 (44.78–44.78) |
| Páginas rechazadas por el kernel, inicio | 294.75 (294.75–294.75) | 294.81 (294.81–294.81) |
| Páginas rechazadas por el kernel, 16 MiB retenidos | 294.75 (294.75–294.75) | 294.81 (294.81–294.81) |
| Páginas con otro error, inicio | 4.38 (4.38–4.38) | 4.38 (4.38–4.38) |
| Páginas con otro error, 16 MiB retenidos | 4.38 (4.38–4.38) | 4.38 (4.38–4.38) |
| Heap Java usado, inicio | 0.20 (0.20–0.20) | 0.20 (0.20–0.20) |
| Heap Java usado, 16 MiB retenidos | 16.14 (16.14–16.31) | 16.15 (16.15–16.31) |

GA5 y el SDK limpio registraron la misma memoria privada comprometida en las regiones consultables. La memoria compartida representa páginas mapeadas en el proceso y puede incluir páginas usadas por otras aplicaciones. El recorrido no convierte los errores de consulta en memoria libre ni deduce residencia física. La medición externa por PID se registra más abajo.

El log de 60 lecturas, incluidos los controles, y la sonda se conservan en `C:\jdkf0-1215\clean2\memory`. SHA-256 de `memory.log` `4cb03536cc24f75edd64e120855a9a38ee71fe92790cb0f4427a3cea045acf19`.


## Contadores externos de ArcaOS

El 18-12-2026, de 08:19:23 a 08:20:17, se tomaron 88 lecturas de `C:\sys\bin\MEM.EXE /V /B /L` en el ArcaOS físico. Se usó la misma clase Java compilada con GA5, Client VM, Odin 0.8.9 y `-Xms16m -Xmx64m`. Se alternó el orden por ronda, se descartó el piloto y se conservaron diez rondas por SDK. El observador ejecutó MEM antes de arrancar la JVM, cuando quedó lista, después de reservar y escribir en 16 MiB de arreglos Java y después de que el proceso terminara. Las marcas en disco sincronizaron las fases. MEM muestra contadores del sistema y sus opciones carecen de selector por PID. [Documentación de MEM en ArcaOS](https://www.arcanoae.com/wiki/arcaos/readme/#7.6.19_MEM)

| Variación del contador residente en MiB | GA5, mediana (mín.–máx.) | SDK limpio, mediana (mín.–máx.) |
|---|---:|---:|
| Al iniciar la JVM respecto a antes del arranque | 0.090 (0.086 a 0.090) | 0.090 (0.090 a 0.090) |
| Con 16 MiB retenidos respecto a antes del arranque | 0.090 (0.086 a 0.090) | 0.090 (0.090 a 0.090) |
| Durante la retención respecto a la JVM ya iniciada | 0.000 (0.000 a 0.004) | 0.000 (0.000 a 0.000) |
| Después de salir respecto a antes del arranque | 0.010 (0.008 a 0.012) | 0.010 (0.008 a 0.012) |

| Variación del contador virtual en MiB | GA5, mediana (mín.–máx.) | SDK limpio, mediana (mín.–máx.) |
|---|---:|---:|
| Descenso de memoria virtual disponible durante el arranque | 15.469 (15.465 a 15.473) | 15.531 (15.527 a 15.535) |
| Descenso adicional al retener 16 MiB en Java | 16.547 (16.547 a 16.551) | 16.547 (16.547 a 16.547) |
| Descenso restante tras salir de la JVM | 0.061 (0.059 a 0.062) | 0.061 (0.059 a 0.062) |


El contador residente del sistema cambió alrededor de 0,09 MiB al iniciar cada JVM y apenas cambió al tocar los 16 MiB. El contador virtual disponible sí descendió 16,547 MiB adicionales en ambos casos. Esta serie aporta una comparación externa de los contadores globales. La medida por PID se obtuvo después con GETRAM.

Los archivos originales, la clase, los lanzadores y `resident.log` quedaron en `C:\jdkf0-1215\clean2\resident`. SHA-256 de `resident.log` `ab52b982a62ffc8439fb3885233bc01af9002df62181678d50212c27db68ff66` y de la extracción `resident-virtual.log` `ab071a023978237129a7c7b52e6e72e3f83d2dafe9a6fedd0167637eb8c75bd0`.


## RAM presente por PID

El 18-12-2026, de 16:56:12 a 16:57:58, se midió con `GETRAM 1 1` de IBM Theseus 4.001 desde un proceso externo. El instrumento se ejecutó desde un directorio aislado. Se recogieron dos lecturas por cada una de las diez JVM de cada SDK, tras descartar un piloto por SDK. Se alternó GA5 y el build limpio por ronda. En cada proceso se consultó el PID publicado por la JVM al iniciar y después de tocar y retener 16 MiB de arreglos. Se usó Client VM, Odin 0.8.9 y `-Xms16m -Xmx64m`.

GETRAM cuenta páginas presentes en RAM y atribuye a cada PID las categorías privada y compartida propia, según la documentación `theseus4.inf` del paquete. Cada lectura se vinculó al PID de la JVM mediante su fila `JAVA`. Las cifras son MiB de páginas de 4 KiB, como mediana (mínimo–máximo). [Archivo de IBM Theseus](https://hobbes.os2voice.org/sw/util/memory/index.html)

| Métrica | GA5 | SDK limpio |
|---|---:|---:|
| RAM privada presente, JVM al inicio | 3.029 (3.027–3.031) | 3.039 (3.035–3.039) |
| RAM compartida atribuida, JVM al inicio | 8.145 (8.145–8.148) | 8.164 (8.164–8.164) |
| RAM privada presente, 16 MiB tocados y retenidos | 3.033 (3.031–3.035) | 3.043 (3.039–3.043) |
| RAM compartida atribuida, 16 MiB tocados y retenidos | 24.684 (24.684–24.684) | 24.699 (24.699–24.699) |


Las cifras privadas iniciales difirieron alrededor de 0,01 MiB. En ambos SDK, el aumento tras tocar los arreglos apareció en la categoría compartida que GETRAM atribuye al PID. Se trata de instantáneas de RAM presente con la política de atribución de Theseus.

La evidencia se conserva en `C:\jdkf0-1215\close\ram`. SHA-256 de `pidram.log` `f08056f12112ff1fa2c075c4fb11e50f347440f04a3ecd3e2d34c3a7555ed160`. SHA-256 de `thes4001.exe` `fc56ecaef3f23c41ea6190ec5e0781a02dc1bf3bea250d9302fce8eb72d4c85e`.
