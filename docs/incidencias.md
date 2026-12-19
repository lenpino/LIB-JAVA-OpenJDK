# Incidencias

## F0-001

14-12-2026 · Inicialización/F0a · Cerrada. La herramienta web no pudo abrir la conversación de origen. El propietario facilitó después el archivo local y se verificó que la copia coincide byte a byte. El [informe original](investigacion/REPORTE_PORT_OPENJDK6_OS2.md) quedó incorporado y se registró su [contraste con F0](baseline/F0/contraste-informe.md). Las verificaciones que requieren ArcaOS siguen pendientes por F0-002.

## F0-002

14-12-2026 · F0b–F0e · Resuelta para la VM `OldPC`. La consola de la VM había confirmado la IP terminada en `.87`. Tres intentos posteriores desde macOS devolvieron `Connection refused`. La consola mostró un intento de iniciar `sshd` con el mensaje `Could not load host key: /etc/ssh/ssh_host_dsa_key`. El mensaje por sí solo no establece si el daemon terminó o en qué dirección y puerto escuchaba.

La sesión de Eclipse recuperó logs de `OldPC` con `vm.sh` en la IP anterior, terminada en `.85`. La clave RSA ofrecida previamente en `.87` coincide con esa entrada y con la IP anterior usada en otra red. Las entradas existentes de `.87` corresponden a claves Ed25519 y ECDSA, lo que explica el rechazo cuando esa dirección ofreció RSA. Repetir el acceso a `.87` con la clave RSA anterior como referencia estricta devolvió el mismo rechazo TCP.

En la IP `.94` indicada por el propietario se autenticó una sesión SSH con terminal asignada, verificación estricta y la entrada RSA registrada como `.98`. `ver /r` devolvió OS/2 4.50, revisión 14.097. El [inventario parcial](baseline/F0/entorno.md#arcaos) corresponde a la VM. Las verificaciones en el equipo físico ArcaOS siguen pendientes.

## F0-003

14-12-2026 · F0b–F0c · Abierta. El README original pide una imagen Windows, mientras que `LocalEnv.tpl.cmd` usa por defecto el bootstrap OS/2 como origen de imports. Impacto. Todavía no se conoce el conjunto mínimo de material externo de un build completo. Hipótesis. Al configurar una compilación completa las reglas de respaldo de componentes se reducen o se satisfacen con GA5 para OS/2. Próxima acción. Ejecutar sanity y registrar el manifiesto de imports del build.
