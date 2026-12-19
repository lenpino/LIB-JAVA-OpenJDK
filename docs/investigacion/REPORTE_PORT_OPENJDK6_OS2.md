# Informe técnico: estrategia de port nativo de OpenJDK 6 a OS/2

**Fecha del análisis:** 2026-12-02  
**Ámbito:** OpenJDK 1.6 del repositorio `LIB-JAVA-OpenJDK`; se excluye del análisis todo artefacto de otras versiones de Java.  
**Modo:** inspección estática de archivos, makefiles, scripts y símbolos. No se compiló ni se ejecutaron pruebas. El único archivo creado es este informe.

## Resumen ejecutivo

El repositorio contiene una plataforma OS/2 propia para OpenJDK 6, pero no un port completamente nativo. Los makefiles reconocen `PLATFORM=os2` y existen fuentes específicas de OS/2 para HotSpot, inicialización de DLL, fuentes y ajustes de memoria. Sin embargo, `jdk/make/common/Defs-os2.gmk` selecciona `PLATFORM_SRC=windows` y `HPIS=windows`; HotSpot compila juntos código de `src/os/windows` y `src/os/os2`. El port actual, por tanto, es una adaptación OS/2 que reutiliza Win32 a través de Odin32.

**Eliminar Odin32 es técnicamente viable, pero es un port de plataforma de tamaño considerable.** No basta con retirar `libwrap`: hay que sustituir o excluir la capa Windows que resuelve procesos, hilos, memoria virtual, DLL, red, AWT/Java2D y multimedia. Los puntos de entrada OS/2 existentes y las llamadas `Dos*` de HotSpot dan una base útil para avanzar por subsistemas.

**Eliminar kLIBC también es posible en principio, pero no es una meta práctica para la primera versión nativa.** La documentación exige LIBC 0.6.5 y el runtime de GCC 4; las reglas invocan `gcc`/`g++`, usan opciones EMX/GCC y el arranque de DLL llama al CRT de GCC. `VAC308` aparece como backend de enlace de EMX en una receta que sigue usando GCC, no como selección de compilador VAC++. Mantener GCC+kLIBC mientras se retira Odin reduce mucho el alcance.

**Recomendación:** crear una rama de trabajo `os2-native` desde el estado OS/2 existente y retirar Odin de forma incremental. No iniciar desde el backend Solaris/Linux como base completa: el propio build OS/2 selecciona Windows, y la capa OS/2 existente usa semánticas explícitas como `DosQuerySysInfo`, `DosQuerySysState`, `DosSetExtLIBPATH` y el modelo de arenas de OS/2. Las implementaciones POSIX pueden servir como referencia puntual, pero no sustituyen sin adaptación esa capa.

## 1. Alcance, estructura y estado de ramas

### Estructura relevante

| Ruta | Contenido en el ámbito de OpenJDK 6 |
|---|---|
| `openjdk/` | Árbol principal de OpenJDK 6 y su build de GNU make. |
| `openjdk/hotspot/` | VM HotSpot, compiladores JIT, ensamblador y capas de sistema operativo. Incluye `make/os2`, `src/os/os2` y `src/os_cpu/os2_x86`. |
| `openjdk/jdk/` | Clases y bibliotecas nativas del JDK; contiene `make/common/Defs-os2.gmk` y `src/os2`. |
| `openjdk/langtools/`, `corba/`, `jaxp/`, `jaxws/` | Componentes adicionales coordinados por el `openjdk/Makefile`. CORBA tiene reglas OS/2 separadas. |
| `doc/README.OS2`, `doc/CHANGES.OS2` | Requisitos, limitaciones y cambios documentados del port OS/2. |
| `icedtea-web/` | Complemento empaquetado en el repositorio; mantiene su propio fragmento `ODIN.kmk` y código OS/2 que incluye compatibilidad Win32. Se incluye solo al evaluar la eliminación de Odin del repositorio completo, no como parte del VM/JDK base. |

Inventario de fuentes OS/2 encontrado:

| Área | Archivos encontrados | Evidencia |
|---|---:|---|
| HotSpot OS | 2 | `openjdk/hotspot/src/os/os2/vm/` |
| HotSpot x86 OS/2 | 5 | `openjdk/hotspot/src/os_cpu/os2_x86/vm/` |
| Reglas HotSpot OS/2 | 17 | `openjdk/hotspot/make/os2/` |
| `jdk/src/os2` | 6 | Cuatro fuentes C/C++ y dos configuraciones de fuentes. |

