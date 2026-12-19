# Mapa de subsistemas

| Subsistema | Evidencia en GA5 y correlación inicial |
|---|---|
| Inicio, terminación, TLS, excepciones | Las JVM importan KERNEL32, DOSCALLS, ADVAPI32 y USER32. `hotspot/src/os/os2/vm/os_os2_init.cpp` llama a `RegisterLxDll` y `UnregisterLxDll`. `ForceWin32TIB` queda bajo `ODIN_FORCE_WIN32_TIB`. Presencia en fuentes no prueba activación. |
| Memoria virtual, hilos, sincronización y JIT | Las importaciones de ambas variantes apuntan a los mismos módulos. Revisar ordinales de KERNEL32 y llamadas en `hotspot/src/os/os2/vm` para atribuir primitivas concretas y dependencias de compilación como `libwrap`. |
| Archivos y procesos | `jhpi.dll` importa DOSCALLS, KERNEL32, GCC y kLIBC. El build utiliza `HPIS=windows` para OS/2. Pendiente separar trayectorias por operación. |
| Red y NIO | `jnet.dll`, `jnio.dll` y `jdtsock.dll` importan WS2_32. `jhprof.dll` importa WSOCK32. `jdk/src/os2/native/java/net/net_util_md_init.c` registra el módulo con Odin. |
| AWT, Java2D, fuentes e impresión | `jawtos2.dll` importa GDI32, DDRAW, USER32 y WINSPOOL, entre otros. `jfontmgr.dll` importa GDI32, USER32, PMSHAPI y JAWTOS2. Correlacionar con `jdk/src/windows/native/sun/windows` y los makefiles OS/2. |
| Multimedia | `jsound.dll` importa WINMM. `jsoundds.dll` importa DSOUND, WINMM, USER32 y OLE32OS2. |
| Seguridad y JNI | `jsmscapi.dll` importa CRYPT32 y ADVAPI32. `j2pkcs11.dll` importa KERNEL32, NTDLL, JAVA y JVM y tiene ruta de carga configurable. `jdk/src/os2/native/common/jdk_DllMain.cpp` utiliza el registro Odin para inicialización. |
