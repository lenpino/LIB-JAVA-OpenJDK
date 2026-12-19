# F1-ABI · DLL LX, llamadas y TLS

Se ejecutó la sonda nativa en ArcaOS físico, OS/2 4.50 revisión 14.103, con GCC 4.5.2, ILINK 5.0 y kLIBC del entorno de F0. Las dos compilaciones limpias superaron tres ensayos cada una. Cada ensayo incluyó dos ciclos de carga, llamada y descarga. [Sonda y procedimiento](../../test/sondas/README.md#f1-abi--carga-de-dll-llamadas-y-tls)

| Caso | Observación |
|---|---|
| Carga y ciclo de vida | La DLL se cargó desde la ruta del directorio aislado. El constructor y el destructor registraron 12 pares de eventos. El estado exportado empezó en `a51` en las 12 cargas y avanzó a `a52` en la segunda consulta de cada carga. |
| Resolución por nombre | Se resolvieron las cinco entradas LX de 32 bits. Una exportación ausente devolvió 127 (`ERROR_PROC_NOT_FOUND`). El fichero ausente devolvió 2 (`ERROR_FILE_NOT_FOUND`). |
| Frontera de llamada | Se verificó el paso de argumentos de 32 y 64 bits y el retorno de 32 bits. La llamada de retorno de 64 bits devolvió `fedcba9876543210`. Las llamadas usaron la convención `APIENTRY` de los headers del entorno. |
| TLS desde la DLL | El hilo principal pasó de `a01` a `a02` y el trabajador de cero a `b02`, mediante la misma posición TLS. El hilo principal conservó `a02` tras la llamada del trabajador. |
| Auditoría | Se capturaron 30 listas de módulos. Hubo 16 módulos antes de la carga, 17 durante la carga y 16 después de descargar. La DLL de prueba fue la única incorporación. Ningún nombre de módulo observado coincidió con el manifiesto de 74 binarios de Odin de F0. |

Las referencias al runtime de `abi.exe` y `f1abidll.dll` son `GCC452`, `LIBC063` y `DOSCALLS`. Coincidieron las tablas de imports y las cinco entradas exportadas entre las dos compilaciones. Las salidas de las iteraciones fueron idénticas al normalizar el directorio aislado. [Inventario de Odin de F0](../baseline/F0/dependencias-transitivas.md#distribución-aislada-de-odin-089)

| Captura en ArcaOS | SHA-256 de `build.log` | SHA-256 de `abi.exe` | SHA-256 de `f1abidll.dll` |
|---|---|---|---|
| `C:\jdkf1abi-b` | `1ebccbc5216561f39dac7513b5df5ddc99dcc6ee70383648f4b714be0c191d45` | `8370b1f8ae04ae3c3e6c98891acf07417d1d9316f14476c1e39baa2d19a0b99c` | `71adf23c99f8cb573ad98e23562cb54d55c33bf2efb086a60b4de56d6d9c23b0` |
| `C:\jdkf1abi-c` | `ac8e0d78553e56231216d21b524a62f0513ab853c72152e50fa7486a542c7b14` | `a1238aceedd0cdebfe04c881510462546ea1bf94365c6ea5f858df80d4fa210f` | `dd8d36b75b3b409d8d94546ec88d469bd4e333a8d5d3b7b86247561d60a97129` |

En `C:\jdkf1abi-a`, `weakld` informó una definición duplicada de `_feof` al enlazar las dos unidades del ejecutable con `-std=c99`. La compilación del ejecutable pasó con `-fgnu89-inline`. Se conservó el log original, SHA-256 `8d96fecd4338e931eed6ee6bcb1f47c84dc94033e7c7f2ba5faff2753368026a`.

## Control JNI

En `C:\jdkf1abi-jni4` se repitieron T-F0-021 y T-F0-022 con la misma clase y DLL de F0, en la variante Client de GA5 y del SDK reconstruido. Se verificó el SHA-256 de la DLL `98e3ac5564931d07cb49b4fde0ee31372e10154f682d4031ac203037515609eb`. Cada SDK superó tanto la carga sola como la llamada con argumentos y retorno de 64 bits.

| SDK | Resultado | SHA-256 del log |
|---|---|---|
| `1.6.0_27-b01-GA5` | Dos `PASS JNI`, código 0 | `fdcbf4d971204410017e87256cde3710599ec767e96686639f80cfe97923ec87` |
| `1.6.0_27-b01-f0` | Dos `PASS JNI`, código 0 | `1861f12b8e3e23d08734e766a866fde556a6c1cf379cf26863e1b8307fbd0ce0` |

Los primeros intentos del lanzador de control se detuvieron antes de ejecutar Java o al cargar la JVM. Se corrigieron la verificación del archivo, la generación de rutas y la configuración de `BEGINLIBPATH` mediante CMD conforme a F0. El control IBM de F0 queda como antecedente de la discrepancia en el retorno de 64 bits. [Regresión JNI de F0](../baseline/F0/pruebas.md)

**Dictamen parcial** · El ciclo básico de DLL LX, la frontera de llamada nativa y el aislamiento de TLS se reprodujeron en el entorno ensayado. Los controles JNI reproducen los resultados de GA5 y del SDK reconstruido para la DLL de F0. El alcance de la auditoría en ejecución son los ciclos de carga y descarga de `abi.exe`. [Matriz F1](../especificaciones/F1-sondas-nativas.md)