El port se mantiene **como archivos y reglas OS/2 dentro del árbol**, no como una rama Git llamada `os2`. La consulta de ramas muestra `master`, `origin/master` y `origin/vendor`; no hay una rama `os2`. `doc/CHANGES.OS2` y los avisos de copyright “OS/2 parts” en los makefiles y fuentes registran el delta. No se encontró una pila separada de parches `.patch`/`.diff` dentro de `openjdk/`; la implementación está integrada directamente en las fuentes.

### Identidad del árbol

`doc/README.OS2` identifica el producto como **OpenJDK 6, versión 1.6.0 Build 27 GA5**. El análisis usa ese documento, el árbol `openjdk/` y sus archivos de build como evidencia de versión y plataforma.

## 2. Sistema de build y plataforma efectiva

### Build de OpenJDK

`openjdk/Makefile` orquesta `hotspot`, `langtools`, `corba`, `jaxp`, `jaxws` y `jdk`, e incluye reglas compartidas y específicas de cada componente. Para OS/2, `openjdk/jdk/make/common/shared/Platform.gmk` detecta `SYSTEM_UNAME=OS/2` y establece `PLATFORM=os2`; existen definiciones dedicadas `Defs-os2.gmk` para JDK y CORBA.

La receta de `doc/README.OS2` pide GCC 4.5.2, ILINK 5.0, Odin32 SDK/runtime, Ant y JAXB. También pide la imagen `j2sdk-image` de un build Windows de OpenJDK 6 para “parts still missing from the OS/2 port”. Esto confirma que el producto descrito no era autocontenido a partir de fuentes OS/2.

### Compilador, linker y flags

| Elemento | Evidencia de OpenJDK 6 OS/2 | Consecuencia |
|---|---|---|
| Compilador | `hotspot/make/os2/makefiles/compile.make` fija `CC=gcc`, `CXX=g++`; las reglas JDK contienen opciones y avisos GCC. | La ruta soportada es GCC para x86 de 32 bits, no VAC++/Watcom. |
| CPU/objeto | `-march=i486`, `-mtune=generic`, `-Zomf`; HotSpot usa `-Zhigh-mem`, `-Zno-fork` y `-Zno-unix`. | Hay dependencia del formato y herramientas EMX/OMF, además del ABI del compilador. |
| C++ HotSpot | `-fno-rtti`, `-fno-exceptions`, `-fcheck-new` y defines `TARGET_COMPILER_gcc`. | El arranque, ensamblador y código condicionado por compilador requieren adaptación para cambiar de toolchain. |
| Linker | `EMXOMFLD_TYPE` selecciona reglas para `WLINK` o `VAC308`; `doc/README.OS2` exige el linker VAC308 a través de GCC y advierte sobre problemas de WLINK/ILINK. | VAC308 se usa como backend de enlace; cambiar a VAC++ no está demostrado ni resuelto por estas reglas. |
| Odin SDK | `compile.make`, `Defs-os2.gmk` y `Defs-os2` de CORBA añaden rutas de headers/libs de Odin y bibliotecas Win32/Odin. | Quitar el runtime no basta: el build exige actualmente el SDK para compilar y enlazar. |

En JDK y CORBA, `Defs-os2.gmk` establece `PLATFORM_SRC=$(...)/src/windows`, deja `PLATFORM_SRC_OS2` como árbol separado para fuentes sustitutas, y fija `HPIS=windows`. El build HPI de `jdk/make/java/hpi/windows/Makefile` usa `THREADDIR=windows_threads` y nombra `jhpi` para OS/2. Así, la plataforma de salida es OS/2, pero una parte grande del código de plataforma es Windows.

HotSpot tiene makefiles OS/2, pero `hotspot/make/os2/makefiles/vm.make` incluye rutas de `src/os/windows/vm`, `src/os/os2/vm`, `src/os_cpu/windows_x86/vm` y `src/os_cpu/os2_x86/vm`. `compile.make` define simultáneamente `TARGET_OS_FAMILY_windows` y `TARGET_OS_FAMILY_os2`, además de `TARGET_COMPILER_gcc`. Es una combinación de capas, no el backend Solaris/Linux.

