# Dependencias transitivas y carga dinámica

## Aristas observadas en tablas LX de GA5

- `javac.exe → jli.dll → NTDLL`. Además `javac.exe` importa directamente `KERNEL32` y `NTDLL`.
- `jawt.dll → jawtos2.dll → DDRAW, GDI32, IMM32OS2, KERNEL32, NTDLL, OLE32OS2, SHELL32, USER32, WINSPOOL`. La tabla de `jawt.dll` sola no es suficiente para determinar la dependencia de Odin.
- `jnio.dll → jnet.dll → WS2_32`, además del import directo de `WS2_32` desde NIO.
- `jfontmgr.dll → jawtos2.dll` y `jlcms.dll → jawtos2.dll`. Los enlaces amplían las dependencias directas de fuentes y color.
- `java.dll → jvm.dll`. Ambas variantes de JVM importan los mismos módulos externos en esta distribución. La selección del fichero ocurre durante el arranque.

## Cargas identificadas en fuentes

- El launcher OS/2 usa `DosLoadModule` en el código compartido del launcher Windows con condicionales OS/2. También existe la ruta de carga de splash. Fuente `openjdk/jdk/src/windows/bin/java_md.c`.
- `os_os2_init.cpp` documenta y prepara `BEGINLIBPATH` para las DLL cargadas posteriormente por la JVM, como `JAVA.DLL` y `JZIP.DLL`.
- `awt_dlls.cpp` contiene rutas de carga de `COMDLG32`, `SHELL32`, `RSRC32`, `RICHED32` y otras. `ThemeReader.cpp` contiene una carga de `UXTHEME`. Queda por distinguir qué rutas sobreviven a los condicionales y se ejecutan en GA5.

## Carga comprobada en ArcaOS

