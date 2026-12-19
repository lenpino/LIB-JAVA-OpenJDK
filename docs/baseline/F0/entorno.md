# Entorno de compilación

## macOS y OS/2 Toolkit

Codex expone e invoca las skills `os2-toolkit` 0.4.4. La configuración e inventario de plugins de Claude Code incluyen el toolkit y su caché está presente. No se inició una sesión Claude Code para verificar el autoload en este proyecto. `CLAUDE.md` importa `AGENTS.md`.

`os2-lib roles` muestra libros IBM Warp 4, headers, bibliotecas de importación y ejemplos. `os2-lib check` devolvió 0 problemas y `know stats` devolvió 43 702 fragmentos indexados. Se ejecutaron `lx_export.py` y `lx_resolve_imports.py` sobre `tools/bin/make.exe`. En el host hay SSH, Python 3, GNU Make, unzip, shasum y Temurin 21. El JDK del host es auxiliar y no forma parte del toolchain del port.

## ArcaOS

Los scripts de Eclipse distinguen dos rutas. `arca.sh` usa el alias `arcaos` y fue preparado para el equipo físico. La sesión «Integra el OS/2 Toolkit 0.4.4» usó `tools/vm.sh` y `tools/vmenv.sh` para `OldPC`, con `VM_HOST` según la IP asignada, el usuario de la VM, autenticación mediante `expect` y las opciones `HostKeyAlgorithms=+ssh-rsa` y `PubkeyAcceptedAlgorithms=+ssh-rsa`. La sesión recuperó `WB302.OUT` por SSH el 12-12-2026 en la IP terminada en `.85`. En F0 se debe usar una ruta de trabajo propia fuera del árbol SWT.