El build HotSpot admite las variantes `core`, `kernel`, `compiler1`, `compiler2` y `tiered` (`hotspot/make/os2/build.make`). `core` es un candidato para una VM sin compiladores JIT; el árbol admite además ejecución interpretada con `-Xint`. La existencia de esa variante hace viable un primer hito de intérprete, pero no demuestra por sí sola que la salida completa se pueda enlazar sin las dependencias Odin actuales.

## 3. Auditoría de Odin32 y Win32

### Métricas de referencias

Los conteos siguientes son coincidencias textuales con `rg`, no conteos de símbolos de binarios. Se buscaron los marcadores indicados en las fuentes/build de OpenJDK 6; las métricas de API se limitaron a los directorios de plataforma Windows que el build OS/2 selecciona o comparte. Pueden incluir comentarios y no equivalen a una inspección de tablas de importación.

| Búsqueda | Resultado | Ámbito |
|---|---:|---|
| Marcadores Odin: `Odin32`, `os2wrap`, `odinlx`, `RegisterLxDll`, `UnregisterLxDll`, `CheckVersionFromHMOD`, `ForceWin32TIB`, `SDK_ODIN`, `PATH_SDK_ODIN` | **76 líneas en 23 archivos** | Fuentes/reglas OpenJDK 6, entorno de build y el complemento IcedTea-Web. |
| Inclusiones `#include ... windows.h` | **83 líneas en 80 archivos** | `hotspot/src/os/windows`, `hotspot/src/os_cpu/windows_x86`, `jdk/src/windows/native`. |
| Win32 memoria: `VirtualAlloc`, `VirtualFree`, `VirtualProtect`, `VirtualQuery`, `MapViewOfFile`, `UnmapViewOfFile` | **38 líneas en 2 archivos** | HotSpot Windows OS/CPU y OS/2 compartidos. |
| Win32 hilos/sincronización: `CreateThread`, `ResumeThread`, `SuspendThread`, `WaitForSingleObject`, `CreateEvent`, `CreateSemaphore`, `Sleep` | **49 líneas en 5 archivos** | HotSpot Windows OS/CPU y OS/2 compartidos. |
| Excepciones/SEH: `__try`, `__except`, `SetUnhandledExceptionFilter`, `AddVectoredExceptionHandler`, `EXCEPTION_ACCESS_VIOLATION`, `EXCEPTION_STACK_OVERFLOW` | **32 líneas en 5 archivos** | HotSpot Windows OS/CPU y glue OS/2. |
| Archivos/procesos JDK: `CreateFile`, `CreateProcess`, `ReadFile`, `WriteFile`, `FindFirstFile`, `GetFileAttributes`, `MoveFile`, `DeleteFile` | **33 líneas en 10 archivos** | Fuentes nativas Windows del JDK seleccionables por OS/2. |
| Red JDK: `WSASocket`, `socket`, `connect`, `bind`, `listen`, `accept`, `select`, `ioctlsocket`, `WSAStartup` | **337 líneas en 19 archivos** | `jdk/src/windows/native/java/net`, `sun/nio/ch` y transporte. `socket` es una coincidencia amplia. |
| Gráficos: `CreateWindowEx`, `GetDC`, `CreateCompatibleDC`, `BitBlt`, `TextOut`, `CreateFont`, `GetMessage`, `DispatchMessage`, `RegisterClass` | **106 líneas en 35 archivos** | AWT/Java2D Windows seleccionable por la receta OS/2. |

### Librerías enlazadas por los makefiles OS/2

Los nombres son los imports que aparecen en reglas activadas para OS/2; no todos se usan en cada ejecutable. El build contiene varios módulos y reglas globales, por lo que la tabla localiza la dependencia en lugar de sumar imports duplicados.

