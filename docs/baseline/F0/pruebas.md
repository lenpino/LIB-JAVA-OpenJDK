# Matriz de regresión F0

El [procedimiento de ejecución](../../../test/regression/README.md) cubre las pruebas de consola, JNI y escritorio. Aplicar los mismos casos al SDK histórico y al JDK reconstruido. En JNI añadir IBM Java como control.

Estados admitidos: PASS, FAIL, LIMITACIÓN ORIGINAL, NO SOPORTADO, BLOQUEADO y NO EJECUTADO. Cada estado deberá acompañarse de la evidencia del runtime ensayado.

| ID | Área | Prueba | Verificación | GA5 | Reconstruido |
|---|---|---|---|---|---|
| T-F0-001 | JVM | Arranque y terminación | `java -version` y código cero. | PASS | PASS |
| T-F0-002 | JDK | Hello World | `javac -version`, compilar Hello y ejecutar `Hello`. | PASS | PASS |
| T-F0-003 | JVM | Modo interpretado | `-Xint -cp . Hello`. | PASS | PASS |
| T-F0-004 | JVM | Client VM | `-client -version` y `-client -cp . Hello`. | PASS | PASS |
| T-F0-005 | JVM | Server VM | `-server -version` y `-server -cp . Hello`. | PASS | PASS |
| T-F0-006 | Memoria | Asignación de objetos | `Baseline allocate`. | PASS | PASS |
| T-F0-007 | Memoria | Heap inicial y máximo | `-Xms8m -Xmx32m -cp . Baseline allocate` y repetir con 16m/64m. | PASS | PASS |
| T-F0-008 | GC | Asignación intensiva | `-Xmx32m -verbose:gc -cp . Baseline gc` y verificar eventos. | PASS | PASS |
| T-F0-009 | Hilos | Creación y terminación | `Baseline threads`. | PASS | PASS |
| T-F0-010 | Hilos | Sincronización | `Baseline sync`. | PASS | PASS |
| T-F0-011 | Hilos | Estrés SMP | `Baseline smp` en invitado con dos o más CPU visibles. | PASS | PASS |
| T-F0-012 | Excepciones | Excepciones Java | `Baseline exception`. | PASS | PASS |
| T-F0-013 | Excepciones | Stack overflow controlado | `Baseline stack`. | PASS | PASS |
| T-F0-014 | I/O | Lectura y escritura | `Baseline file <directorio>`. | PASS | PASS |
| T-F0-015 | I/O | Directorios, rutas, unidades y nombres | `Baseline paths <directorio>` con ruta por unidad y con ruta relativa. | PASS | PASS |
| T-F0-016 | Procesos | Proceso externo | `Baseline process <java.exe> <directorio de clases>`. | PASS | PASS |
| T-F0-017 | Red | TCP loopback | `Baseline tcp`. | PASS | PASS |
| T-F0-018 | Red | UDP loopback | `Baseline udp`. | PASS | PASS |
| T-F0-019 | NIO | Buffer directo y mapping | `Baseline nio <directorio>`. | FAIL | FAIL |
| T-F0-020 | ZIP/JAR | Creación y lectura | `Baseline zip <directorio>`. Ejecutar además `jar cf hello.jar Hello.class` y `java -cp hello.jar Hello`. | PASS | PASS |
| T-F0-021 | JNI | Carga de DLL OS/2 | `JniSmoke <DLL OS/2>`. | PASS | PASS |
| T-F0-022 | JNI | Parámetros y retorno | `JniSmoke <DLL OS/2> invoke`. | PASS | PASS |
| T-F0-023 | JNI | Compatibilidad IBM Java | DLL con headers IBM y sondas separadas para argumentos y retorno de 32 y 64 bits. | PASS | PASS |
| T-F0-024 | AWT | Ventana | `WindowSmoke awt` y verificar apertura, texto y cierre. | PASS | PASS |
| T-F0-025 | Swing | Ventana | `WindowSmoke swing` y verificar apertura, texto y cierre. | PASS | PASS |
| T-F0-026 | SWT | Aplicación SWT nativa | Arrancar aplicación SWT existente dentro de la sesión PM. | FAIL | FAIL |
| T-F0-027 | Eclipse | Arranque de Eclipse 3.0.2 | Arrancar con `-vm` y `-data` aislados. | FAIL | FAIL |
| T-F0-028 | Eclipse | Proyecto Java | Crear proyecto, compilar y ejecutar Hello World. | BLOQUEADO | BLOQUEADO |

La primera prueba GA5 se ejecutó en ArcaOS desde `C:\jdkf0-1215\smoke-ga5` con el SDK `1.6.0_27-b01-GA5`, el runtime aislado de Odin 0.8.9 y `LIBPATHSTRICT=T`. El registro `smoke-ga5.log` contiene cuatro ejecuciones de `F0 Hello` y confirma las VM Client y Server `20.0-b12`. SHA-256 `b72e0e7567f82c3902744e781cb08d84ec856afc86f82d0bb75e4ee4f7ee4049`.

