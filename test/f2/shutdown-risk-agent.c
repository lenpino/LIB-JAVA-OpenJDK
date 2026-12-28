#define INCL_DOSPROCESS
#define INCL_DOSMODULEMGR
#define INCL_DOSSEMAPHORES
#include <os2wrap2.h>
#include <windows.h>
#ifndef DEF_VAL
#define DEF_VAL(value)
#endif
#include <odinlx.h>
#include <InnoTekLIBC/thread.h>
#include <jni.h>
#include <jvmti.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef DosGetInfoBlocks
#undef DosPostEventSem
#undef DosWaitEventSem

static jmethodID yield_method, interrupt_method, interrupted_method;
static jclass thread_class;
static volatile LONG heartbeat;
static os2_TID vm_thread_id;
static int record_gc_thread;
static int armed;
static int exit_slot = -1;
static os2_HEV crt_entered, crt_release, crt_finished;

static os2_TID current_tid(void)
{
    os2_PTIB tib = NULL;
    if (DosGetInfoBlocks(&tib, NULL) != 0 || tib == NULL || tib->tib_ptib2 == NULL)
        abort();
    return tib->tib_ptib2->tib2_ultid;
}

static void observe_crt_exit(void *value, int index, unsigned flags)
{
    const LONG before = heartbeat;
    if (value != &exit_slot || index != exit_slot || flags != 0 ||
        DosPostEventSem(crt_entered) != 0 || DosWaitEventSem(crt_release, 10000) != 0 ||
        heartbeat != before ||
        DosPostEventSem(crt_finished) != 0)
        abort();
}

static BOOL WINAPI observe_shutdown(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)instance;
    (void)reserved;
    if (reason == DLL_THREAD_DETACH && armed && current_tid() == vm_thread_id) {
        LONG before = heartbeat;
        DWORD status = 0;
        BOOL valid = GetExitCodeThread(GetCurrentThread(), &status);
        DosSleep(200);
        printf("DETACH VMThread handle-valid=%d exit-code=%lu daemon-progress=%ld\n",
               (int)valid, status, heartbeat - before);
        fflush(stdout);
    }
    return TRUE;
}

static void JNICALL daemon(jvmtiEnv *jvmti, JNIEnv *env, void *argument)
{
    jobject self = (jobject)argument;
    (void)jvmti;
    for (;;) {
        (*env)->CallVoidMethod(env, self, interrupt_method);
        (*env)->CallStaticBooleanMethod(env, thread_class, interrupted_method);
        (*env)->CallStaticVoidMethod(env, thread_class, yield_method);
        InterlockedIncrement((LONG *)&heartbeat);
    }
}

static void JNICALL gc_start(jvmtiEnv *jvmti)
{
    (void)jvmti;
    if (record_gc_thread) {
        vm_thread_id = current_tid();
        if (exit_slot >= 0 && __libc_TLSSet(exit_slot, &exit_slot) != 0)
            abort();
    }
}

