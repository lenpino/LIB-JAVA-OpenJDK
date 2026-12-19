# Contraste del informe técnico con F0

El [informe del 2 de diciembre](../../investigacion/REPORTE_PORT_OPENJDK6_OS2.md) describe una inspección de fuentes. Este contraste añade la evidencia Git y binaria recopilada en F0. La [hoja de ruta aprobada](../../arquitectura/roadmap.md) fija la secuencia de fases.

| Hallazgo del informe | Evidencia de F0 |
|---|---|
| Identificación como OpenJDK 6 b27 GA5 | El objeto Git `openjdk/` coincide con el del commit histórico de GA5. Los documentos internos del ZIP histórico también coinciden byte a byte con los del repositorio. La equivalencia de los ejecutables queda pendiente de reconstrucción. [Fuentes](fuentes.md) · [Artefactos](artefactos.md) |
| Port híbrido y dependencia de Odin | Los 99 EXE y DLL del SDK son LX. Ambas JVM importan KERNEL32, USER32, ADVAPI32 y WINMM. AWT, red, NIO y sonido tienen imports Win32 específicos. La arista `jawt.dll → jawtos2.dll` muestra una dependencia transitiva. [Imports](imports.csv) · [Mapa](mapa-subsistemas.md) |
| kLIBC y runtime de GCC | `libc065` se declara en los 99 binarios, `gcc446` en 96 y `stdcpp` en 11. Los conteos corresponden a artefactos, incluidas las copias del SDK y su JRE. [Imports](imports.csv) |
| `libwrap`, funciones de registro y SEH | `libwrap.lib` figura en `openjdk/hotspot/make/os2/makefiles/compile.make`. En el ZIP no aparece un módulo importado llamado `libwrap`. Queda pendiente resolver los ordinales de Odin y atribuir las llamadas de registro. `ForceWin32TIB()` está condicionado por `ODIN_FORCE_WIN32_TIB`. El commit `5e600498` desactivó el modo Win32 TIB mediante ese condicional y en el árbol actual solo se hallaron las dos comprobaciones de la macro. La configuración efectiva del binario histórico y el comportamiento de SEH quedan por comprobar. |
| Winsock en reglas y binarios | HotSpot enumera `Wsock32.lib` en sus flags, pero las tablas LX de las dos JVM no declaran `WSOCK32`. El SDK lo declara en las dos copias de `jhprof.dll`. `jnet.dll`, `jnio.dll` y `jdtsock.dll` declaran `WS2_32`. [Imports](imports.csv) |
| Requisito de una imagen Windows | El requisito de build se documenta en el `README` raíz. La plantilla apunta por defecto al JDK de bootstrap y las reglas tienen imports de respaldo para componentes omitidos. El conjunto requerido para un build completo queda pendiente. [Dependencias](dependencias.md) · [F0-003](../../incidencias.md#f0-003) |

La auditoría del ZIP permite identificar interfaces y exportaciones. La reconstrucción y las pruebas en ArcaOS siguen siendo necesarias para observar módulos cargados, comportamiento de SEH, compatibilidad JNI con IBM Java, SWT, Eclipse y rendimiento. [Estado de cierre](cierre.md) · [F0-002](../../incidencias.md#f0-002)
