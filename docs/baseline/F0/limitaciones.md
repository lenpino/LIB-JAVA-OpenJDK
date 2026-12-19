# Limitaciones originales

`doc/README.OS2` describe fallos de reserva de heap cuando la región contigua disponible es insuficiente y diferencias de heurística entre Client y Server. Documenta asimismo restricciones al mantener simultáneamente procesos que usan variantes diferentes. `doc/CHANGES.OS2` registra que las herramientas del SDK pueden requerir `BEGINLIBPATH` aunque los launchers principales no lo requieran. Son antecedentes documentales. Su reproducción controlada en ArcaOS está pendiente.

El SDK de GA5 depende de Odin32. Las importaciones estáticas y las rutas de carga dinámica se registran en [imports.md](imports.md) y [dependencias-transitivas.md](dependencias-transitivas.md). Aún no hay resultados de ejecución atribuibles a la plataforma.
