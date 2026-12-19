# F1 · Matriz ordinaria y evidencia para F2

El 18 de diciembre de 2026 se compiló y ejecutó la matriz ordinaria en dos directorios limpios del ArcaOS físico, OS/2 4.50 revisión 14.103, con seis CPU visibles, GCC 4.5.2, ILINK 5.0 y kLIBC. Cada directorio ejecutó tres iteraciones de los casos de memoria, hilos y ABI. Los tres grupos devolvieron código 0 en ambos directorios. Se verificó el SHA-256 de cada transferencia. [Procedimiento de las sondas](../../test/sondas/README.md)

| Contrato | Evidencia y decisión propuesta para F2 |
|---|---|
| Memoria privada | Pasaron 18 casos de ciclo básico, memoria alta y reserva exacta. Usar `DosAllocMem`, `DosSetMem` y `DosFreeMem` como candidatos del ciclo básico. Considerar `DosAllocMemEx` con `OBJ_LOCATION` y su liberación emparejada cuando el consumidor exija dirección exacta. El manual CP1 de IBM exige flags de acceso o `PAG_DEFAULT` en `DosSetMem` para una página comprometida. Queda por decidir el mecanismo para consumidores de `MEM_PROT_NONE` que necesiten preservar contenido. [F1-MEM](F1-memoria.md) |
| Arranque y coordinación de hilos | En seis controles, `CREATE_SUSPENDED` mantuvo bloqueado el inicio del trabajador. La espera en su evento devolvió 640 y `DosWaitThread(DCWW_NOWAIT)` devolvió 294. La primera reanudación devolvió 0 y una segunda sobre el hilo ya reanudado devolvió 90 (`ERROR_NOT_FROZEN`). Los 198 trabajadores completaron sus ciclos. Usar arranque suspendido y semáforos como candidatos para creación y coordinación. La prueba cubre la reanudación del arranque y deja abierta la suspensión de hilos activos. [F1-HIL y F1-TLS](F1-hilos-tls.md) |
| TLS | La asignación de una posición con `DosAllocThreadLocalMemory` conservó el valor de cada hilo bajo contención y a través de la DLL. Candidato para guardar el estado por hilo. Repetir con la representación real de HotSpot y sus rutas de asociación y retirada de hilos. [F1-HIL y F1-TLS](F1-hilos-tls.md) · [F1-ABI](F1-abi.md) |
| Carga y ABI | Pasaron 12 ciclos LX de carga y descarga con resolución por nombre y comprobaciones de argumentos y retornos. Los controles JNI de GA5 y del SDK limpio constan en F1-ABI. Mantener el ABI histórico y repetir los controles sobre cualquier JVM candidata. La discrepancia de retorno de 64 bits del control IBM sigue registrada en F0. [F1-ABI](F1-abi.md) · [Control IBM](../baseline/F0/pruebas.md) |
| Excepciones | La repetición posterior de F1-EXC pasó 36 casos en dos compilaciones limpias. El fallo de escritura produjo `SIGSEGV` de LIBC Next con `TC_EXIT/127`. El agotamiento de pila en la sonda produjo `TC_EXCEPTION/5`. Conservar ambos tratamientos como observaciones distintas al diseñar el diagnóstico de HotSpot. [F1-MEM](F1-memoria.md) · [F1-EXC](F1-excepciones.md#repetición-completa) |

## Módulos observados

Las 60 capturas coincidieron por escenario entre ambas compilaciones. Se compararon los nombres observados con el manifiesto de 74 binarios del runtime Odin de F0. El cruce quedó vacío. Coincidieron además los imports LX de los cinco artefactos comparados. [Auditoría de Odin en F0](../baseline/F0/dependencias-transitivas.md#distribución-aislada-de-odin-089)

| Punto de captura | Módulos por captura | Capturas |
|---|---:|---:|
| Página comprometida de solo lectura, región alta activa y reserva exacta activa | 16 | 18 |
| Cuatro trabajadores activos y finalización de la sonda de hilos | 16 | 12 |
| ABI antes de la primera carga y después de las descargas | 16 | 18 |
| ABI con la DLL de prueba cargada | 17 | 12 |

## Registros conservados

| Directorio ArcaOS | SHA-256 de `mem.log` | SHA-256 de `thr.log` | SHA-256 de `abi.log` |
|---|---|---|---|
| `C:\jdkf1audit-a` | `c37b0ae51a7a1ffe362098c51234e7617952e04f4f4d63e5d04f91cef39e5472` | `73571ff3fb70b29a592c5af46f2ce75b10e4bfe4578241e5e125a74135052282` | `48bf652c79d77709863b7087671da3e63e02c7adbc910b1524d10ab4b7581fa9` |
| `C:\jdkf1audit-b` | `1de3d89147ffecb3076483823f0204aab869ff0a8e507ed56ec7687bb1bf9b8c` | `5e7f823014b587055a91a090db2cc40baed978f44427919f7079e93ad85fbcb8` | `b61741ae03ad08aa2ae7fcdfc00f7f9948839730846fa391ff6a9f60b13a07a2` |

El [cierre técnico de F1](F1-cierre.md) reúne la matriz por caso, el inventario verificable, los costos observados y las pruebas de integración para F2.
