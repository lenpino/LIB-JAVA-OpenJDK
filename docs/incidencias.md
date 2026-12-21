# Incidencias

## F0-001

14-12-2026 · Inicialización/F0a · Cerrada. La herramienta web no pudo abrir la conversación de origen. El propietario facilitó después el archivo local y se verificó que la copia coincide byte a byte. El [informe original](investigacion/REPORTE_PORT_OPENJDK6_OS2.md) quedó incorporado y se registró su [contraste con F0](baseline/F0/contraste-informe.md).

## F0-002

14-12-2026 · F0b–F0e · Resuelta para la VM `OldPC`. La consola de la VM había confirmado la IP terminada en `.87`. Tres intentos posteriores desde macOS devolvieron `Connection refused`. La consola mostró un intento de iniciar `sshd` con el mensaje `Could not load host key: /etc/ssh/ssh_host_dsa_key`. El mensaje por sí solo no establece si el daemon terminó o en qué dirección y puerto escuchaba.

La sesión de Eclipse recuperó logs de `OldPC` con `vm.sh` en la IP anterior, terminada en `.85`. La clave RSA ofrecida previamente en `.87` coincide con esa entrada y con la IP anterior usada en otra red. Las entradas existentes de `.87` corresponden a claves Ed25519 y ECDSA, lo que explica el rechazo cuando esa dirección ofreció RSA. Repetir el acceso a `.87` con la clave RSA anterior como referencia estricta devolvió el mismo rechazo TCP.

