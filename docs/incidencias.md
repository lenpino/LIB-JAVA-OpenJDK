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

Historical, investigation deferred. An exploratory concurrent JNI attach/detach run intermittently exited with code 139 on the reservation reference, before the native TLS candidate was installed. The cause and failing worker phase remain unknown. [TLS evidence](investigacion/F2-thread-local-storage.md#verified-results)

Stage 4 comparison passed. The Stage 3 image and both routes of the Stage 4 image completed six processes each with four overlapping external JNI workers. All 18 processes exited with code 0 and completed 576 attach/detach cycles in total. The revised probe waits on each worker individually after all four have shared an attached interval. This satisfies the Stage 4 concurrency criterion. Preserve the original result and resume diagnosis if exit 139 recurs or if a new result provides evidence of the original failure. [Stage 4 comparison and process evidence](investigacion/F2-native-thread-probes.md#concurrent-external-jni-comparison) · [Thread lifecycle acceptance](especificaciones/F2-native-thread-lifecycle.md#incremental-validation-and-acceptance)

## F2-004 · CDS archive validation

Open, pending validation. `-Xshare:dump` returned 139 after the class-loading marker on both the page-commitment reference and the later reservation reference. Successful archive creation and loading remain pending. This result does not block the current F2 work. [CDS evidence](investigacion/F2-virtual-reservation.md#archive-ownership-follow-up)

The approved zero-import Core and the rebuilt hybrid Core both failed `-Xshare:dump` at `JVM+0x2017d9` after the class-loading marker on the same ArcaOS host. Both watchdogs recorded exit 127 and the logs reported SIGSEGV. Disabling biased locking on the native Core changed the fault location and still failed. GA5 Client generated a 13,434,880-byte archive. GA5 then rejected required sharing with “Unable to reserve shared region.” Both Core builds rejected required sharing because no archive was created. Automatic sharing started successfully in all three profiles. This comparison separates the historical Core dump failure and GA5 reservation failure from the native mapping change. Full CDS creation and loading in native Core remain pending. Checksummed commands, statuses and logs manifest SHA-256 `877a0eed45256aa51ab887163744dcad28ce56bdab66d95a0b1ca4dd6e166072`.

The native Core rejected a hash-verified copy of the GA5 archive with the different HotSpot build diagnostic and exit 1. That control reaches the archive compatibility check before the native region mapping.

The native and hybrid Exceptq reports match on the failing instruction and the first nine relative JVM offsets. The corresponding Core map places the fault in biased locking, called by `ObjectSynchronizer::fast_enter` from `instanceRefKlass::acquire_pending_list_lock`. The caller chain comes from `PermGen::mem_allocate_in_gen` during constant pool allocation. The dump begins before ordinary Java class initialization. Disabling biased locking only moves the null dereference into the synchronizer. The observed failure is in the dump-time collection, before the archive writer or the F2 file mapping code.

On an otherwise identical run with `-XX:PermSize=32m -XX:MaxPermSize=64m`, both Core profiles produced an archive. The native Core loaded its own archive with `-Xshare:on` and reported sharing enabled. The hybrid rejected its own archive at the required-address mapping step. Linux and Solaris use `mmap` with the requested fixed address and propagate mapping failure. Windows uses a section view at the requested address and its separate executable-region path. The OS/2 native region contract requires the same fixed address and protection. The tuned result verifies archive generation and loading on native Core for that configuration. The default-size dump failure remains a historical Core issue. [PermGen allocation](../openjdk/hotspot/src/share/vm/memory/permGen.cpp) · [Linux mapping](../openjdk/hotspot/src/os/linux/vm/os_linux.cpp) · [Solaris mapping](../openjdk/hotspot/src/os/solaris/vm/os_solaris.cpp) · [Windows mapping](../openjdk/hotspot/src/os/windows/vm/os_windows.cpp)

The owner approved conditional F2 CDS acceptance with `-XX:PermSize=32m -XX:MaxPermSize=64m`. The candidate without `os2wrap2.h` repeated archive creation, reported sharing with `-Xshare:on`, and passed SMP with sharing required. F2-004 remains open for default-size dumps. The historical required-address failures remain comparison evidence. Investigation of this defect is outside the remaining F2 work.

## F2-005 · VMThread physical wait can follow a reused TID

Resolved for the native VMThread. The existing DOS event now transfers retirement ownership after the final safepoint and HotSpot epilogue. The destroyer completed while the test held the native worker in kLIBC teardown. The physical wait remains a hybrid limitation. ArcaOS reassigned a completed TID on the first attempt, and a query of that number returned `ERROR_THREAD_NOT_TERMINATED` for the replacement. [Reproduction](investigacion/F2-shutdown-risk-probes.md#native-thread-identity) · [Native acceptance evidence](investigacion/F2-shutdown-ordering.md#physical-arcaos-validation)

## F2-006 · Odin exit callbacks can depend on stopped Java threads

Resolved for the native VMThread. Its kLIBC entry owns the worker and bypasses Odin thread detach. The observer armed during VMDeath and recorded zero VMThread detach callbacks in the native runs. In the Odin-owned control, the detach callback ran under Odin's DLL-list mutex after Java daemon progress had stopped. It completed after a bounded delay. This remains a hybrid limitation. [Reproduction](investigacion/F2-shutdown-risk-probes.md#odin-detach-at-the-final-safepoint) · [Native acceptance evidence](investigacion/F2-shutdown-ordering.md#physical-arcaos-validation)

## F2-007 · SSH loss during the PID stress probe

Open for diagnosis. The ArcaOS owner reported that the kLIBC-based SSH service stopped operating during the high-volume subprocess probe and recovered access by rebooting. The recovered log shows a PID wrap and at least 61,440 launches. A subsequent result mismatch aborted the fixture before it could collect the original child or demonstrate reuse of the unreserved control PID. These observations establish a temporal association. They leave the underlying failure and its relationship to kLIBC process bookkeeping unverified. Physical regression may continue with focused probes. High-volume PID churn is deferred to an isolated environment. [Recovered trace and limits](investigacion/F2-process-identity-and-wait.md#termination-identity)

## F2-008 · Intermittent guard-page exception in the SMP control

Open for diagnosis. On ArcaOS 14.103, the first `Baseline smp` run of the approved noninterruptible-delay Core reported `EXCEPTION_GUARD_PAGE` in `KERNEL32+0x11c1d` on a Java worker in `_thread_in_vm`. The fault address was the lower bound of that thread's stack. The shared delay adapter for scheduler yield had yet to be staged. The approved control and the new candidate both passed the repeat with the same JVM flags and workload. The original fatal log and the two outcome logs were kept. [Delay and scheduler regression](investigacion/F2-native-timing-probe.md#delay-edge-cases-and-scheduler-yield)

The Stage 1 campaign completed 12 bounded runs on the original noninterruptible-delay image and 12 on the approved local-time Core with no recurrence. The original fatal log remains the failure evidence. Continue this diagnosis independently if the fault recurs or a controlled case provides new causal evidence. [Bounded F2-008 rerun](investigacion/F2-joint-thread-migration.md#hybrid-control-and-bounded-f2-008-rerun)

The later signal-dispatch control matched the original report's exception code, module-relative fault location, first native frames, and fault address at the stack lower bound. The cause remains open. Both reports remain comparison inputs after Stage 3 closure. [Signature comparison](investigacion/F2-joint-thread-migration.md#guard-fault-signature) · [Stage 3 closure](investigacion/F2-exception-and-guard-entry.md#console-ingress-and-stage-3-closure)

The pinned Odin binary places the recorded faulting instruction in its guard exception handler, at a stack-bound read following `GetThreadTEB`. The pointer in both reports equals the Java worker's lower stack address. The original exception and pointer provenance remain open. Keep this diagnosis independent of the hybrid JNI detach behavior until evidence links the two. [Instruction and thread lifecycle comparison](investigacion/F2-joint-thread-migration.md#f2-008-instruction-and-thread-lifecycle)

The VMThread campaign reproduced the signature twice on the hybrid route with the shutdown observer. Both JVMs exited with code 1 after the JVMTI sample marker. The daemon was in `_thread_in_vm`, the instruction was `KERNEL32+0x11c1d`, and the fault address was the lower stack bound. The fatal report hashes are recorded with the campaign. [VMThread campaign](investigacion/F2-shutdown-ordering.md#physical-arcaos-validation)

Stage 5 repeated the SMP case in 12 processes and the SMP plus 256-sample JVMTI observer case in three processes on the accepted coexistence JVM with the kLIBC backend selected. The watchdog reported 15 normal exits with code 0 on physical ArcaOS 14.103. The logs contained no F2-008 signature. The incident remains open for the hybrid route, and the bounded native-profile result is retained for future comparisons. Log and watchdog status manifest SHA-256 `19e2bec3e12bae2ca74eb651e2fa89a89df71703e958fefa38e196bc1cca4daa`. [Prior signature comparison](investigacion/F2-joint-thread-migration.md#guard-fault-signature)

The separate Core candidate with zero direct Odin imports passed the SMP check, concurrent JNI and SMP workload, and the VMThread invocation observer on physical ArcaOS. The campaign produced no recurrence of the recorded F2-008 signature. The rebuilt hybrid SMP smoke also passed. [Zero direct import candidate](investigacion/F2-odin-residual-dependencies.md#zero-direct-import-candidate)