| Componente | Librerías indicadas por el makefile OS/2 | Evidencia |
|---|---|---|
| HotSpot | `kernel32.lib`, `user32.lib`, `gdi32.lib`, `winspool.lib`, `comdlg32.lib`, `advapi32.lib`, `shell32.lib`, `ole32.lib`, `oleaut32.lib`, `Wsock32.lib`, `winmm.lib`, `libwrap.lib` | `hotspot/make/os2/makefiles/compile.make` |
| JDK y CORBA, lista común | `kernel32.lib`, `user32.lib`, `advapi32.lib`, `minivcrt.lib`, `ntdll.lib`, `libwrap.lib` | `jdk/make/common/Defs-os2.gmk`, `corba/make/common/Defs-os2.gmk` |
| AWT/Java2D | Incluye los imports Win32 `kernel32`, `advapi32`, `user32`, `gdi32`, `shell32`, `comdlg32`, `version`, `mpr`, `rasapi32`, `winmm`, `winspool`, `secur32`, `oleacc`, `oledlg`, además de `imm32os2`, `ole32`, `guidlib` y `ddraw` | `jdk/make/sun/awt/Makefile`, bloque `PLATFORM=os2` |
| Red/NIO/JPDA | `ws2_32.lib` en las reglas OS/2 de `java/net`, `java/nio` y el transporte JPDA; HotSpot usa además el nombre `Wsock32.lib` | `jdk/make/java/net/Makefile`, `jdk/make/java/nio/Makefile`, `jdk/make/jpda/transport/socket/Makefile`, `hotspot/.../compile.make` |
| Java Sound | `dsound.lib`, `winmm.lib`, `user32.lib`, `ole32.lib` | `jdk/make/javax/sound/jsoundds/Makefile`; compila `PLATFORM_API_WinOS_DirectSound.cpp` |

Esto cubre las referencias solicitadas a `kernel32`, `user32`, `gdi32`, `advapi32`, `ws2_32` y `winmm`. El nombre `Wsock32.lib` también aparece en HotSpot. La presencia de `ws2_32.lib` en reglas OS/2 junto con `Wsock32.lib` en HotSpot obliga a auditar compatibilidad de Winsock y la tabla de imports de cada DLL producida.

### Acoplamiento por subsistema

