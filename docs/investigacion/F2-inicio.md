# F2 · Primer control de HotSpot Core

**Árbol de referencia** · `1c980dfd100762c14cb25472ab8c0130091260d9`, rama `os2-native`. [Cierre de F0](../baseline/F0/cierre.md)

La compilación de control parte de `Variant=core` en el makefile OS/2 de HotSpot, con el entorno híbrido de F0. El makefile selecciona `core` en la generación de objetos y omite `COMPILER1` y `COMPILER2`. El build superior de F0 invoca Client, Server y Kernel. El control llama al makefile por variante desde un directorio de salida propio. [Reglas de HotSpot](../../openjdk/hotspot/make/os2/build.make) · [Selección de objetos](../../openjdk/hotspot/make/windows/create_obj_files.sh)

## ArcaOS físico

- Entorno OS/2 4.50 revisión 14.103, GCC 4.5.2, ILINK 5.0 y bootstrap GA5. Se extrajeron HotSpot y `env.cmd` en `C:\jdkf2-core-a\src`, fuera de las instalaciones existentes. El ZIP base de F0 tiene SHA-256 `da0758ebaa8963b77737c423174f523a9b78e6be290b785bf0f8b1dc212df181`. Se verificaron el `LocalEnv.cmd` de F0 y el ajuste de shell de `generated.make` incorporado para ese entorno.
- El intento que llegó al compilador terminó con código 2 en 22,97 s. El compilador detectó dos definiciones de `pd_InlineSmallCode` al compilar `assembler.cpp`. En x86, la cabecera de CPU define 1000. La cabecera compartida define 0 al compilar sin C1, C2 ni Shark. El ajuste de x86 condiciona el valor 1000 a las variantes con compilador y permite que Core tome el valor compartido. [globals_x86.hpp](../../openjdk/hotspot/src/cpu/x86/vm/globals_x86.hpp#L56) · [globals.hpp](../../openjdk/hotspot/src/share/vm/runtime/globals.hpp#L123)
- La recompilación superó `assembler.cpp`, completó la lista de 432 objetos generada por el build y terminó con código 0 en 610,94 s. El generador de símbolos volvió a emitir la advertencia de offsets de grupo superior a 64 KiB observada en F0. El SHA-256 del log de compilación es `3b58fdc65a9d16e7d0ebd3cbea6b0a9e820f9a9615c456dd97010d195ec47976`.

La `jvm.dll` del control se obtuvo en `C:\jdkf2-core-a\out\os2_i486_core\product`. Su SHA-256 es `0dd14ced28471b54a0ca31b92f2aa5dda22d1aa382aa421b2cd891a96caa6aa6`. La tabla LX contiene los mismos 253 nombres exportados que GA5 Client y difiere en los 253 ordinales. Importa `KERNEL32`, `USER32`, `ADVAPI32`, `WINMM`, `GCC452`, `LIBC063` y `DOSCALLS`. Es el control híbrido para aislar las sustituciones de plataforma de F2.

La sonda abrió la DLL de Core por su ruta absoluta, resolvió las tres entradas JNI y la descargó con código 0. Con el lanzador de GA5, `_ALT_JAVA_HOME_DIR` apuntó al JRE GA5 y `-XXaltjvm` a la carpeta de la DLL de Core. Se antepuso esa carpeta al `BEGINLIBPATH` del proceso para resolver los imports hacia `jvm`. `-Xint -version` informó `interpreted mode` y el programa `Hello` de F0 imprimió `F0 Hello`. Los dos procesos salieron con código 0. El SHA-256 del log de arranque verificado es `da629619650d119f3314e893d32e4451c3a4e516b367f532274ac34b551adc94`.

## Control del cargador LX

`load-jvm.c` carga la ruta absoluta con `DosLoadModule`, verifica la ruta efectiva, resuelve las tres exportaciones de invocación JNI y comprueba con `JNI_GetCreatedJavaVMs` que la DLL cargada informa cero JVM creadas. Finalmente llama a `DosFreeModule`. Se usa la convención `JNICALL` del header del SDK de referencia. Los contratos de carga y resolución son los de IBM CP1 y `BSEDOS.H` verificados en F1. [Sonda](../../test/f2/load-jvm.c) · [Sonda ABI de F1](../../test/sondas/README.md#f1-abi--carga-de-dll-llamadas-y-tls)

Se compila en el entorno aislado de F0 con `gcc -std=gnu99 -Wall -Wextra -Werror -O2 -Zomf`, incluyendo `include` e `include\os2` del SDK GA5. El control positivo recibe la ruta absoluta a `jre\bin\client\jvm.dll` de GA5 con su runtime de Odin disponible en el `BEGINLIBPATH` local. El negativo recibe una ruta absoluta deliberadamente ausente en el directorio de trabajo.

En ArcaOS, la sonda resolvió las tres entradas, obtuvo `JNI_OK` y cero JVM, y descargó la DLL de GA5. El caso positivo salió con código 0. Para la ruta ausente, `DosLoadModule` devolvió 3 y el proceso salió con código 1. La tabla LX del ejecutable de prueba importa `DOSCALLS`, `GCC452` y `LIBC063`. El SHA-256 de `loadjvm.exe` es `20698a87e3c385545706af39263c57794ffb6dc38af3415020f08dde43de0341`. El log verificado tiene SHA-256 `3eecd6803b199f9c66facc7ecafc3b6f75ba5617d53141258f3c3e9c98665442`.

## Reproducción del build de control

Desde una copia limpia con el entorno de F0 cargado, ejecutar el makefile de HotSpot desde un directorio de salida vacío. Usar rutas absolutas en formato `C:/...` para el árbol, el SDK y las herramientas. `OUT` designa la salida de esta prueba, `HOTSPOT` el árbol `openjdk/hotspot`, `BOOT` el SDK GA5 y `HS_TOOLS` el directorio de herramientas de F0.

```sh
make -C "$OUT" -f "$HOTSPOT/make/os2/build.make" \
  Variant=core WorkSpace="$HOTSPOT" BootStrapDir="$BOOT" BuildUser=f2 \
  ARCH=x86 BUILDARCH=i486 Platform_arch=x86 Platform_arch_model=x86_32 \
  JDK_MKTG_VERSION=6u27 JDK_MAJOR_VER=1 JDK_MINOR_VER=6 JDK_MICRO_VER=0 \
  JDK_UPDATE_VER=270 JDK_BUILD_NUMBER=1 HOTSPOT_RELEASE_VERSION=20.0-b12 \
  JRE_RELEASE_VERSION=1.6.0_27-b01-f2-control MAKE_VERBOSE=y \
  SHELL=C:/usr/bin/bash.exe HotSpotMksHome="$HS_TOOLS" product > core.log 2>&1
```

SHA-256 del primer log de compilación `7b679aa44ad314bd0c42be8770243d9281c2e341dbc33bd8f2b2ae064d95c1b5`. SHA-256 del lanzador REXX que invocó el build `1044931d69dee59fd48d8e54fe54afa78b6c9d047dd9c860748c8df5f341f186`.
