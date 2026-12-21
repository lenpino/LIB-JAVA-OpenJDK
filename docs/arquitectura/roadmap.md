# Hoja de ruta

| Fase | Objetivo |
|---|---|
| F0 | Inicialización y reconstrucción del port original. [Cerrada con limitaciones documentadas](../baseline/F0/cierre.md). |
| F1 | Investigación y validación de mecanismos nativos mediante sondas. [Cierre técnico entregado](../investigacion/F1-cierre.md). |
| F2 | HotSpot Core nativo sin Odin. [En ejecución](../especificaciones/F2-hotspot-core.md). |
| F3 | Core JDK nativo sin Odin. |
| F4 | Incorporación y validación de HotSpot JIT, C1 y C2. |
| F5 | Validación de SWT y Eclipse. |
| F6 | AWT y Java2D nativos. |
| F7 | Componentes restantes, multimedia, auditoría y distribución de OpenJDK 6. |
| F8 | Evolución hacia versiones posteriores de OpenJDK. |

El propietario autorizó el inicio de F2 el 19 de diciembre de 2026. [Registro del primer control](../investigacion/F2-inicio.md)

## Approved F2 and F3 sequencing

F2 brings forward only the interruptible subprocess wait in `java.dll`'s `ProcessImpl`, with Odin ownership and the GA5 compatibility event. The remaining HotSpot Core services have priority. Full native process management starts after F2 closes, with a comparison of Odin, kLIBC and OpenJDK Solaris/Linux and a joint review with `java.io`. Named pipes and an auxiliary launcher are F3 candidates. Networking belongs to F3. [ProcessImpl architecture proposal](../especificaciones/F2-native-processimpl.md) · [GA5 binary evidence](../investigacion/F2-ga5-thread-dependencies.md)