| Subsistema | Archivos críticos y evidencia | Trabajo para eliminar Odin |
|---|---|---|
| **HotSpot: inicialización y carga de DLL** | `hotspot/src/os/os2/vm/os_os2_init.cpp` declara que redirige `_DLL_InitTerm` a `DllMain`, invoca `_CRT_init`, `__ctordtorInit`, `CheckVersionFromHMOD`, `ForceWin32TIB`, `RegisterLxDll`/`UnregisterLxDll` y ajusta `BEGINLIBPATH`. `jdk/src/os2/native/common/jdk_DllMain.cpp` replica el puente para DLL del JDK. | Implementar inicio/terminación nativos LX, ciclo de vida C/C++, búsqueda de dependencias y destructores sin registrar DLL PE con Odin. |
| **HotSpot: threads, memoria, excepciones** | `hotspot/src/os/windows/vm/os_windows.cpp`, `osThread_windows.cpp`, `threadCritical_windows.cpp`, `hotspot/src/os_cpu/windows_x86/vm/os_windows_x86.cpp` están en la ruta compartida. `os_os2.cpp` añade funciones OS/2 como `DosQueryModFromEIP`, `DosQuerySysState` y cálculo de memoria asignable. | Sustituir la capa Win32 y hacer equivalentes las reglas de reserva/commit/protección, hilos, TLS, espera, stack guards y safepoints. |
| **JIT/ensamblador** | `hotspot/src/os_cpu/os2_x86/vm/os2_x86_32.s` y cuatro headers x86 OS/2 acompañan el código compartido `cpu/x86`; `vm.make` incluye las fuentes Windows y OS/2. El build ofrece variantes C1/C2/tiered además de `core`. | Mantener primero el intérprete; después validar trampolines, convenciones de llamada, atomics, safepoints y generación de código C1/C2 con el ABI nativo. |
| **`java.io` y `Process`** | `jdk/src/windows/native/java/io/WinNTFileSystem_md.c`, `Win32FileSystem_md.c`, `FileInputStream_md.c`, `FileOutputStream_md.c`; `jdk/src/windows/native/java/lang/ProcessImpl_md.c` usa `CreateProcess`. `doc/CHANGES.OS2` incluso registra una corrección de `WinNTFileSystem.getSpace()` atribuida a Odin. | Portar rutas, metadatos, handles, directorios, permisos, procesos, entorno, espera y códigos de salida al modelo OS/2. |
| **`java.net`, `java.nio`, JPDA** | `jdk/src/windows/native/java/net/net_util_md.c`, `TwoStacksPlainSocketImpl.c`, `NetworkInterface.c`; `jdk/src/windows/native/sun/nio/ch/WindowsSelectorImpl.c`, `SocketChannelImpl.c`, `FileDispatcher.c`, `MappedByteBuffer.c`. Los archivos `jdk/src/os2/native/java/net/net_util_md_init.c` y `jdk/src/os2/transport/socket/socket_md_init.c` solo cubren inicialización/registro DLL con Odin. | Mantener la API Java y reemplazar Winsock, selectores, mapeo de archivos, interfaces de red y carga de transportes JPDA por una capa OS/2. |
| **`java.util.zip`** | Las fuentes de ZIP y zlib están bajo `jdk/src/share/native/java/util/zip/`; no apareció una implementación ZIP OS/2 separada. | Menor acoplamiento directo a Odin, pero sigue dependiendo del CRT/build OS/2 y de los contratos de I/O del JDK. Validar encoding de paths, handles y errores al integrar con el nuevo `java.io`. |
| **Security/registry** | Entre los fuentes Windows están `sun/security/mscapi/security.cpp`, `sun/security/provider/WinCAPISeedGenerator.c`, `sun/security/krb5/WindowsDirectory.c`, `sun/security/smartcardio/pcsc_md.c` y `com/sun/security/auth/module/nt.c`. `doc/CHANGES.OS2` dice que `java.util.prefs.Preferences` usa el registro Open32 en OS/2. | Separar APIs Windows opcionales (CryptoAPI, credenciales, SmartCard, registry) de proveedores Java portables; portar o desactivar las funciones no disponibles sin Win32. Confirmar en el build final qué módulos se activan para `PLATFORM=os2`. |
| **AWT, Java2D, impresión, fuentes** | Para `PLATFORM=os2`, `jdk/make/sun/awt/Makefile` incluye `FILES_c_windows.gmk` y usa `vpath` a `src/windows/native/sun/windows` y `java2d/windows`; enlaza GDI, DirectDraw, impresión y bibliotecas Win32. `jdk/src/os2/native/sun/font/fontpath_os2.c` solo cubre el descubrimiento de fuentes mediante wrappers Odin. No se encontró un árbol `jdk/src/os2/native/sun/os2` con peers PM en esta revisión. | Una salida realmente libre de Odin necesita un backend AWT/Java2D nativo PM o un alcance headless. Reutilizar el backend Windows mantiene dependencia Win32. |
| **Multimedia** | `jdk/make/javax/sound/Makefile` activa MIDI/ports en OS/2; `jsoundds/Makefile` enlaza DirectSound/WinMM y compila `PLATFORM_API_WinOS_DirectSound.cpp`. `doc/CHANGES.OS2` menciona históricamente audio/MIDI mediante DART. | El build actual apunta a DirectSound vía Odin, mientras que el changelog registra DART; resolver esta diferencia del snapshot y definir una única interfaz nativa (por ejemplo, DART) antes de cerrar audio. |

### Excepciones y SEH

No apareció una llamada `DosSetExceptionHandler` en las fuentes OS/2 inspeccionadas. En cambio, HotSpot Windows usa `__try`/`__except`, `SetUnhandledExceptionFilter`, `AddVectoredExceptionHandler` y códigos como `EXCEPTION_ACCESS_VIOLATION`; `os_os2_init.cpp` llama condicionalmente `ForceWin32TIB()` para habilitar `__try/__except`. `doc/CHANGES.OS2` atribuye a Odin varios defectos históricos de páginas guard y excepciones.

Por eso, la migración exige diseñar y probar el contrato de excepciones OS/2 de nuevo; no se debe asumir equivalencia mecánica entre SEH Win32 y el registro de handlers de OS/2. Para la VM, las excepciones incluyen fallos de página usados por barreras, stack overflow, safepoints y crash handling.

## 4. Auditoría de kLIBC y del runtime C/C++