El SDK reconstruido pasó T-F0-001 a T-F0-005 en `C:\jdkf0-1215\smoke-rebuilt` con el mismo runtime Odin 0.8.9 y los mismos parámetros. `smoke-rebuilt.log` confirma `1.6.0_27-b01-f0`, las VM Client y Server `20.0-b12`, `javac 1.6.0_27` y cuatro ejecuciones de `F0 Hello`. SHA-256 `110e1981f8a9b061f7ffdc7b235e08dfd4998a649ebaea9c8b200724660a1d9f`.

Se ejecutaron T-F0-006 a T-F0-020 desde `C:\jdkf0-1215\regression-ga5` con el mismo runtime. El registro `regression-ga5.log` documenta los parámetros de la matriz, eventos GC y códigos de retorno. T-F0-019 lanzó `EOFException` al leer el entero después de escribir mediante el mapping, aunque el lanzador devolvió 0. SHA-256 `558ab485f6602b494f3ec004f40d3d43584af2fa77ceebc199ed270667ba3bda`. La compilación se ejecutaba en el mismo equipo durante estas pruebas funcionales.

El SDK reconstruido reprodujo los resultados de GA5 en T-F0-006 a T-F0-020. T-F0-019 volvió a lanzar `EOFException` en `RandomAccessFile.readInt`, desde `Baseline.fileTest` en la línea 86. La consola intercaló la excepción después del inicio de T-F0-020a, pero la línea 86 corresponde a la lectura de NIO. T-F0-020 pasó sus tres pasos. SHA-256 de `regression-rebuilt.log` `e0000bd49020927eb7bb8a5db6b4563f2d2f26c8be3fb81e5597ce5d96935300`.

T-F0-021 y T-F0-022 pasaron en GA5 desde `C:\jdkf0-1215\jni-ga5`. El SDK GA5 generó el header con `javah -jni`. GCC 4.5.2 e ILINK compilaron la DLL OS/2 con `-Zomf -Zdll -shared` y los headers del SDK. `lx_export.py` confirmó la exportación `Java_JniSmoke_combine`. Tanto la carga sola como la llamada que verifica el paso y el retorno de un valor de 64 bits imprimieron `PASS JNI`. SHA-256 de `f0jniga5.dll` `98e3ac5564931d07cb49b4fde0ee31372e10154f682d4031ac203037515609eb`. SHA-256 de `jni-ga5.log` `f79aa341f632da2c62e0d091a5317019467aae6262b670996436c5f1bde9007b`.

T-F0-021 y T-F0-022 pasaron también con el SDK reconstruido usando la misma DLL compilada para GA5. SHA-256 de `jni-rebuilt.log` `c5712117d8e2d0797b8646fc6976b9effd0435ab1f89afec3350a4ad062fd2a0`.

El segundo SDK compilado desde limpio repitió T-F0-001 a T-F0-022 con el mismo resultado. T-F0-019 lanzó `EOFException` en `Baseline.fileTest` línea 86 y las otras 21 pruebas pasaron. SHA-256 de `regression-clean2.log` `84de740708473f47133336a97414ffc961b0bfb8ed3fee554edd5d505c882c31`. `smoke-clean2.log` y `jni-clean2.log` coinciden byte a byte con los del primer SDK reconstruido.

Para T-F0-023 se verificó IBM Java 1.3.1 SR10 en ArcaOS. El lanzador requirió `C:\java131\jre\dll` en el `BEGINLIBPATH` de la prueba para cargar `JV12MI36.DLL`. El SDK de IBM generó el header JNI. Una DLL compilada con el tipo estructurado `jlong` de sus headers pasó la carga en IBM, pero la llamada devolvió un valor que falló la comprobación de 64 bits. SHA-256 de `jni-ibm.log` `b56cc8473ba5814f706078b42c5fd1ba28d342de068ea6fada766712cc134e1b`. El intento con el tipo escalar pasó la carga y quedó sin un resultado de terminación verificable. Se repitió esa DLL escalar de forma directa. La llamada combinada pasó en GA5 y en el SDK limpio y falló en IBM Java. Una sonda posterior separó los casos con una sola DLL compilada por GCC 4.5.2 contra los headers del SDK IBM y con su `jlong` estructurado. IBM, GA5 y el SDK limpio devolvieron `9b9f9b97` tanto con argumentos `jint` como al consumir `0x1234567889abcdefL`. Al devolver un `jlong` construido con `CONST64`, GA5 y el limpio devolvieron `1234567889abcdef` e IBM devolvió cero. PASS de GA5 y del limpio en este alcance. El control IBM pasó los argumentos y falló el retorno de 64 bits con esta DLL. SHA-256 de `ibmprobe.dll` `622f81d179da3d2c4f021f1cfb1ea89504b50062e5b461ad267ec16a15e7c0e3`. Logs en `C:\jdkf0-1215\close`.

