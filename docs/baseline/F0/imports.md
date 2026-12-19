# Importaciones del SDK GA5 histórico

La auditoría con `lx_export.py` abarcó los 99 EXE/DLL y completó los 99 sin error. Los 99 tienen formato LX y produjeron 7 157 filas de importación por artefacto, módulo y símbolo. El [CSV](imports.csv) conserva nombres y ordinales detectados. Los nombres de módulos Win32 en el CSV identifican las interfaces solicitadas. La identidad de la DLL que resuelve la carga requiere el árbol externo de Odin y la comprobación en ArcaOS.

Para reproducir desde macOS, activar las herramientas del toolkit en PATH y ejecutar:

```sh
python3 tools/f0/auditar-lx.py /ruta/SDK.zip /ruta/resultados
```

El script produce hash por miembro, formatos, imports CSV y exports e imports completos en JSON. Las filas con símbolo vacío registran módulos declarados sin símbolo recuperado. Los ordinales de OS/2 pueden contrastarse con bibliotecas de importación IBM y `extract_omf_lib_ordinals.py`. Para los módulos Odin se requieren los mapas de la versión exacta o sus DLL. Verificar casos puntuales con `lx_resolve_imports.py --all-objects --summary --kind import`.

El SDK contiene launchers, las dos JVM, bibliotecas centrales y demos JVMTI. Que los EXE/DLL sean LX aporta evidencia de formato, mientras que la atribución del código y los datos exige trazabilidad de fuentes y de empaquetado. El alcance excluye ejecutables ocultos dentro de archivos anidados, si existieran, y módulos del sistema o de Odin externos al ZIP.

| Artefacto | Exportaciones verificadas |
|---|---|
| `client/jvm.dll` y `server/jvm.dll` | `JNI_CreateJavaVM` (#8), `JNI_GetDefaultJavaVMInitArgs` (#9), `JNI_GetCreatedJavaVMs` (#10). 253 entradas de exportación por variante. |
| `jawt.dll` | `JAWT_GetAWT` (#1). |
| `jhpi.dll` | `DLL_Initialize` (#1). |
