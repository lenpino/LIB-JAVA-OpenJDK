# Primera entrega F0 · 14 de diciembre de 2026

`os2-native` es la rama activa. Ella, `master` y la etiqueta anotada `baseline-original` parten del commit `1c980dfd100762c14cb25472ab8c0130091260d9`. Se conservaron dos entradas JNLP sin rastrear preexistentes. El árbol `openjdk/` coincide con el del commit histórico de release GA5. La equivalencia con todos los binarios distribuidos sigue por comprobar. [Evidencia Git](fuentes.md).

Se prepararon el README del fork, las instrucciones para Codex y Claude Code, los objetivos, las decisiones D-001 a D-015, la hoja de ruta y las carpetas de investigación, especificación, baseline, sondas y regresión. El archivo de especificación local es un resumen operativo. El informe técnico original se incorporó después de esta primera entrega. [Contraste con F0](contraste-informe.md).

En macOS funcionan el toolkit de Codex, la biblioteca IBM y las herramientas LX. Claude Code tiene el plugin registrado. El inventario de la máquina de compilación requiere confirmar primero la identidad SSH de ArcaOS. Los candidatos de bootstrap, linker, Odin SDK, Ant, JAXB y demás insumos figuran en el procedimiento y las dependencias. [Entorno](entorno.md), [dependencias](dependencias.md), [procedimiento](procedimiento-build.md).

Tras confirmar el destino SSH, inventariar el toolchain, ejecutar el SDK GA5 en aislamiento y correr sanity antes del primer build completo. F0 sigue abierta.
