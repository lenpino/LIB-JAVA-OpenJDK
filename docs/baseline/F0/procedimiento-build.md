# Procedimiento de compilación

Procedimiento candidato pendiente de validación en ArcaOS.

1. Exportar el commit de referencia con `git archive baseline-original README doc LocalEnv.tpl.cmd env.cmd antrc.cmd libs tools openjdk`. Transferir el archivo a una raíz aislada y verificar el hash. Conservar por separado el SDK histórico y el runtime Odin.
2. Desde la raíz exportada, copiar `LocalEnv.tpl.cmd` a `LocalEnv.cmd`. Configurar JDK de bootstrap, Odin SDK, GCC, Ant parcheado y los drops. Dejar `G.LOG_FILE` vacío y comenzar con `G.MAKE_JOBS = '1'`. Fijar `JDK_UPDATE_VERSION` a `27` y un `BUILD_NUMBER` que identifique la reconstrucción.
3. Usar Object REXX. Desde la raíz exportada, ejecutar `tools\f0\build.cmd sanity` tras transferir también ese script. Si pasa, ejecutar `tools\f0\build.cmd all`. El script usa `env.cmd` con los argumentos de sesión que espera, sin depender de SE o de una tubería `tee`. Recuperar `sanity.log` y `build.log` y comprobar el código devuelto. Ejecutar cada invocación en un proceso CMD nuevo.
4. Buscar `j2sdk-image` y `j2re-image` bajo `openjdk\build-product-release`. Inventariar y hashear los artefactos. Ejecutar `java -version`, `javac -version` y Hello World con rutas absolutas y sus dependencias de ejecución aisladas.
5. Repetir desde una segunda exportación vacía con la misma configuración. Conservar configuración sanitizada y logs de ambos runs y comparar inventarios y hashes.

Si el build se interrumpe, registrar el comando, proceso, hora, duración, código y primer diagnóstico antes de introducir un ajuste.
