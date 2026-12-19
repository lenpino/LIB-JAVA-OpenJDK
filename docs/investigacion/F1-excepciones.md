# F1-EXC · Sondas y estado de ejecución

El 18 de diciembre de 2026 se preparó una sonda para verificar el orden y la retirada de handlers, el aislamiento de la cadena de excepciones por hilo, el rearmado de una página guard y la terminación de hijos tras un fallo de escritura o agotamiento de una pila de 64 KiB. Los fallos deliberados tienen un supervisor con tiempo límite y un caso de control de pila. [Procedimiento y resultados esperados](../../test/sondas/README.md#f1-exc--excepciones-y-pila)

| Intento | Evidencia |
|---|---|
| `C:\jdkf1exc-a` | GCC 4.5.2 rechazó con `-Werror` la inicialización del registro de excepción y dos argumentos de tipo `PCSZ` de `DosExecPgm`. El log, recuperado y verificado por SHA-256, es `c0792a2f0e85aedbad402ba251880079d768f84a9093ef21486b0184e2f973`. |
| `C:\jdkf1exc-b` | Se corrigieron el inicializador y los tipos de argumentos. Las fuentes se transfirieron y se verificaron antes de ejecutar el comando. SSH devolvió código 1. La recuperación posterior del log y del ejecutable agotó el tiempo de conexión. El código por sí solo no identifica qué paso falló. |

Antes de recuperar ArcaOS, la comprobación local con Clang y el header `os2emx.h` extraído del archivo de GCC pasó con `-std=c99 -Wall -Wextra -Werror -fsyntax-only`.

Durante la interrupción, la conexión al ArcaOS físico agotó el plazo y el equipo no respondió a la comprobación ICMP. La VM de EclipseOS2 tampoco estuvo accesible en su última dirección verificada.

Una vez restablecido el acceso a ArcaOS, `ver /r` volvió a identificar OS/2 4.50 revisión 14.103. En `C:\jdkf1exc-b`, el directorio, los tamaños y los hashes confirmaron que `build.log` y `except.exe` quedaron en cero bytes. El volumen disponía de espacio libre tras la recuperación. El intento B carece de resultados recuperables. El lanzador permite repetir los controles con `routine` y ejecutar después `guard`, `unhandled` y `stack` por separado para atribuir cada resultado.

## Resultados hasta la pausa

En `C:\jdkf1exc-c`, la cadena pasó tres veces. Los trabajadores breves de los otros dos controles devolvieron 309 (`ERROR_INVALID_THREADID`) en `DosWaitThread`. Se conservó `build.log`, SHA-256 `fc4f4b8929848c2808845ab430cedd441e9e0de4127ff757153dd51f7b15b938`. Se añadió un semáforo de finalización para exigir evidencia de que el trabajador publicó su resultado antes de aceptar 309 como salida de la recogida.

| Captura en `C:\jdkf1exc-d` | Observación | SHA-256 |
|---|---|---|
| `build.log` | Tres ejecuciones correctas de cada control. La cadena dio `21` y, tras retirar el handler interno, `1`. El trabajador y el hilo principal usaron sus propios handlers. La recursión corta devolvió 6 y el hijo salió con `0/0`. | `9b348cf3031597e7dfc9857a816b5ce3a25782443e8d4a1bf31ac65a1572da82` |
| `guard.log` | Una ejecución correcta. Se produjo una excepción en cada uno de los dos armados y la página quedó escribible después de cada acceso. | `e7ace08fd8319fd7dfa4a3827adfc928ec6524e06071f6a8cb06a87920a7d649` |
| `unhandled.log` | LIBC Next registró `SIGSEGV`, generó un informe de diagnóstico y el supervisor recogió `TC_EXIT/127`. La aserción esperaba `TC_TRAP` y falló. | `6495baa2a0ef48184cf389489ef01562d699ecbd366047df27fdb22a5ee0a538` |
| `stack.log` | El hijo terminó con `TC_EXCEPTION/5` al exceder el límite de pila. La aserción esperaba `TC_TRAP` y falló. | `99b37b21a870d13a23b39df0409c49b9e7398465e30585b80f8fd1d366f0214f` |

La referencia de IBM CP2, campo `RESULTCODES.codeTerminate`, documenta `TC_TRAP` para un hijo de 16 bits y `TC_EXCEPTION` para una excepción en un hijo de 32 bits. El significado específico del resultado 5 queda abierto. Los ensayos se pausaron hasta que el propietario autorizó el intento final.

## Repetición completa

Se actualizaron las aserciones para distinguir la salida de LIBC Next con diagnóstico `SIGSEGV` (`TC_EXIT/127`) de la terminación por excepción en la sonda de pila de ArcaOS 14.103 (`TC_EXCEPTION/5`). El supervisor comprobó el PID del hijo en los dos casos y mantuvo `TC_EXIT/0` como resultado del control de pila corta.

Las dos compilaciones limpias terminaron con código 0. Se verificaron 36 casos, 18 estados de hijos y seis diagnósticos `SIGSEGV` vinculados al PID del hijo correspondiente. Coincidieron las tablas de imports LX. El conjunto completo de escenarios de la sonda F1-EXC pasó en ambas compilaciones.

| Directorio ArcaOS | SHA-256 de `build.log` | SHA-256 de `except.exe` |
|---|---|---|
| `C:\jdkf1exc-e` | `6b4009c48e55a8e2124c5a68c610a1b75cc0d82d9c979917aabddea353a76a03` | `fe8e310d7c4fbcc9fbd3146712a24bd16be956d60c3e9d26e637b0073bb34539` |
| `C:\jdkf1exc-f` | `46308d8dd664060092b170306c0c9b9a139f25a4879a87fe4eef6755037b8810` | `04705d756e5f24c120a47167621dbc3f39f9057860c3bdd9571416288d7f2727` |
