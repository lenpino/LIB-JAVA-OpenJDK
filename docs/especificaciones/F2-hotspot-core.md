# F2 · HotSpot Core nativo para OS/2 x86

**Estado** · Iniciada el 19 de diciembre de 2026 por autorización del propietario. [Cierre técnico de F1](../investigacion/F1-cierre.md)

## Objetivo

Construir una `jvm.dll` LX para OS/2 x86 de 32 bits con GCC 4.5.2 y kLIBC, arrancar HotSpot Core en consola y ejecutar bytecode interpretado. Mantener los puntos de entrada y las convenciones JNI de GA5. Usar `Variant=core` para la variante de prueba y GA5 y el SDK reconstruido como controles históricos. [Cierre de F0](../baseline/F0/cierre.md) · [Decisiones](../arquitectura/decisiones.md)

## Secuencia de integración

1. Construir el Core híbrido con el toolchain de F0. Localizar los requisitos específicos de la variante y probar con el mismo JDK de referencia. Auditar módulos y exports para usar este binario como control de la sustitución posterior.
2. Integrar la inicialización de DLL LX, el descubrimiento de su propia ruta y la búsqueda de sus dependencias. Probar carga, resolución de las tres entradas de invocación JNI y descarga desde un ejecutable de consola OS/2. Cotejar los exports con los consumidores de F0.
3. Portar memoria virtual, TLS, creación y coordinación de hilos y protección de pila a las primitivas probadas en F1. Probar la correspondencia con CodeCache y los stubs x86, los hilos adjuntos mediante JNI, el intercambio de señales entre hilos, las guardas, la recuperación de desbordamiento y los fallos fatales. Conservar los negativos observados en ArcaOS.
4. Probar el arranque con el JDK de referencia y registrar el origen de cada módulo cargado. `os::native_java_library` y `ClassLoader::load_zip_library` cargan bibliotecas del JDK durante el arranque. `java.dll` y `jzip.dll` de GA5 traen imports Win32. La auditoría debe atribuir estos imports al componente que los introduce y documentar, antes del cierre, cualquier dependencia del Core JDK cuya eliminación corresponda a F3. [Inventario de GA5](../baseline/F0/imports.csv) · [Carga de bibliotecas Java](../../openjdk/hotspot/src/share/vm/runtime/os.cpp#L372) · [Carga de ZIP](../../openjdk/hotspot/src/share/vm/classfile/classLoader.cpp#L599)
5. Ejecutar regresión en ArcaOS físico con Java en consola, GC, safepoints, contención, JNI y diagnóstico. Cotejar imports LX, exportaciones y módulos en ejecución frente al control híbrido. Repetir el build y las pruebas desde un directorio limpio.

## Evidencia de aceptación

- La JVM candidata se compila y enlaza con el entorno nativo sin SDK de Odin. Sus imports, el cierre transitivo y la carga de la JVM desde un proceso nativo se auditan contra el control de F0.
- Un caso en consola verifica invocación JNI, arranque y ejecución interpretada de bytecode. Los escenarios registran si intervienen bibliotecas del JDK híbrido y qué módulos incorporan al proceso.
- La regresión cubre arranque y terminación, asignación y GC, progreso con varios hilos, safepoints y desbordamiento de pila. Se repiten T-F0-021 y T-F0-022 con la DLL JNI de referencia y se conservan versiones, parámetros, códigos de salida y hashes. [Regresión F0](../baseline/F0/pruebas.md)