| Evidencia | Efecto |
|---|---|
| `doc/README.OS2` exige LIBC 0.6.5 y las bibliotecas runtime de GCC 4. | kLIBC forma parte de la distribución soportada, no solo de una herramienta de desarrollo. |
| `LocalEnv.tpl.cmd` documenta rutas opcionales de kLIBC debug/log-check; `env.cmd` puede anteponerlas a `BEGINLIBPATH` y definir `LIBC_STRICT_DISABLED`. | El runtime se carga en los procesos y forma parte del entorno de ejecución/debug. |
| `hotspot/make/os2/makefiles/compile.make` fija GCC/G++; `jdk/make/common/Defs-os2.gmk` usa flags GCC y define `_POSIX_SOURCE`, `_POSIX_C_SOURCE`, `_EMX_SOURCE`, `_XOPEN_SOURCE` y `_SVID_SOURCE`. | Hay mezcla de Win32, APIs OS/2 y headers/funciones del runtime POSIX/EMX. No es un build portable puro de OS/2. |
| `hotspot/src/os/os2/vm/os_os2_init.cpp` llama `_CRT_init`, `__ctordtorInit`, `__ctordtorTerm` y `_CRT_term` para el runtime GCC; el camino no-GCC tiene `#error`. | El glue de inicialización de DLL está condicionado explícitamente por el CRT/compiler GCC. |
| `-Zhigh-mem`, `DosQuerySysInfo(QSV_MAXHPRMEM/MAXPRMEM)` y la lógica `allocatable_physical_memory()` están en flags/código OS/2. | El ajuste de memoria alta está implementado como comportamiento OS/2 y linker/VM; no es por sí mismo una API exclusiva de kLIBC. Sustituir el CRT requeriría comprobar cómo se comportan sus asignadores y heaps con estas arenas. |
| El repositorio incluye `libs/freetype/lib/freetype.lib`. | Es una biblioteca binaria; esta inspección no determina su ABI ni si importa el CRT actual. Debe auditarse/reconstruirse al cambiar toolchain/runtime. |

### Viabilidad de retirar kLIBC

**Técnica:** no hay una imposibilidad arquitectónica que obligue a que toda llamada al kernel pase por kLIBC: el código OS/2 ya llama APIs `Dos*`. Sin embargo, el port actual necesita una libc y un runtime C++ que soporten el compilador, ABI de objetos y arranque de DLL elegidos.

**Práctica:** migrar a OpenWatcom o VAC++ no sería una sustitución de una variable de make. HotSpot llama GCC directamente, usa flags GCC, macros `TARGET_COMPILER_gcc`, ensamblador x86 y glue CRT GCC; las reglas de JDK compilan también C++. Habría que portar el sistema de build, las llamadas específicas del compilador, el ABI C/C++, la inicialización de DLL y las dependencias binarias. El texto de `README.OS2` describe GCC 4.5.2 junto con `EMXOMFLD_TYPE=VAC308`/ILINK, lo que confirma que VAC308 ya es una opción de linker dentro del build GCC, no una alternativa completa de compiler.

**Recomendación:** mantener GCC+kLIBC hasta que exista una VM/JDK sin Odin con imports nativos y pruebas estables. Reabrir la eliminación de kLIBC solo como proyecto de toolchain/runtime independiente y después de medir qué bibliotecas binarias pueden reconstruirse.

## 5. Estrategia de port recomendada

Partir del estado OS/2 actual conserva los ajustes de memoria, nombres DLL, inicialización y configuración que ya resolvieron problemas concretos del port. Se recomienda crear una nueva rama de trabajo `os2-native` desde `master` para que el trabajo sea revisable; esa rama no existe ahora. Reutilizar Solaris/Linux por piezas donde haya código realmente portable, pero mantener la selección y el ciclo de vida de OS/2 como capa de plataforma explícita.

### Hoja de ruta con hitos verificables

