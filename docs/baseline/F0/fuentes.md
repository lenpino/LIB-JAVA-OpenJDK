# Fuentes de referencia

El origen histórico es [Netlabs Java](https://trac.netlabs.org/java), con el repositorio SVN `https://svn.netlabs.org/repos/java/trunk`. El remoto Git local `origin` apunta al [fork lenpino/LIB-JAVA-OpenJDK](https://github.com/lenpino/LIB-JAVA-OpenJDK). La [API de GitHub](https://api.github.com/repos/lenpino/LIB-JAVA-OpenJDK) identifica [OS2World/LIB-JAVA-OpenJDK](https://github.com/OS2World/LIB-JAVA-OpenJDK) como padre y fuente del fork. Su [master](https://github.com/OS2World/LIB-JAVA-OpenJDK/commit/1c980dfd100762c14cb25472ab8c0130091260d9) apunta al mismo commit de partida.

| Referencia | Identificador |
|---|---|
| Punto de partida local | `1c980dfd100762c14cb25472ab8c0130091260d9` |
| `master`, `os2-native`, `origin/master`, `origin/os2-native` y destino de `baseline-original` al iniciar | El mismo commit |
| Commit histórico «Release b27 GA5.» | `43f6a7c36b0306819a07c1aa22c02b0ae23cb346` |
| Objeto Git `openjdk/` en ambos puntos | `a5e2f6fa518993dcd276e483155ca326cbcc83e7` |

El commit `8d878f33` incorpora OpenJDK 6 b27 del vendor. Los cambios posteriores del árbol OpenJDK incluyen la API JPEG heredada, una corrección del intérprete y arreglos de diálogos y menús AWT. El hash del árbol igual al del commit de publicación acredita identidad de fuentes rastreadas, pendiente aún la comparación documental y material con los ejecutables distribuidos. Netlabs fecha la publicación el 17-02-2013.

`git diff 43f6a7c3 baseline-original -- openjdk libs tools doc README env.cmd LocalEnv.tpl.cmd` muestra cambios en `README` y `env.cmd`. El segundo agrega una ruta especial para recompilar solo HotSpot Client y copiar su DLL, además de modificar la agrupación para `tee`. También existen trabajos posteriores en IcedTea-Web, Java 17 y Java 21.

El árbol inicial tenía dos ficheros JNLP sin rastrear en IcedTea-Web. Conservados. Para reproducir el inventario inicial, usar `git status --short --branch`, `git branch -avv`, `git tag -n` y `git rev-parse baseline-original^{commit} 43f6a7c3:openjdk baseline-original:openjdk`.

El árbol contiene HotSpot, el JDK, langtools, CORBA, JAXP y JAX-WS. Las modificaciones de plataforma se concentran en `openjdk/hotspot/{make/os2,src/os/os2,src/os_cpu/os2_x86}`, el código `openjdk/jdk/src/os2` y las variantes y condicionales de los makefiles. [Informe técnico preliminar](../../investigacion/REPORTE_PORT_OPENJDK6_OS2.md) · [Contraste con F0](contraste-informe.md).

El [inventario por extensión](binarios-en-fuentes.csv) abarca OpenJDK, libs y tools. Incluye 23 EXE y 10 DLL en las herramientas, además de objetos, archivos y JAR de pruebas o build en OpenJDK. `libs/freetype/lib/freetype.lib` acompaña a los headers FreeType 2.3.11. Los binarios no están validados por formato ni atribuidos individualmente en este inventario.

Las licencias y avisos de OpenJDK se conservan en `openjdk/LICENSE`, `ASSEMBLY_EXCEPTION` y `THIRD_PARTY_README` y en los correspondientes componentes. La atribución por ejecutable de tools y la verificación del ABI y procedencia de la biblioteca FreeType siguen pendientes. Las dependencias de aprovisionamiento se registran en [dependencias.md](dependencias.md).
