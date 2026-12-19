# SPEC-F0 · Reconstrucción de la línea base

Versión 1.0 del 14 de diciembre de 2026. Resumen operativo de la especificación aprobada, cuyo texto íntegro fue entregado en la conversación de inicio.

| Etapa | Evidencia requerida |
|---|---|
| Inicialización | Estado Git y procedencia, informe preliminar, documentación, instrucciones de agentes e integración OS/2 Toolkit. |
| F0a | Commit y versión, componentes y licencias, binarios incluidos, dependencias externas y relación con GA5. |
| F0b | Inventario en ArcaOS, versiones, bootstrap, función de la imagen Windows, configuración local y procedimiento. |
| F0c | GA5 aislado, sanity, JDK y JRE compilados y ejecutables, segunda compilación limpia, logs, hashes y ajustes justificados. |
| F0d | Matriz reproducible, pruebas de JNI, SWT y Eclipse, limitaciones originales y resultados de rendimiento comparables. |
| F0e | Auditoría de EXE/DLL, imports y exports, dependencias transitivas y dinámicas, procedencia de binarios y mapa de subsistemas. |

Conservar `master` y `baseline-original`. Trabajar en `os2-native` sin publicar cambios. Preservar los archivos originales y la instalación de Eclipse. F0 conserva arquitectura híbrida, ABI, JNI, compilador y kLIBC. La instalación de componentes del sistema, el cambio global de configuración y el reinicio requieren coordinación. Java 17, Java 21, cross-compilation e IcedTea-Web quedan fuera de F0, salvo un efecto comprobado de IcedTea-Web sobre el producto base.

El cierre exige una compilación limpia reproducible, ejecución de aplicaciones, validación funcional y rendimiento, auditoría binaria y un informe explícito sobre la evidencia disponible para una futura sustitución de Odin. F1 requiere aprobación separada.
