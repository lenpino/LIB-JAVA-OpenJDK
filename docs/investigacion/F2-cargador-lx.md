# F2 · Carga de bibliotecas LX y ruta de la JVM

En HotSpot Core para OS/2, `os::dll_load`, `os::dll_lookup` y `os::dll_unload` pasan a usar `DosLoadModule`, `DosQueryProcAddr` y `DosFreeModule`. El handle LX se conserva opaco en los consumidores de HotSpot y de JNI. La búsqueda usa el nombre exportado y la descarga libera la referencia adquirida por la carga. Los errores de carga conservan el código de OS/2 y el nombre del objeto indicado por el loader. [Implementación](../../openjdk/hotspot/src/os/os2/vm/os_os2.cpp) · [Contrato y sonda de F1](F1-abi.md)

`_DLL_InitTerm` conserva el handle LX que recibe del sistema. `os::jvm_path` consulta ese handle con `DosQueryModuleName` para determinar la ruta de la biblioteca y, al arrancar en la disposición estándar, el directorio raíz del JRE. Las rutas de carga de HotSpot con C1 o C2 siguen usando sus handles Win32. La compilación Core de esta etapa mantiene el puente con Odin para el resto del backend híbrido y permite probar la transición con el JDK GA5. [Inicialización](../../openjdk/hotspot/src/os/os2/vm/os_os2_init.cpp) · [Consumidor de la ruta](../../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

Las firmas y los retornos se contrastaron en IBM *Control Program Programming Reference* (CP1), secciones de `DosLoadModule`, `DosQueryProcAddr`, `DosFreeModule` y `DosQueryModuleName`, y en `BSEDOS.H`. En particular, `DosFreeModule` libera una referencia del proceso y el handle de `_DLL_InitTerm` permite consultar el nombre absoluto del módulo. Los alias de `os2wrap.h` para esas operaciones se desactivan donde se necesita la llamada directa.

## Matriz de ArcaOS

La prueba usa un JRE GA5 copiado en `C:\jdkf2-core-a\lx-test\jre`. Se coloca por turno la JVM de control o la candidata en `bin\client\jvm.dll`, cotejando su SHA-256. El `BEGINLIBPATH` del proceso incluye el directorio `bin` de la copia, el runtime Odin de F0, kLIBC y el directorio de Object REXX. El lanzador incorpora también el `DPATH` de Object REXX de F0. Las variables de selección alternativa de JRE y JVM quedan vacías. Cada proceso Java lleva un límite de 30 segundos.

| Caso | Comprobación |
|---|---|
| Carga desde consola nativa | `loadjvm.exe` comprueba la ruta efectiva, resuelve las tres entradas de invocación JNI y descarga la DLL. |
| Arranque | `java -client -Xint -version` informa ejecución interpretada. El `Hello` de F0 imprime el valor previsto. |
| JNI histórico | T-F0-021 y T-F0-022 con la misma clase y DLL de GA5, incluyendo el retorno de 64 bits. |
| Ruta y ciclo LX | `LibraryLifecycle` comprueba `java.home`. Carga la DLL de F1-ABI desde dos cargadores Java de vida limitada. El constructor y el destructor de la DLL emiten las marcas de carga y descarga. |
| Error de carga | `-agentpath` apunta a un directorio ausente. La JVM termina con código 1 y registra el diagnóstico. |

Compilar `LibraryLifecycle.java` con `javac -source 1.6 -target 1.6` del SDK GA5. La sonda recibe la ruta a la copia del JRE, el directorio que contiene la clase compilada `JniSmoke.class` y la ruta absoluta de la DLL de F1-ABI. Conservar la salida completa y verificar el orden de los marcadores. [Sonda de ciclo](../../test/f2/LibraryLifecycle.java) · [JniSmoke](../../test/regression/JniSmoke.java) · [Procedimiento F1-ABI](../../test/sondas/README.md#f1-abi--carga-de-dll-llamadas-y-tls)

## Resultados

Core recompiló en ArcaOS 14.103 con GCC 4.5.2 e ILINK 5.0 en 591,70 s, código 0. La candidata conserva los 253 nombres y ordinales que exporta el Core de control. El cotejo con `BSEORD.H` confirmó las importaciones directas de `DOSCALLS` para `DosLoadModule` (318), `DosQueryModuleName` (320), `DosQueryProcAddr` (321) y `DosFreeModule` (322). Las referencias 318, 321 y 322 se agregaron en esta etapa.

Control y candidata pasaron la carga desde consola, el arranque interpretado y los controles JNI con la DLL histórica. Ambos informaron como `java.home` la ruta del JRE aislado. El control registró una inicialización y una terminación de la DLL de F1 en dos cargas desde cargadores Java distintos. La candidata registró dos pares de inicialización y terminación, con la primera descarga antes de la segunda carga. El control de agente ausente salió con código 1 y, en la candidata, informó el código 3 de `DosLoadModule` y el nombre solicitado.

Dos invocaciones de la matriz inicial terminaron antes de lanzar el primer caso con `Logic error: no startup image`. Se repitió mediante un lanzador con `DPATH` de Object REXX y marcas de inicio de CMD y REXX. La matriz de la candidata pasó dos veces con logs idénticos. Las salidas comparadas corresponden al mismo lanzador para ambos binarios.

| Evidencia | SHA-256 |
|---|---|
| `jvm.dll` candidata | `f34354b772323d13191883b0fa7bb9b47caf304a5664da50167852a54fd0d48e` |
| Log de compilación | `f00be8ef2c95089fb31b23b4fd3c1f0e7d4bf29ba0e2f330ac71e95ee7e105f2` |
| Matriz del control | `42d19454f7fc217ff76769ebfbc84ccf07d7e5aff4d496918212eeb34520c9ed` |
| Matriz de la candidata | `7b1b88b69e429f96fa6be73b07b98cc0a1e23a8b1d5e376f9cacac0a049ec579` |
