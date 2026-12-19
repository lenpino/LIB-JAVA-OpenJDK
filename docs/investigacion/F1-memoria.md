# F1-MEM · Resultados en ArcaOS

## Ciclo básico

El 18 de diciembre de 2026 se compiló la [sonda de memoria privada](../../test/sondas/memoria.c) en el equipo físico ArcaOS, identificado por SSH con comprobación estricta de la clave y por `ver /r` como OS/2 4.50 revisión 14.103. Se usaron GCC 4.5.2, ILINK 5.0, kLIBC y el entorno aislado de F0. Las dos compilaciones usaron `-std=c99 -Wall -Wextra -Werror -O2 -Zomf` y la misma configuración local. Se verificaron por SHA-256 las transferencias de entradas, ejecutables y logs. [Procedimiento y fuentes de IBM](../../test/sondas/README.md)

| Caso | Observación en las seis ejecuciones |
|---|---|
| Reserva y granularidad | La página mide 4096 bytes. Solicitar 8193 bytes dejó consultables 12 288 bytes reservados. |
| Compromiso parcial | Se comprometió la página central. Las dos vecinas seguían reservadas. |
| Protección | La consulta distinguió lectura de lectura/escritura. La lectura en ambos extremos preservó los valores escritos y la escritura volvió a funcionar tras restaurar la protección. |
| Entrada inválida | Combinar `PAG_COMMIT` y `PAG_DECOMMIT` devolvió 87 (`ERROR_INVALID_PARAMETER`) y conservó los flags de la página. |
| Descompromiso y nuevo compromiso | La página volvió a estado reservado y los dos puntos de lectura dieron cero al volver a comprometerla. |
| Liberación | `DosFreeMem` devolvió 0. La consulta posterior devolvió 487 (`ERROR_INVALID_ADDRESS`). |