El 14-12-2026 se verificó la sesión SSH de `OldPC` en la IP terminada en `.94`, con terminal asignada y verificación estricta de la clave RSA ya registrada. `ver /r` devolvió OS/2 4.50, revisión 14.097. Se observó `SYSLEVEL.ECS` en el volumen de OS/2. Esta prueba corresponde a la VM de Eclipse. [F0-002](../../incidencias.md#f0-002).

En la sesión SSH de la VM, `java -version` devolvió 1.4.1_07. El Ant instalado, invocado por ruta absoluta al JAR, devolvió 1.7.0. F0 requiere un bootstrap Java 6 y toma Ant 1.8.1 parcheado como referencia. La sesión devolvió SYS1041 para `rpm`, `gcc`, `g++`, `make` y `bash`. Se observó `REXXUTIL.DLL` en disco. Quedan pendientes el intérprete REXX activo, la ubicación del toolchain F0, los runtimes, los SDK y el inventario del equipo ArcaOS. [Versiones de referencia](dependencias.md).

El 15-12-2026, la configuración SSH local resolvió el alias `arcaos` a la IP terminada en `.87`. La conexión TCP al puerto 22 agotó el plazo con acceso de red habilitado. El intento terminó antes de verificar la identidad del equipo.

El propietario indicó después que el equipo físico está en la IP terminada en `.83`. El Mac tenía una entrada ARP para esa dirección. Dos conexiones TCP al puerto 22 agotaron el plazo antes del intercambio de claves SSH. El inventario del equipo físico sigue pendiente.

Tras reiniciar el equipo físico, el propietario observó en consola un aviso de IP duplicada en `lan0` para la dirección terminada en `.83`. La MAC mostrada en el aviso coincide con la de la entrada ARP observada desde el Mac. Falta comparar ese valor con la dirección física local de `lan0` e identificar qué equipo o interfaz anuncia la IP.

Tras reiniciar el router, el propietario informó que el conflicto dejó de aparecer y que ArcaOS obtuvo la dirección terminada en `.87`. Se verificó SSH con el alias `arcaos` y comprobación estricta de la clave. `ver /r` devolvió OS/2 4.50, revisión 14.103.

### Inventario inicial del equipo físico

- Con `UNIXROOT=C:` y `BEGINLIBPATH=C:\usr\lib;C:\Programs\OpenJDK\bin;C:\Programs\OpenJDK\bin\client` en una sesión SSH, `C:\Programs\OpenJDK\bin\java.exe -version` devolvió OpenJDK `1.6.0_27-b01-GA5` con Client VM `20.0-b12`. Al invocarlo sin ese entorno, el launcher informó un error de carga de `jvm.dll`. La ruta equivalente de `javac.exe` devolvió SYS1041. Queda por preparar el SDK de arranque.
- Se ejecutó Bash 5.0.11 por ruta absoluta. Ant devolvió 1.7.0 al ejecutar su JAR con Java 1.4.1_07. RPM registró FreeType 2.10.0, ZIP 3.0, UnZip 6.0 y EMX `0.9d-5`.
- RPM registró Odin `libodin-0.9.0-1`, `libc-0.1.14-1` como proveedor de `libc065.dll` y `libgcc-fwd-9.2.0-5` como proveedor de `gcc446.dll`. No registró `gcc`, `gcc-c++`, `make` ni `libodin-devel`. Se observó `LINK386.EXE` en el Toolkit. Quedan por localizar GCC/G++ 4.5.2, ILINK 5.0, el SDK Odin, Ant 1.8.1 parcheado y los drops. Se observó `REXXUTIL.DLL` en disco. Queda por verificar el intérprete activo.

Ejecutar `tools/f0/inventario.cmd` en el host de compilación desde un directorio aislado. Transferir primero un fichero pequeño de ida y vuelta y verificar el hash. El procedimiento de la VM en la sesión de Eclipse usó `scp -O` para transferir un ZIP. El helper del equipo físico envía un ZIP por stdin de SSH a `cat.exe`, comprueba el hash en el invitado y extrae con `unzip.exe`. Validar el método elegido con nombres y directorios propios antes de transferir el árbol completo o recuperar artefactos. La gestión de una sesión PM para AWT, SWT y Eclipse requiere acceso al escritorio. Coordinar con el propietario todo reinicio o cambio de sistema.

### Preparación aislada en ArcaOS

La preparación del 15 al 16 de diciembre de 2026 usa `C:\jdkf0-1215`. Se comprobó una transferencia de ida y vuelta con `cmp` y SHA-256. Se verificó el SHA-256 de cada ZIP en ArcaOS antes de extraerlo. La exportación incluye `README`, `doc`, los scripts históricos, `libs`, `tools` y `openjdk` del commit `a35c8bb50125ac95cc2ce7be1d2273bc9d6e78c7` de `baseline-original`. Los scripts de F0 se copiaron después por separado.

| Insumo | SHA-256 |
|---|---|
| Exportación de `baseline-original` | `da0758ebaa8963b77737c423174f523a9b78e6be290b785bf0f8b1dc212df181` |
| SDK GA5 | `f0f52adda86bc776c11b260815c2e7ea08fe65865d954fe212d18c958e179576` |
| GCC 4.5.2 Netlabs, archivo completo del 28-03-2011 | `a496dd77ba0b7caf5bb2fb1be494f14a3a9ec4015e4b0831553f0013766d76fe` |
| ILINK 5.0, espejo Hobbes | `ff87fe1af32b4f792fd0a1da68b1e0cf6f7df0552177248dfa73cf9433b23d8c` |
| Apache Ant 1.8.1 | `3716d8e991dbaabbd81c9744a77754cc3264c4a61563c4b587a4c4aa03608fb1` |
| Parche Ant 1.8.1 de Netlabs | `c1e838b74b4c821dbf954abb0bfbb618a6ad5bedc73c46af58ac9d93760ee970` |
| Drop JAXP | `490f696218c1fed9cb180680af883fe309b414fec232e9cec19645e12ad0b43c` |
| Drop JAX-WS | `229040544e791f44906e8e7b6f6faf503c730a5d854275135f3925490d5c3be3` |
| Drop JAF `jdk6-jaf-b20.zip` | `78c7b5c9d6271e88ee46abadd018a61f1e9645f8936cc8df1617e5f4f5074012` |

El JDK del área aislada reportó `java 1.6.0_27-b01-GA5` y `javac 1.6.0_27`, y compiló y ejecutó `F0Hello`. El JAR parcheado reportó Apache Ant 1.8.1. Los drops de [IcedTea](https://icedtea.classpath.org/download/drops/) coinciden con las [sumas publicadas en FreeBSD Ports](https://lists.freebsd.org/pipermail/svn-ports-all/2013-April/017752.html). La sesión SSH normal reportó REXX clásico 4.00. Con las DLL de Object REXX y su imagen de inicio en la carpeta aislada, `LIBPATHSTRICT=T`, `BEGINLIBPATH` y `DPATH` en la sesión de prueba, el intérprete reportó `OBJREXX 6.00 18 May 1999`.

- GCC/G++ 4.5.2 arrancaron desde el área aislada. GCC compiló y enlazó una prueba OMF con `EMXOMFLD_TYPE=VAC308` e ILINK y la prueba ejecutó con éxito.
- El [runtime Odin 0.8.9 de Hobbes](https://hobbes.os2voice.org/sw/emulators/odin/index.html), SHA-256 `7698b3672e435ae134a916ab3a75f38392c059cf3de06ec860d7deee3c9c0e7d`, se extrajo con WIC en `odin089-runtime`. Se repitió `F0Hello` con ese directorio primero en la ruta de DLL y pasó.
- El SDK de [Odin 0.8.9](https://svn.netlabs.org/repos/odin32/tags/0.8.9/) se construyó desde la etiqueta SVN exportada en la revisión 22145 con GCC 4.4.6, MPFR 3.1.0, kBuild 0.1.9998, WLINK y el Toolkit 4.5.2. Se agregó el [header de kLIBC 0.6.5](https://svn.netlabs.org/repos/libc/tags/LIBC-0.6.5/src/emx/include/klibc/startup.h) al entorno aislado. GCC 4.4.6 avisó que fue compilado para GMP 5.0.2 y encontró GMP 6.2.0. La compilación del SDK terminó correctamente con las bibliotecas de release en `odin089\out446-release\os2.x86\release\stage\lib`. Se verificó la presencia de `kernel32.lib`, `libwrap.lib` y `odincrt.lib`. El log completo quedó en `C:\jdkf0-1215\odin446-build.log`. SHA-256 `3f96dcba543935a5567170f9be0d9b83ef0a6cb05f6bb705f7e38cd3fa0270ea`.
- En los intentos previos, GCC 4.5.2 rechazó declaraciones de `FoldStringA` y `FoldStringW` con distinto enlace C/C++. La generación de símbolos separados devolvió error 30 en `runmapsym.cmd`. La configuración local de Odin desactiva esos símbolos. Los scripts CMD de la copia Odin se normalizaron a CRLF.
- `C:\jdkf0-1215\openjdk-f0.cmd` aplica el entorno para OpenJDK y usa `src\LocalEnv.cmd`. El lanzador llama a `env.cmd` desde REXX, antepone las utilidades de ArcaOS y elige Bash 5.0.11. Lee `BOOT_VER` desde la salida del Java de arranque redirigida a `src\boot-version.log`. La prueba conservó la salida de `java -version` al redirigirla a archivo. La tubería que usa el diagnóstico histórico entregó una cadena vacía.
- El 16-12-2026, `C:\jdkf0-1215\openjdk-f0.cmd sanity` terminó en 19,11 s con código 0 de Make y SSH. El log `C:\jdkf0-1215\src\sanity.log` contiene `Sanity check passed.` y un aviso por memoria física indeterminada. SHA-256 `deb4baa02bcd204109a6bde9edb55a0bcb46e9d6ef8a9bd3faf707ad378c722c`. La prueba usó un trabajo de Make y los drops locales. Quedan pendientes la reconstrucción completa de OpenJDK y la regresión.