| Fase | Trabajo | Criterio de salida verificable |
|---|---|---|
| **0. Baseline y mapa de imports** | Congelar una versión identificable del árbol OpenJDK 6; registrar herramientas, archivos de build y fuentes heredadas por cada módulo. Inventariar imports de todas las DLL/EXE actuales y su procedencia Odin. | Build actual reproducible o sus bloqueos documentados; lista por artefacto de imports Win32/Odin, CRT, símbolos exportados y nombres DLL OS/2. |
| **1. HotSpot mínimo, intérprete/headless** | Reemplazar inicialización `RegisterLxDll`/`DllMain`, memoria, hilos, espera, excepciones, loader y launcher de consola. Usar `Variant=core` como candidato y `-Xint`; mantener kLIBC. Excluir GUI/audio del producto mínimo. | Arrancar una JVM LX sin Odin y ejecutar pruebas de bytecode/GC/hilos/stack/crash; tabla de imports sin `libwrap`, referencias Odin ni símbolos Win32 que dependan de Odin. No declarar logrado hasta validar imports y estabilidad bajo SMP. |
| **2. Core JDK sin Odin** | Portar `java.io`, `Process`, `java.net`, `java.nio`, transports JPDA y utilidades nativas requeridas; reemplazar `HPIS=windows` y la selección `PLATFORM_SRC=windows` para los módulos portados. Preservar ZIP/zlib compartido y revisar seguridad/providers. | Compilar y ejecutar las pruebas seleccionadas de CLI, I/O, procesos, sockets, selectores, JAR/ZIP y JNI con solo imports OS/2+kLIBC; ningún JAR/DLL requerido debe cargar Odin. |
| **3. JIT** | Habilitar primero C1 y después C2/tiered sobre la capa OS/2 probada; auditar `os2_x86_32.s`, atomics, llamadas, safepoints, stack walkers y excepciones en código generado. | Cada variante HotSpot (`compiler1`, `compiler2`, `tiered`) inicia y pasa pruebas de compilación/GC/hilos; `-Xint` sigue funcionando como control. Sin imports Odin en `jvm.dll`. |
| **4. GUI y Java2D nativos** | Introducir backend PM para AWT, eventos, ventanas, controles, impresión, clipboard, drag-and-drop, fuentes y Java2D. Si PM requiere demasiado alcance inicial, distribuir headless y hacer PM como producto separado; no conservar `sun/windows` a través de Odin. | Demo AWT/Swing y Java2D, ventanas/eventos, fuentes, impresión y selección de aceleración probadas en OS/2; imports solo de APIs nativas elegidas. |
| **5. Sonido, CORBA y complementos** | Definir el backend de audio (resolver DART frente a DirectSound), retirar imports Odin de CORBA y del fragmento `icedtea-web/ODIN.kmk`; portar o excluir explícitamente el plugin que usa `winuser32.h`. | Build de cada módulo incluido en la distribución sin Odin. Los módulos excluidos quedan desactivados en el producto y documentados, sin dependencias de carga ocultas. |
| **6. Cierre de dependencia y distribución** | Retirar requisitos/rutas Odin de `README.OS2`, `env.cmd`, `LocalEnv.tpl.cmd`, sanity checks y makefiles; revisar DLLs importadas y dependencias transitivas. | Búsqueda de marcadores Odin en build/configuración sin referencias operativas y auditoría de imports de cada artefacto que no encuentre Odin/Win32 emulado. El runtime y build requieren solo la lista explícita de dependencias acordada. |

Los criterios de aceptación son hitos futuros; no se ejecutaron como parte de este análisis.

## 6. Cinco riesgos técnicos principales

| Riesgo | Nivel | Evidencia concreta y por qué importa |
|---|---|---|
| **1. SEH, guard pages y crash handling** | Muy alto | `os_windows.cpp` y `os_windows_x86.cpp` usan SEH y filtros vectored; OS/2 inicializa `ForceWin32TIB()`. No hay `DosSetExceptionHandler` en el código OS/2 inspeccionado. Un handler incorrecto rompe stack overflow, fault recovery, safepoints y diagnósticos. |
| **2. Reserva/protección y memoria alta** | Muy alto | HotSpot Windows conserva `VirtualAlloc`/`VirtualProtect`; `os_os2.cpp` limita heap con `QSV_MAXHPRMEM`/`QSV_MAXPRMEM`; flags usan `-Zhigh-mem`; `README.OS2` documenta `VIRTUALADDRESSLIMIT` y arenas privada/compartida. Deben coincidir reservas, commits, protecciones y heap del GC. |
| **3. Hilos, sincronización y safepoints** | Alto | `HPIS=windows`, `THREADDIR=windows_threads` y HotSpot conserva `CreateThread`/waits/semaphores. `doc/CHANGES.OS2` registra un crash SMP ya corregido. Cambiar hilos afecta TLS, señales/eventos, stack, prioridades y coordinación del GC/JIT. |
| **4. ABI, CRT, loader y nombres DLL** | Alto | `_DLL_InitTerm` puentea a `DllMain` con Odin; `jdk_DllMain.cpp` coordina constructores/destructores; el código usa `SYSTEM` y `WINAPI`; `CHANGES.OS2` destaca compatibilidad de convención JNI con IBM Java. El documento de release también tuvo que renombrar DLLs por límites del loader OS/2. Una discrepancia provoca fallos de carga, corrupción de stack o terminación incorrecta. |
| **5. Amplitud de APIs Win32 y GUI** | Muy alto | Hay 80 archivos con inclusión de `windows.h` en las rutas Windows compartidas, y makefiles OS/2 enlazan bibliotecas Win32. AWT usa `FILES_c_windows.gmk`, `Win32SurfaceData`, GDI, DirectDraw y bibliotecas de impresión; sonido selecciona DirectSound. El backend PM es una obra de plataforma independiente, no una corrección local. |

