# Pruebas de regresión F0

Usar un directorio de trabajo nuevo por runtime y rutas absolutas a sus ejecutables. Compilar con el SDK bajo prueba con `javac -source 1.6 -target 1.6 Hello.java Baseline.java JniSmoke.java WindowSmoke.java`. Ejecutar con `java -cp .` seguido de la clase y argumentos de [la matriz](../../docs/baseline/F0/pruebas.md). Repetir con los mismos parámetros y conservar stdout, stderr, código y entorno por prueba. Aplicar un plazo desde el entorno de control y comprobar el proceso remoto tras toda interrupción.

Para JNI, generar `JniSmoke.h` con `javah -jni -classpath . JniSmoke` y compilar `jnismoke.c` con los headers del SDK, el linker OS/2 y exportación de `Java_JniSmoke_combine`. Verificar la exportación con `lx_export.py`. Para el caso IBM, generar el header y compilar con la ABI de su SDK. Ejecutar primero allí y luego cargar la misma DLL en GA5 y el JDK reconstruido. Conservar hash y comando de link.

Para SWT usar la aplicación nativa existente, sus JAR y DLL de la misma distribución. Para Eclipse usar el Eclipse 3.0.2 existente con `-vm` apuntando al Java ensayado y `-data` a un workspace nuevo. En el escritorio, comprobar apertura de SWT, arranque de Eclipse, creación de un proyecto con Hello World, compilación y ejecución. Registrar capturas, consola y `.metadata/.log`. La instalación y el workspace habitual quedan fuera de la prueba.
