# Decisiones arquitectónicas

| ID | Decisión |
|---|---|
| D-001 | Partir del árbol existente de OpenJDK 6 para OS/2. |
| D-002 | Mantener GCC y kLIBC durante las primeras etapas. |
| D-003 | Eliminar Odin32 de manera incremental. |
| D-004 | Establecer OS/2 como plataforma independiente dentro de OpenJDK. |
| D-005 | Minimizar modificaciones al código compartido de OpenJDK. |
| D-006 | Preservar las convenciones ABI y JNI existentes para OS/2. |
| D-007 | Validar los mecanismos nativos de OS/2 mediante sondas antes de sustituir las implementaciones centrales de HotSpot. |
| D-008 | Utilizar inicialmente una JVM interpretada y evaluar la variante `core` y el modo `-Xint`. |
| D-009 | Separar el port de plataforma de la modernización del toolchain. |
| D-010 | Incorporar un hito de validación SWT/Eclipse antes de completar AWT y Java2D. |
| D-011 | Utilizar OS/2 y ArcaOS como plataformas de referencia. |
| D-012 | Mantener la evolución hacia versiones posteriores de OpenJDK como criterio permanente de diseño. |
| D-013 | Eliminar dependencias de Odin sin introducir una nueva capa general de emulación Win32. |
| D-014 | Considerar rendimiento, consumo de memoria y eficiencia de las llamadas al sistema desde el diseño. |
| D-015 | Priorizar soluciones simples, mantenibles y verificables sobre optimizaciones especulativas. |
| D-016 | Require an OS/2 x86 ABI audit of generated JNI entries and their native wrappers during each C1 and C2 migration. [Calling-convention evidence and acceptance checks](../investigacion/F2-thread-local-storage.md#required-c1-and-c2-abi-checks) |