Se obtuvieron tres `PASS F1-MEM basic` por compilación y código de salida 0 en ambas. La salida de las tres iteraciones fue idéntica entre compilaciones. Los binarios tienen hashes distintos y las tablas LX observadas coinciden en módulos y referencias. Cada ejecutable importa directamente `DOSCALLS`, `GCC452` y `LIBC063`. Las verificaciones posteriores cubren el [cierre transitivo](#dependencias-y-decisión-provisional) y los [módulos en ejecución](F1-matriz-ordinaria.md#módulos-observados).

| Captura en ArcaOS | SHA-256 de `build.log` | SHA-256 de `memoria.exe` |
|---|---|---|
| `C:\jdkf1mem-d` | `67f02455e3a60d3d9c38302da2d9497e299977b8d665df89a2aaa9c5f890dbdb` | `138dfcf4bac1ad368329cb7123992762b4cdf98542f83ab3c41afccab2889a8f` |
| `C:\jdkf1mem-e` | `9a907ed82476cf0672f9681cd45b21cd1748e4227014b528b735389e815de24e` | `6a18c383c22a5628d3520363aec05c58dd213cf72dd7bf073495f26f52ab4995` |

La primera ejecución en `C:\jdkf1mem-c` terminó con código 1 porque la aserción de la sonda exigía que la consulta tras liberar devolviera `PAG_FREE`. Se conservó el log con SHA-256 `e280114d1e9c942e2c53970c0f32c66ba607fba229614e4ec56f160fe0e54a7d`. El retorno 487 figura entre los resultados documentados de `DosQueryMem`. La revisión de la sonda comprueba el éxito de `DosFreeMem` y admite ese retorno o la confirmación explícita de rango libre. [Sonda](../../test/sondas/memoria.c)

## Colocación y protección

Se amplió la matriz con `memcasos.exe`. Se repitieron los cinco escenarios en dos compilaciones limpias, tres veces por compilación, con códigos de salida 0. Las salidas de las iteraciones coincidieron entre ambas compilaciones. [Fuentes y ejecución](../../test/sondas/README.md)

| Escenario | Observación |
|---|---|
| Reserva en memoria alta | `QSV_MAXHPRMEM` informó 922 550 272 bytes. La reserva por defecto quedó en `0x02170000`. Con `OBJ_ANY` quedó en `0x21030000`. El compromiso y la escritura de la página alta pasaron. |
| Dirección obligatoria | `DosAllocMemEx` con `OBJ_LOCATION` devolvió 8 (`ERROR_NOT_ENOUGH_MEMORY`) para la dirección ocupada y conservó el byte de control. Tras liberarla, devolvió 0 y reservó exactamente `0x02170000`. `DosFreeMemEx` devolvió 0. |
| Escritura en página de solo lectura | Dos fallos por ejecución, ambos `XCPT_ACCESS_VIOLATION` (`0xc0000005`), con acceso de escritura, la dirección esperada y EIP registrado. El handler restauró escritura y la instrucción completó el acceso. |
| Lectura de página descomprometida | Dos fallos por ejecución, ambos `XCPT_ACCESS_VIOLATION`, con acceso de lectura, la dirección esperada y EIP registrado. El handler volvió a comprometer la página y la instrucción leyó cero. |

El header `os2emx.h` del compilador declara `OBJ_ANY`. La referencia del Toolkit remite a la sección «New OBJ_ANY Memory Attribute» del suplemento SMP de IBM para el límite de 512 MiB. El header documenta también `OBJ_LOCATION`, el parámetro de entrada y salida de `DosAllocMemEx` y el uso de `DosFreeMemEx`. Para los fallos se contrastaron las secciones `DosSetExceptionHandler` y `DosUnsetExceptionHandler` del manual CP1 y el header IBM `BSEXCPT.H`.

La primera compilación de los casos ampliados, en `C:\jdkf1mem-f`, falló por falta de `INCL_DOSERRORS` y por un inicializador incompleto bajo `-Werror`. Se corrigieron ambos errores y se retuvo el log SHA-256 `6a34039e25930357e321468a74ef8f7f09cbdb6f3404622f7681bffee836cc73`.

| Captura en ArcaOS | SHA-256 de `build.log` | SHA-256 de `memcasos.exe` |
|---|---|---|
| `C:\jdkf1mem-g` | `06c18b9e4b93149151911a57b908d6e83a4a46edb79b11b583d4263909791fe0` | `3c2801eb74c2fc3ae32ac2a944d57d6248e0cea875f72dc3fa1ce3bf42023a72` |
| `C:\jdkf1mem-h` | `a225afcb46e1e7ea4df2517df5cafb2183314d38c69a49bb5fc63add69f62105` | `633edce62f4c6386cd6617de3202e16cff73f0a902a12cbec800badaf4e3587e` |

## Dependencias y decisión provisional

Los imports directos de las dos sondas son `DOSCALLS`, `GCC452` y `LIBC063`. Se verificaron por SHA-256 y se inspeccionaron las tablas LX de las ocho DLL físicas del cierre transitivo. `GCC452` introduce `GCC1` y `LIBCN0`. `LIBC063` pasa por `LIBC066` a `LIBCN0`. `LIBCN0` añade `KBDCALLS`, `VIOCALLS` y `NLS`, cuyas tablas apuntan a `DOSCALLS`, el módulo virtual del kernel. El cierre de imports estáticos carece de módulos de Odin.

Los ordinales 171 y 177 de `LIBC063` reenvían por `LIBC066` a las entradas de `DosAllocMemEx` y `DosFreeMemEx` en `LIBCN0`. El runtime resuelto por las tablas es LIBC Next 0.1.15-git, build del 28 de octubre de 2026. [Identificación de DOSCALLS en la auditoría F0](../baseline/F0/dependencias-transitivas.md)

**Dictamen parcial** · La evidencia favorece `DosAllocMem` para reservas ordinarias y `DosAllocMemEx` con `OBJ_LOCATION` como candidato de kLIBC para una dirección obligatoria en F2. La prueba de dirección exacta cubre un caso de colisión y uno de reutilización de una página baja con el runtime ensayado. Los casos de recuperación verifican fallos de protección de datos en el hilo actual. Las capturas de módulos de los casos ordinarios se completaron en una repetición posterior. [Matriz ordinaria](F1-matriz-ordinaria.md) · [Estado de F1-EXC](F1-excepciones.md)