static void JNICALL vm_initialization(jvmtiEnv *jvmti, JNIEnv *env, jthread thread)
{
    jclass local_thread;
    jobject self;
    jmethodID ctor;
    os2_HMODULE module;
    os2_ULONG object, offset;
    char name[os2_CCHMAXPATH];
    int index;

    (void)thread;
    if (DosQueryModFromEIP(&module, &object, sizeof(name), name, &offset,
                          (uintptr_t)&observe_shutdown) != 0 ||
        !RegisterLxDll((HINSTANCE)module, observe_shutdown, NULL,
                       ODINNT_MAJOR_VERSION, ODINNT_MINOR_VERSION,
                       IMAGE_SUBSYSTEM_WINDOWS_CUI))
        (*env)->FatalError(env, "Could not register shutdown observer");

    local_thread = (*env)->FindClass(env, "java/lang/Thread");
    if (!local_thread)
        (*env)->FatalError(env, "Could not find Thread");
    thread_class = (jclass)(*env)->NewGlobalRef(env, local_thread);
    ctor = (*env)->GetMethodID(env, thread_class, "<init>", "()V");
    yield_method = (*env)->GetStaticMethodID(env, thread_class, "yield", "()V");
    interrupt_method = (*env)->GetMethodID(env, thread_class, "interrupt", "()V");
    interrupted_method = (*env)->GetStaticMethodID(env, thread_class, "interrupted", "()Z");
    if (!ctor || !yield_method || !interrupt_method || !interrupted_method)
        (*env)->FatalError(env, "Could not resolve daemon methods");
    self = (*env)->NewObject(env, thread_class, ctor);
    if (!self)
        (*env)->FatalError(env, "Could not create shutdown daemon");
    self = (*env)->NewGlobalRef(env, self);
    if ((*jvmti)->RunAgentThread(jvmti, (jthread)self, daemon, self, JVMTI_THREAD_NORM_PRIORITY)
        != JVMTI_ERROR_NONE)
        (*env)->FatalError(env, "Could not launch shutdown daemon");
    for (index = 0; !heartbeat && index < 100; ++index)
        DosSleep(10);
    if (!heartbeat)
        (*env)->FatalError(env, "Daemon made no Java progress before shutdown");

    for (index = 0; index < 256; ++index) {
        jvmtiStackInfo *stack = NULL;
        jthread target = (jthread)self;
        if ((*jvmti)->GetThreadListStackTraces(jvmti, 1, &target, 0, &stack) != JVMTI_ERROR_NONE)
            (*env)->FatalError(env, "Safepoint stack snapshot failed");
        (*jvmti)->Deallocate(jvmti, (unsigned char *)stack);
    }
    printf("PASS JVMTI safepoint samples=256 daemon-progress=%ld\n", heartbeat);
    record_gc_thread = 1;
    if ((*jvmti)->ForceGarbageCollection(jvmti) != JVMTI_ERROR_NONE)
        (*env)->FatalError(env, "Could not record Serial VM thread");
    record_gc_thread = 0;
    if (!vm_thread_id || vm_thread_id == current_tid())
        (*env)->FatalError(env, "No distinct Serial VM thread");
}

static void JNICALL vm_death(jvmtiEnv *jvmti, JNIEnv *env)
{
    (void)jvmti;
    (void)env;
    armed = 1;
    printf("VMDeath armed callback for thread=%lx daemon-progress=%ld\n",
           (unsigned long)vm_thread_id, heartbeat);
    fflush(stdout);
}

JNIEXPORT jint JNICALL Agent_OnLoad(JavaVM *vm, char *options, void *reserved)
{
    jvmtiEnv *jvmti = NULL;
    jvmtiCapabilities caps;
    jvmtiEventCallbacks callbacks;
    (void)reserved;
    if (options != NULL && options[0] != '\0') {
        unsigned long entered, release, finished;
        char extra;
        if (sscanf(options, "%lu,%lu,%lu%c", &entered, &release, &finished, &extra) != 3)
            return JNI_ERR;
        crt_entered = (os2_HEV)entered;
        crt_release = (os2_HEV)release;
        crt_finished = (os2_HEV)finished;
        exit_slot = __libc_TLSAlloc();
        if (exit_slot < 0 || __libc_TLSDestructor(exit_slot, observe_crt_exit, 0) != 0)
            return JNI_ERR;
    }
    if ((*vm)->GetEnv(vm, (void **)&jvmti, JVMTI_VERSION_1_0) != JNI_OK)
        return JNI_ERR;
    memset(&caps, 0, sizeof(caps));
    caps.can_generate_garbage_collection_events = 1;
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.VMInit = vm_initialization;
    callbacks.VMDeath = vm_death;
    callbacks.GarbageCollectionStart = gc_start;
    if ((*jvmti)->AddCapabilities(jvmti, &caps) != JVMTI_ERROR_NONE ||
        (*jvmti)->SetEventCallbacks(jvmti, &callbacks, sizeof(callbacks)) != JVMTI_ERROR_NONE ||
        (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_ENABLE, JVMTI_EVENT_VM_INIT, NULL) != JVMTI_ERROR_NONE ||
        (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_ENABLE, JVMTI_EVENT_VM_DEATH, NULL) != JVMTI_ERROR_NONE ||
        (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_ENABLE, JVMTI_EVENT_GARBAGE_COLLECTION_START, NULL)
            != JVMTI_ERROR_NONE)
        return JNI_ERR;
    return JNI_OK;
}
