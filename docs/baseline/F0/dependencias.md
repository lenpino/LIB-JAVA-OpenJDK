# Dependencias del port original

| Componente | Evidencia y estado |
|---|---|
| GCC/G++ 4.5.2, ILINK 5.0 | `README` enlaza distribuciones históricas de Netlabs e IBM. `VAC308` es el modo de enlace indicado para gcc452, con el ejecutable ILINK 5.0. |
| kLIBC 0.6.5 y GCC 4 runtime | Requisitos de distribución documentados por Netlabs. Revisar RPM y DLL resueltas antes de fijar versiones. |
| Odin32 SDK y runtime | `README` indica el árbol SVN con `configure.cmd --use-oldlib`. `env.cmd` pasa headers y libs al build. Netlabs registra Odin 0.8.9 para GA5. |
| GNU Make, Bash, ZIP/UNZIP y utilidades | Hay ejecutables históricos en `tools/bin`. `openjdk/README` indica GNU Make ≥3.81. El make incluido importa EMX y DOSCALLS según sus tablas LX. |
| Object REXX y REXXUTIL | Requisitos del script histórico `env.cmd`. Verificar el intérprete activo. |
| Ant 1.8.1 y JAXB 2.1 | El README histórico indica Ant parcheado para la longitud de línea de órdenes en OS/2 y `JAXB2_20061211.jar`. Validar la necesidad de JAXB instalado al pasar sanity y ejecutar las tareas Ant. |
| Bootstrap | OpenJDK OS/2 1.6.0 b19 RC o posterior según `README`. El SDK GA5 es el primer candidato aislado. `G.PATH_TOOL_BOOT_JDK` va a `ALT_BOOTDIR`. |
| Drops JAXP/JAX-WS | `LocalEnv.tpl.cmd` contempla `ALT_DROPS_DIR` o descarga. Preferir drops verificados e inventariados para el build limpio. |
| FreeType 2.3.11 | Versión de headers incluidos, con biblioteca `libs/freetype/lib/freetype.lib`. Confirmar versión, formato y ABI de la biblioteca y la DLL requerida en ejecución. |
| xsystray | Dependencia opcional de la bandeja del sistema según Netlabs. |

[Documentación primaria de Netlabs](https://trac.netlabs.org/java), [archivo WarpIN Odin 0.8.9](https://hobbes.os2voice.org/sw/emulators/odin/index.html) y [repositorio de paquetes RPM](https://trac.netlabs.org/rpm/).

## Imagen Windows

El README histórico solicita `j2sdk-image` de OpenJDK 6 para las partes pendientes del port. La plantilla asigna `G.PATH_JDK_IMPORT` al JDK de bootstrap y el script lo pasa como `ALT_JDK_IMPORT_PATH`. `openjdk/jdk/make/common/internal/ImportComponents.gmk` tiene rutas de respaldo desde `rt.jar`, `resources.jar` y `tools.jar` para paquetes de componentes no compilados, además de una copia condicional de binarios CORBA. Estas reglas también admiten las salidas compiladas de Langtools, CORBA, JAXP y JAX-WS.

El primer experimento debe usar el SDK OS/2 aislado como bootstrap y como ruta de importación, con todos los componentes habilitados. Si una regla exige material adicional, registrar el objetivo, el archivo exacto, la plataforma, el hash y si se usa solo para compilar o se empaqueta. El log del build limpio confirma `ALT_BOOTDIR` y `ALT_JDK_IMPORT_PATH` apuntando al SDK OS/2 GA5 y `ALT_LANGTOOLS_DIST`, `ALT_CORBA_DIST`, `ALT_JAXP_DIST` y `ALT_JAXWS_DIST` apuntando a productos del árbol limpio. El build completo terminó con esa configuración y la imagen Windows quedó fuera del conjunto de insumos.