El JRE independiente reconstruido ejecutó `java -version` y una prueba Java2D con `-Djava.awt.headless=true`. Se dibujó un rectángulo sobre `BufferedImage` y se verificaron un píxel interior y uno exterior. SHA-256 de `standalone-rebuilt.log` `88da3fb0c9ac1b7bb8c68cc26038de9fec4ccd000942428489d243c604006f4f`. El JRE de GA5 también pasó después de poner sus carpetas de DLL delante del runtime de Odin. El primer intento de GA5 reportó un error al cargar `jvm.dll`. SHA-256 de `standalone-ga5.log` `131e246c83ff7ddb527ec0eeaa8dcf5aabe0686d42473d978bc9de350ce03d68`. Esta prueba complementa los casos de ventanas de la matriz, que requieren escritorio PM.

Como comprobación del código de prueba en macOS, Temurin 21 ejecutó los casos de asignación, GC, hilos, excepciones, archivos, NIO, ZIP, loopback y procesos. El sandbox bloqueó inicialmente los puertos locales, que funcionaron en la ejecución autorizada.


## Corrida de escritorio en ArcaOS físico

Se ejecutaron GA5 y el segundo SDK limpio en el escritorio de ArcaOS el 18-12-2026. Los cuatro ensayos de AWT y Swing registraron `OPENED` y `CLOSED_BY_VIEWER`. El propietario confirmó visualmente que las cuatro ventanas se veían correctamente. Cada ventana se identificó por runtime en su título.

Para SWT y Eclipse se extrajo en un directorio aislado el mismo paquete 3.0.2 con su SWT PM y su runtime C++ privado. SHA-256 del ZIP `b26821b702308cc8dc7a9fae4d30eab9144acc84586a240b96e036c26dc8a692`. Los dos ensayos SWT fallaron antes de mostrar una ventana con `SWTError: No more handles`. Las trazas byte a byte coinciden y señalan `Display.init` línea 1387, la comprobación tras `WinCreateMsgQueue`. SHA-256 de ambas trazas `5518eff58c5f4a567937032fe4c3433b9448e4d8d70fcd14fc152cf3130b892b`.

Eclipse 3.0.2 se lanzó con `javaw.exe`, configuraciones y workspaces separados. GA5 y el build limpio se detuvieron en la misma inicialización SWT antes de abrir el workbench. El ensayo de compilación y ejecución del proyecto quedó bloqueado en los dos SDK. SHA-256 de `GA5-eclipse.log` `7a5bc38895a8c6463772198f70cbe0468ae26c272c341b3d4e2c569baabc477f` y de `CLEAN-eclipse.log` `db84b7e390197cea7152680663ad31c2024a4ec5af621c9cfd85bc7b7278258d`.

Como control independiente, el mismo paquete abrió el workbench con Golden Code Java `1.4.1_07-gcd-b42-20040728`. El primer intento de la sonda creó el proyecto, pero no obtuvo el archivo de clase. El segundo control, con el builder de JDT configurado explícitamente y otro workspace, volvió a llegar al workbench. Su log aún no confirma la compilación ni la ejecución de Hello World.

Un ensayo adicional en otro hilo Java reprodujo el fallo SWT en ambos SDK. La sonda nativa verificó que `WinCreateMsgQueue` devolvió cero con `PMERR_MSG_QUEUE_ALREADY_EXISTS` (`0x1052`) y que `WinQueryQueueInfo(HMQ_CURRENT)` confirmó la cola existente. Ocurrió tanto en el hilo principal como en el hilo adicional de cada JVM.

Los comandos, las versiones y las trazas se conservaron en `C:\jdkf0-1215\clean2\desktop`.


### Control de compatibilidad de SWT y Eclipse

Se trabajó con una copia aislada del paquete Eclipse. La variante diagnóstica de `Display` consulta el handle de la cola existente solo después de `PMERR_MSG_QUEUE_ALREADY_EXISTS`, y conserva esa cola durante la eliminación de `Display`. La aplicación SWT abrió la ventana y la cerró con el temporizador con GA5 y con el SDK limpio. El programa y las trazas de referencia se conservaron en `C:\jdkf0-1215\close`.

En esa copia diagnóstica, Eclipse 3.0.2 abrió el workbench en ambos SDK y JDT creó `F0Hello.class`. El lanzamiento JDT seleccionó explícitamente `java.exe`. En los dos casos el hijo devolvió código 0 y escribió `F0 Hello` con la versión del SDK ensayado en el archivo de resultado. La consola de Eclipse no capturó la salida. La matriz principal mantiene el resultado del paquete SWT original, que se detuvo al crear la cola. SHA-256 de la evidencia en `retry-workspace-GA5/F0-desktop.log` `ae0979e5c51730790bd7abb1f7737b235570f44d7c8f0ab60ffec02fccafbc02` y de `retry-workspace-CLEAN/F0-desktop.log` `0e83b8261658355e35aa0b61d78cb4fdd89399c0cb060ccb2b7e907a8f49aa2a`.