El 18-12-2026 se ejecutaron GA5 y el segundo SDK limpio con Client VM, Odin 0.8.9 aislado, `LIBPATHSTRICT=T` y `-Djava.awt.headless=true`. Se usaron la misma sonda JNI y clase compiladas con GA5. La sonda tomó `DosQuerySysState(QS_PROCESS | QS_MTE)` para el PID de la JVM, recorrió desde el ejecutable y los módulos enlazados en ejecución los handles de sus importaciones, y obtuvo las rutas con `DosQueryModuleName`. La clasificación se verificó con los tipos del Toolkit OS/2 4.5 y el header de kLIBC. [Resolución de rutas de módulos](https://www.edm2.com/index.php/DosQueryModuleName)

| Punto de medición | Módulos en cada JVM | DLL de Odin 0.8.9 en cada JVM |
|---|---:|---:|
| Arranque, con la sonda JNI cargada | 89 | 9 |
| Dibujo y verificación de píxeles con Java2D | 98 | 16 |
| Escritura y lectura de PNG con ImageIO | 105 | 20 |

Los conjuntos de rutas coincidieron en cada punto al sustituir la raíz de cada SDK por `JDK/`. El arranque incluyó `KERNEL32`, `NTDLL`, `USER32`, `GDI32`, `ADVAPI32`, `IMM32OS2`, `WINMM`, `ODINCRT` y `WGSS50`. Java2D añadió `COMCTL32`, `DDRAW`, `OLE32OS2`, `RPCRT4`, `SHELL32`, `SHLWAPI` y `WINSPOOL`. El paso PNG añadió `CRYPT32`, `RSAENH`, `WS2_32` y `WSOCK32`. En ambos SDK, `GCC446`, `GCC452`, `LIBC063`, `LIBC065` y `STDCPP` estaban presentes en el cierre transitivo de arranque desde `C:\usr\lib`.

El inventario conjunto abarcó 114 archivos con ruta, tamaño y SHA-256 y un módulo virtual. El kernel devuelve `C:\OS2\DLL\DOSCALLS.DLL`, cuya ruta carece de archivo, de acuerdo con la descripción de DOSCALLS como módulo ficticio del kernel en el manual de IBM. [OS/2 Debugging Handbook de IBM](https://www.bitsavers.org/pdf/ibm/pc/os2/OS2_3.x/SG24-4643_OS2_Debugging_Handbook_Vol_4_System_Diagnostic_Reference_Feb96.pdf#page=69)

Los resultados están en `C:\jdkf0-1215\clean2\audit-modules`. SHA-256 de `ga5.log` `4e47cfbb62bf94b68cc42ac358c4692c93930e4de6987081f890cb29cc15ed1e`, de `clean2.log` `86e1facf155f972990386efa0c40375a80e7ce1ca648c0fd2e43b1484764cedf` y del inventario `resolved-modules.tsv` `632077d3f0c27b7df715e413c459a739961bc98a279cfba8689f812225203092`.

## Exportaciones reenviadas en el runtime observado

Se copiaron las 20 DLL observadas de Odin y se verificó cada SHA-256 contra el inventario de ArcaOS. `lx_export.py` identificó 357 exportaciones reenviadas. Todas las cadenas llegaron a una entrada concreta en las tablas LX de las DLL capturadas. Cinco saltos de `KERNEL32` a `NTDLL` se resolvieron por nombre. Nueve cadenas cruzaron `LIBC065` y se siguieron en los archivos kLIBC verificados del equipo. Por ejemplo, `KERNEL32.#3166` reenvía por nombre a `NTDLL.RtlInitializeSListHead`, que exporta el ordinal 2014. SHA-256 de `odin-forwarders.tsv` `921afd34b5424c9ffdff928993ff733cf853dc397858ddc8fe568592124348e3`.

Este análisis comprueba el destino de las exportaciones en los archivos observados. Las capturas posteriores incluyen escritorio PM, red e impresión.

## Auditoría EXE y DLL del build limpio

Se analizaron con `lx_export.py` los 99 EXE/DLL del SDK limpio y los 46 del JRE independiente, todos LX y sin errores del analizador. Cada binario coincide con el SHA-256 de su manifiesto de imagen. Los 99 EXE/DLL del SDK histórico tienen la misma ruta relativa en el SDK limpio y conservan sus conjuntos de nombres exportados. En 28 binarios cambian ordinales de nombres compartidos. Las listas de módulos importados y referencias cambiaron en los 99 artefactos, entre otros por el distinto repertorio de runtimes C/C++.

Los ZIP de captura se verificaron por SSH. SHA-256 del SDK `11a2be3ae005af7cc481afaa276b83d82e9e600e14d573e0748b9be59420a6da`, del JRE `f52ab64f8ac1995b75835549ff003c5fb455db52ca587c9c31f6ff86181f80b5` y del CSV de comparación por artefacto `eb7e97cfdfe4aa6b0806c0399af7313eccb0c98c344ca2d4c7f6aeeee2c12a0a`.


## Capturas de escritorio, red e impresión

Se repitió la sonda de módulos en procesos separados de GA5 y del SDK limpio. Se abrió una ventana AWT en PM, se hizo un intercambio TCP por loopback y se enumeraron servicios de impresión. La enumeración devolvió cero servicios en ambos. El escenario no llegó a enviar un trabajo de impresión.

| Escenario | Módulos en cada JVM tras la operación | Incorporaciones destacadas |
|---|---:|---|
| AWT con ventana visible | 100 | `JAWTOS2`, `JFONTMGR`, `AMOUHOOK`, `SSCORE` y siete DLL de Odin adicionales respecto al arranque. |
| TCP por loopback | 92 | `JNET`, `WS2_32` y `WSOCK32`. |
| Enumeración de impresoras | 97 | `JAWTOS2` y siete DLL de Odin, incluida `WINSPOOL`. |

Los conjuntos de rutas coincidieron al normalizar las raíces de los SDK. Se registraron tamaño y SHA-256 de las tres rutas novedosas. Las capturas están en `C:\jdkf0-1215\close\audit-scenarios`. SHA-256 de `additional-modules.tsv` `780dc134c6ddf6e602dad2fefd88235d49c990760d6fa3c31397cf1f1bc7a28c`.


## Distribución aislada de Odin 0.8.9

Se archivaron los 74 EXE/DLL extraídos del runtime WarpIN 0.8.9 usado en ArcaOS y se analizaron todos como LX, con 5473 filas de importaciones y cero errores del analizador. Los SHA-256 de las 20 DLL observadas coinciden con el manifiesto de la distribución extraída. SHA-256 del ZIP de auditoría `c90f3253142a8d44d16f2670d251a4fdcf4266df23902efb10a62ca21baff79c` y de su manifiesto `72147cc3c771c260365ee47792e6779ae19e02cb43761363ef4ee32c101a79b1`.