En la IP `.94` indicada por el propietario se autenticó una sesión SSH con terminal asignada, verificación estricta y la entrada RSA registrada como `.98`. `ver /r` devolvió OS/2 4.50, revisión 14.097. El [inventario parcial](baseline/F0/entorno.md#arcaos) corresponde a la VM.

Update · Resolved for the physical ArcaOS target as well. Strict SSH verification and `ver /r` identified OS/2 4.50 revision 14.103. F0 completed the clean SDK build there and F2 reused that target for the Core builds and regression. The later transient SSH interruption remains tracked separately under F2-001. [F0 physical build](baseline/F0/cierre.md) · [F2 physical reference](investigacion/F2-inicio.md#arcaos-físico)

## F0-003

14-12-2026 · F0b–F0c · Initial report. El README original pide una imagen Windows, mientras que `LocalEnv.tpl.cmd` usa por defecto el bootstrap OS/2 como origen de imports. Impacto. Todavía no se conoce el conjunto mínimo de material externo de un build completo. Hipótesis. Al configurar una compilación completa las reglas de respaldo de componentes se reducen o se satisfacen con GA5 para OS/2. Próxima acción. Ejecutar sanity y registrar el manifiesto de imports del build.

Update · Resolved for the reproduced F0 and F2 build configurations. F0 completed the clean SDK reconstruction with the GA5 OS/2 bootstrap and import image, GCC 4.5.2, kLIBC, ILINK 5.0, the Odin 0.8.9 release SDK, the recorded Java drops and shell/tools adapters. The prerequisite components were taken from their clean build outputs. F2 Core reused the OS/2 toolchain and GA5 bootstrap with an isolated output and retained the Odin dependencies still recorded in its LX imports. A Windows bootstrap image was unnecessary in both verified configurations. The inventories establish the inputs of those builds. [F0 build evidence](baseline/F0/cierre.md) · [F0 environment](baseline/F0/entorno.md) · [F2 build configuration](investigacion/F2-inicio.md#reproducción-del-build-de-control)

## F2-001 · G1 regression interrupted

2026-12-19 · Open, inconclusive. The physical ArcaOS target stopped responding over SSH after the page-commitment control logged the start of its G1 case. The reservation candidate had yet to be installed. The exit status and cause are unknown. This result does not block F2. A subsequent G1 run needs independent capture of the process outcome and target availability. [Reservation regression evidence](investigacion/F2-virtual-reservation.md#verified-evidence)

## F2-002 · GA5 javac bootstrap launch failure

Resolved for regression use. The original GA5 launch failure returned 6. Its cause remains unknown. GA5 subsequently compiled a fresh Java 6 program and both repository regression sources on the same physical target. The approved Core ran the new bytecode and passed the SMP and heap cases. [Compiler recovery and hashes](investigacion/F2-regression-javac.md)

## F2-003 · Concurrent JNI attach and detach

Open, inconclusive. An exploratory concurrent JNI attach/detach run intermittently exited with code 139 on the reservation reference, before the native TLS candidate was installed. The cause and failing worker phase were not established. The passing sequential JNI cycles and Java SMP workload exercise separate behavior. Track the concurrent matrix and disposition as a criterion for acceptance of the complete thread component. Initial isolated thread probes can proceed independently. [TLS evidence](investigacion/F2-thread-local-storage.md#verified-results) · [Thread lifecycle acceptance](especificaciones/F2-native-thread-lifecycle.md#incremental-validation-and-acceptance)

## F2-004 · CDS archive validation

Open, pending validation. `-Xshare:dump` returned 139 after the class-loading marker on both the page-commitment reference and the later reservation reference. Successful archive creation and loading remain pending. This result does not block the current F2 work. [CDS evidence](investigacion/F2-virtual-reservation.md#archive-ownership-follow-up)

## F2-005 · VMThread physical wait can follow a reused TID

Open, reproduced on ArcaOS. The kernel reassigned the completed thread's TID on the first attempt. A query with the original number returned `ERROR_THREAD_NOT_TERMINATED` for the replacement. If an independent native creator wins that race during shutdown, the hybrid Core's physical wait can follow the unrelated thread and stall. The original worker has already exited before that reassignment. The approved Core remains the coexistence reference under the tested workload. Isolated ProcessImpl and independent services may proceed. Closing the thread component requires an identity-bound termination result or a documented lifecycle guarantee that rules out this race for every supported thread creator. [Reproduction](investigacion/F2-shutdown-risk-probes.md#native-thread-identity) · [Acceptance](especificaciones/F2-native-thread-lifecycle.md#shutdown-acceptance)

## F2-006 · Odin exit callbacks can depend on stopped Java threads

Open, dependency reproduced on ArcaOS. An instrumented Odin detach callback ran on the VMThread while the final safepoint prevented the observed Java daemon from progressing. Odin holds its DLL-list mutex during callback delivery. The measured callback returned after a bounded delay and the JVM completed. The hybrid Core therefore has an explicit boundary on callback progress during shutdown. Closing the thread component requires eliminating this dependency or explicitly bounding and justifying every remaining supported callback path. [Reproduction](investigacion/F2-shutdown-risk-probes.md#odin-detach-at-the-final-safepoint) · [Ordering analysis](investigacion/F2-shutdown-ordering.md)

## F2-007 · SSH loss during the PID stress probe

Open for diagnosis. The ArcaOS owner reported that the kLIBC-based SSH service stopped operating during the high-volume subprocess probe and recovered access by rebooting. The recovered log shows a PID wrap and at least 61,440 launches. A subsequent result mismatch aborted the fixture before it could collect the original child or demonstrate reuse of the unreserved control PID. These observations establish a temporal association. They leave the underlying failure and its relationship to kLIBC process bookkeeping unverified. Physical regression may continue with focused probes. High-volume PID churn is deferred to an isolated environment. [Recovered trace and limits](investigacion/F2-process-identity-and-wait.md#termination-identity)

## F2-008 · Intermittent guard-page exception in the SMP control

Open for diagnosis. On ArcaOS 14.103, the first `Baseline smp` run of the approved noninterruptible-delay Core reported `EXCEPTION_GUARD_PAGE` in `KERNEL32+0x11c1d` on a Java worker in `_thread_in_vm`. The fault address was the lower bound of that thread's stack. The shared delay adapter for scheduler yield had yet to be staged. The approved control and the new candidate both passed the repeat with the same JVM flags and workload. The original fatal log and the two outcome logs were kept. [Delay and scheduler regression](investigacion/F2-native-timing-probe.md#delay-edge-cases-and-scheduler-yield)
