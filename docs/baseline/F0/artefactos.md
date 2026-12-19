# Artefactos

## SDK histórico

[Hobbes, ficha de OpenJDK 6 b27 GA5 SDK](https://hobbesgram.org/file/69c5b3dc_5fbc51f8).

```text
OpenJDK_6_b27_SDK_GA5.zip
SHA-256 f0f52adda86bc776c11b260815c2e7ea08fe65865d954fe212d18c958e179576
```

La descarga directa desde `ftp.netlabs.org` por HTTPS falló por discrepancia del nombre del certificado. El espejo Hobbes respondió por HTTPS y `unzip -tq` pasó. Los `README.OS2` y `CHANGES.OS2` internos coinciden byte a byte con los del repositorio. El SHA-256 identifica los bytes descargados y queda pendiente su cotejo con una suma publicada por Netlabs.

El SDK contiene un JRE en `jre/` con variantes Client y Server. El [manifiesto](manifiesto-ga5.csv) lista 978 archivos, incluida su suma SHA-256 individual. Hay 99 EXE o DLL LX. Este inventario corresponde al ZIP del SDK y su JRE interno. La descarga separada de JRE podría contener diferencias de empaquetado.

## Reconstrucción

Se generaron y ejecutaron las imágenes JDK/JRE de ambas reconstrucciones. Los manifiestos y su comparación están en [Estado de F0](cierre.md). La [auditoría EXE y DLL](dependencias-transitivas.md#auditoría-exe-y-dll-del-build-limpio) compara los binarios del build limpio con GA5.