Como riesgo adicional, red y procesos comparten código Windows: las reglas OS/2 enlazan tanto `ws2_32.lib` como HotSpot `Wsock32.lib`, y `ProcessImpl_md.c` depende de `CreateProcess`. Estos dos servicios requieren pruebas propias aun después de retirar la capa base Win32.

## 7. Archivos críticos para empezar

| Uso | Rutas exactas |
|---|---|
| Requisitos/limitaciones y cambios de release | `doc/README.OS2`, `doc/CHANGES.OS2` |
| Selección de fuentes y librerías JDK/CORBA | `openjdk/jdk/make/common/Defs-os2.gmk`, `openjdk/corba/make/common/Defs-os2.gmk`, `openjdk/jdk/make/common/shared/Platform.gmk` |
| HPI/hilos Windows heredados | `openjdk/jdk/make/java/hpi/windows/Makefile`, `openjdk/jdk/src/windows/hpi/src/threads_md.c`, `memory_md.c`, `sys_api_md.c` |
| Build y sources HotSpot OS/2 | `openjdk/hotspot/make/os2/makefiles/compile.make`, `vm.make`, `product.make`, `openjdk/hotspot/src/os/os2/vm/os_os2_init.cpp`, `os_os2.cpp`, `openjdk/hotspot/src/os/windows/vm/os_windows.cpp`, `openjdk/hotspot/src/os_cpu/windows_x86/vm/os_windows_x86.cpp` |
| Puentes Odin de DLL JDK | `openjdk/jdk/src/os2/native/common/jdk_DllMain.cpp`, `openjdk/jdk/src/os2/native/java/net/net_util_md_init.c`, `openjdk/jdk/src/os2/transport/socket/socket_md_init.c` |
| I/O, proceso, red y NIO | `openjdk/jdk/src/windows/native/java/io/WinNTFileSystem_md.c`, `openjdk/jdk/src/windows/native/java/lang/ProcessImpl_md.c`, `openjdk/jdk/src/windows/native/java/net/net_util_md.c`, `openjdk/jdk/src/windows/native/sun/nio/ch/WindowsSelectorImpl.c`, `openjdk/jdk/src/windows/native/java/nio/MappedByteBuffer.c` |
| AWT/Java2D y audio | `openjdk/jdk/make/sun/awt/Makefile`, `openjdk/jdk/make/sun/awt/FILES_c_windows.gmk`, `openjdk/jdk/make/javax/sound/Makefile`, `openjdk/jdk/make/javax/sound/jsoundds/Makefile` |
| kLIBC/GCC y setup | `LocalEnv.tpl.cmd`, `env.cmd`, `openjdk/jdk/make/common/Defs-os2.gmk`, `openjdk/hotspot/make/os2/makefiles/compile.make` |
| Complemento aparte del JDK base | `icedtea-web/ODIN.kmk`, `icedtea-web/plugin/icedteanp/os2/OS_OS2_WinOS2.cc`, `icedtea-web/plugin/icedteanp/Makefile.kmk` |

## Conclusión

El snapshot ofrece suficiente estructura OS/2 para tratar el port nativo como una continuación del trabajo existente, pero su backend real sigue dependiendo de Odin en capas centrales. La retirada de Odin debe reemplazar esas interfaces de forma explícita y auditar imports de artefactos, no solo borrar menciones o librerías del linker. Para limitar el riesgo, el primer objetivo debe ser una JVM `core`/interpretada, headless y con GCC+kLIBC; el JIT, el core JDK completo y luego AWT/Java2D PM deben incorporarse por fases. Retirar kLIBC simultáneamente multiplicaría los cambios de ABI, runtime y build sin ser necesario para eliminar Odin.
