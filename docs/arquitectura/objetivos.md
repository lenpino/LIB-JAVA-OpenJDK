# Objetivos

Construir OpenJDK para OS/2 x86 con su ABI, preservar la compatibilidad JNI histórica y ejecutar aplicaciones de consola, SWT, Eclipse y aplicaciones gráficas. ArcaOS es el primer entorno de referencia. OpenJDK 6 es el primer objetivo y la arquitectura debe facilitar la evolución a versiones posteriores.

Se permiten las APIs de OS/2, kLIBC, el runtime de GCC, FreeType, zlib y bibliotecas auxiliares para OS/2 previa evaluación. El producto objetivo prescinde de Odin32, DLL de Windows y capas generales de emulación de Win32. F0 conserva Odin32 para medir el port original. El rendimiento, el consumo de memoria y el costo de las llamadas al sistema son criterios de diseño.
