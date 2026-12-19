# F1-HIL y F1-TLS · Primeros resultados en ArcaOS

Se ejecutó la sonda combinada en el ArcaOS físico, OS/2 4.50 revisión 14.103, con seis CPU visibles, GCC 4.5.2, ILINK 5.0 y kLIBC del entorno de F0. Se usó una pila de 64 KiB por trabajador. Cada ejecución comprende una ronda con un trabajador y ocho rondas con cuatro. [Sonda y procedimiento](../../test/sondas/README.md#f1-hil-y-f1-tls--hilos-sincronización-y-estado-local)

La revisión final pasó las seis ejecuciones, tres por directorio limpio, con 198 trabajadores en total. Ambas compilaciones devolvieron código 0 y las salidas de las iteraciones coincidieron.

| Caso | Observación |
|---|---|
| Semáforo de evento | La espera expiró antes de señalizarlo. Después de señalizarlo una vez, la espera inmediata devolvió éxito. Tras el rearme volvió a expirar. |
| Mutex bajo contención | Cada trabajador recibió 640 (`ERROR_TIMEOUT`) mientras el hilo principal conservaba el mutex. Tras liberarlo, el contador alcanzó 1024 en el control de un trabajador y 4096 por ronda con cuatro trabajadores. |
| TLS | La posición del hilo principal empezó en cero. Las nuevas instancias también empezaron en cero con la misma dirección TLS. Cada trabajador conservó su valor, y el principal conservó el suyo durante todas las rondas. Se liberó la posición al final de cada ejecución. |
| Fin del trabajador | Se verificó primero el evento de finalización. Las 198 consultas posteriores devolvieron 309 (`ERROR_INVALID_THREADID`). El evento es la prueba de finalización y el código se registra por separado. |

El primer directorio, `C:\jdkf1thr-a`, recibió los archivos, pero el lanzador de transferencia conservaba un argumento obligatorio del ensayo anterior y se detuvo antes de compilar. Se corrigió el lanzador. La versión de `C:\jdkf1thr-b` pasó tres ejecuciones. Para la revisión siguiente se acotó la recogida de hilos que todavía figuren activos tras el evento de finalización. Se conservaron ambos resultados.

| Captura en ArcaOS | SHA-256 de `build.log` | SHA-256 de `hilostls.exe` |
|---|---|---|
| `C:\jdkf1thr-b` | `5391a3de75c2a2e6072880057de168c7ee09329625b5f671352ee7f5d9e9b5` | `9094b2a2db3c79cd6874e1e2424535f7d63d6733135aa0a985f5db8ac1d3c0e8` |
| `C:\jdkf1thr-c` | `f8d097052a512f72bf464bb6932e328e059fda3e50c4b5fc116295d3bc8d3882` | `f52b1292bf554c3debe3a3be8a98c71ec160ec700c85f9d9c8fe40b86cd0e2e4` |
| `C:\jdkf1thr-d` | `43f8ae8364e8f735f7a1797443a22b62f464b02215394412ded5d690f6db50e5` | `117b1baf5ab413cc0977ced8d44d55fea251e8d0fcbb42e9d139fa8851cb0d0b` |

Los imports LX directos de la sonda son `DOSCALLS`, `GCC452` y `LIBC063`, los mismos módulos iniciales de la sonda de memoria. La auditoría F1-MEM documenta su cierre estático en este equipo. [Dependencias de F1-MEM](F1-memoria.md#dependencias-y-decisión-provisional)

**Dictamen parcial** · `DosCreateThread`, los semáforos de evento y mutex y `DosAllocThreadLocalMemory` son candidatos para F2 en los escenarios probados. Se verificó progreso con trabajo concurrente en un equipo con seis CPU visibles, con planificación de hilos a cargo del sistema. El acceso TLS desde una DLL quedó verificado en F1-ABI. El arranque suspendido y la captura de módulos durante la sonda de contención se verificaron en la matriz ordinaria posterior. [Resultados de F1-ABI](F1-abi.md) · [Matriz ordinaria](F1-matriz-ordinaria.md)
