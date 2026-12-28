#include <windows.h>
#include <jni.h>
#include <jvmti.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { worker_count = 4, attach_cycles = 8 };

struct rendezvous {
    HANDLE reached;
    LONG count;
};

struct concurrent_run {
    struct rendezvous starting[attach_cycles];
    struct rendezvous attached[attach_cycles];
    LONG detached[attach_cycles];
};

struct worker {
    JavaVM *vm;
    volatile LONG passed;
    struct concurrent_run *concurrent;
};

static int check_java_call(JNIEnv *env, jint value)
{
    jclass integer = (*env)->FindClass(env, "java/lang/Integer");
    jmethodID value_of, int_value;
    jobject boxed;
    jint actual;

    if (!integer)
        return 0;
    value_of = (*env)->GetStaticMethodID(env, integer, "valueOf", "(I)Ljava/lang/Integer;");
    if (!value_of)
        return 0;
    int_value = (*env)->GetMethodID(env, integer, "intValue", "()I");
    if (!int_value)
        return 0;
    boxed = (*env)->CallStaticObjectMethod(env, integer, value_of, value);
    if (!boxed || (*env)->ExceptionCheck(env))
        return 0;
    actual = (*env)->CallIntMethod(env, boxed, int_value);
    return !(*env)->ExceptionCheck(env) && actual == value;
}

static int yield_in_java(JNIEnv *env)
{
    jclass thread = (*env)->FindClass(env, "java/lang/Thread");
    jmethodID yield;

    if (!thread)
        return 0;
    yield = (*env)->GetStaticMethodID(env, thread, "yield", "()V");
    if (!yield)
        return 0;
    (*env)->CallStaticVoidMethod(env, thread, yield);
    return !(*env)->ExceptionCheck(env);
}

static int meet(struct rendezvous *gate, const char *phase, int cycle)
{
    if (InterlockedIncrement(&gate->count) == worker_count) {
        printf("JNI cycle %d %s workers=%d\n", cycle, phase, worker_count);
        fflush(stdout);
        if (!SetEvent(gate->reached))
            return 0;
    }
    return WaitForSingleObject(gate->reached, 15000) == WAIT_OBJECT_0;
}

static DWORD WINAPI run_worker(LPVOID arg)
{
    struct worker *worker = (struct worker *)arg;
    JavaVM *vm = worker->vm;
    int cycle;

    for (cycle = 0; cycle < attach_cycles; ++cycle) {
        JNIEnv *env = NULL;
        void *current = NULL;
        jint status = (*vm)->GetEnv(vm, &current, JNI_VERSION_1_6);
        if (status != JNI_EDETACHED) {
            fprintf(stderr, "GetEnv before attach returned %ld in cycle %d\n",
                    (long)status, cycle);
            return 1;
        }
        if (worker->concurrent && !meet(&worker->concurrent->starting[cycle], "starting", cycle))
            return 1;
        status = (*vm)->AttachCurrentThread(vm, (void **)&env, NULL);
        if (status != JNI_OK) {
            fprintf(stderr, "AttachCurrentThread returned %ld\n", (long)status);
            return 1;
        }
        status = (*vm)->GetEnv(vm, &current, JNI_VERSION_1_6);
        if (status != JNI_OK || current != env ||
            !check_java_call(env, 1000 + cycle) || !yield_in_java(env)) {
            fprintf(stderr, "JNI call failed for attached thread in cycle %d\n", cycle);
            if ((*env)->ExceptionCheck(env))
                (*env)->ExceptionDescribe(env);
            (*vm)->DetachCurrentThread(vm);
            return 1;
        }
        if (worker->concurrent && !meet(&worker->concurrent->attached[cycle], "attached", cycle)) {
            (*vm)->DetachCurrentThread(vm);
            return 1;
        }
        status = (*vm)->DetachCurrentThread(vm);
        if (status != JNI_OK) {
            fprintf(stderr, "DetachCurrentThread returned %ld\n", (long)status);
            return 1;
        }
        if ((*vm)->GetEnv(vm, &current, JNI_VERSION_1_6) != JNI_EDETACHED) {
            fprintf(stderr, "GetEnv did not report detached in cycle %d\n", cycle);
            return 1;
        }
        if (worker->concurrent &&
            InterlockedIncrement(&worker->concurrent->detached[cycle]) == worker_count) {
            printf("JNI cycle %d detached workers=%d\n", cycle, worker_count);
            fflush(stdout);
        }
    }
    worker->passed = 1;
    return 0;
}


static int has_jvmti_interrupt_state(jvmtiEnv *jvmti, jthread thread, int expected)
{
    jvmtiStackInfo *stack = NULL;
    jint state;
    int matched;

    if ((*jvmti)->GetThreadState(jvmti, thread, &state) != JVMTI_ERROR_NONE ||
        ((state & JVMTI_THREAD_STATE_INTERRUPTED) != 0) != expected ||
        (*jvmti)->GetThreadListStackTraces(jvmti, 1, &thread, 0, &stack) != JVMTI_ERROR_NONE)
        return 0;
    matched = ((stack[0].state & JVMTI_THREAD_STATE_INTERRUPTED) != 0) == expected;
    (*jvmti)->Deallocate(jvmti, (unsigned char *)stack);
    return matched;
}

static int check_jvmti_interrupt_state(jvmtiEnv *jvmti, JNIEnv *env, jthread thread)
{
    jclass thread_class = (*env)->FindClass(env, "java/lang/Thread");
    jmethodID interrupt, interrupted;

    if (!thread_class)
        return 0;
    interrupt = (*env)->GetMethodID(env, thread_class, "interrupt", "()V");
    interrupted = (*env)->GetStaticMethodID(env, thread_class, "interrupted", "()Z");
    if (!interrupt || !interrupted || !has_jvmti_interrupt_state(jvmti, thread, 0))
        return 0;
    (*env)->CallVoidMethod(env, thread, interrupt);
    if ((*env)->ExceptionCheck(env) || !has_jvmti_interrupt_state(jvmti, thread, 1))
        return 0;
    return (*env)->CallStaticBooleanMethod(env, thread_class, interrupted) == JNI_TRUE &&
           !(*env)->ExceptionCheck(env) && has_jvmti_interrupt_state(jvmti, thread, 0);
}

static JavaVM *vm;
static int concurrent_mode;

static void run_concurrent(JNIEnv *env)
{
    struct concurrent_run run;
    struct worker workers[worker_count];
    HANDLE handles[worker_count];
    int index;

    memset(&run, 0, sizeof(run));
    for (index = 0; index < attach_cycles; ++index) {
        run.starting[index].reached = CreateEventA(NULL, TRUE, FALSE, NULL);
        run.attached[index].reached = CreateEventA(NULL, TRUE, FALSE, NULL);
        if (!run.starting[index].reached || !run.attached[index].reached)
            (*env)->FatalError(env, "Concurrent JNI probe could not create a rendezvous");
    }
    for (index = 0; index < worker_count; ++index) {
        workers[index].vm = vm;
        workers[index].passed = 0;
        workers[index].concurrent = &run;
        handles[index] = CreateThread(NULL, 256 * 1024, run_worker, &workers[index], 0, NULL);
        if (!handles[index])
            (*env)->FatalError(env, "Concurrent JNI probe could not create a worker");
    }
    for (index = 0; index < worker_count; ++index) {
        const DWORD result = WaitForSingleObject(handles[index], 15000);
        if (result != WAIT_OBJECT_0) {
            fprintf(stderr, "Joining JNI worker %d returned %lu (completed=%d)\n",
                    index, (unsigned long)result, workers[index].passed != 0);
            (*env)->FatalError(env, "Concurrent JNI probe could not join its workers");
        }
        CloseHandle(handles[index]);
        if (!workers[index].passed)
            (*env)->FatalError(env, "Concurrent JNI worker failed");
    }
    for (index = 0; index < attach_cycles; ++index) {
        CloseHandle(run.starting[index].reached);
        CloseHandle(run.attached[index].reached);
    }
    puts("PASS concurrent external-thread JNI attach and detach");
}

static void JNICALL run_probe(jvmtiEnv *jvmti, JNIEnv *env, jthread thread)
{
    int index;

    if (!check_jvmti_interrupt_state(jvmti, env, thread))
        (*env)->FatalError(env, "JVMTI interrupt-state probe failed");
    puts("PASS JVMTI interrupt state");

    if (concurrent_mode) run_concurrent(env);
    for (index = 0; !concurrent_mode && index < worker_count; ++index) {
        struct worker worker = {vm, 0, NULL};
        HANDLE handle = CreateThread(NULL, 256 * 1024, run_worker, &worker, 0, NULL);
        if (!handle)
            (*env)->FatalError(env, "JNI TLS probe could not create a worker");
        if (WaitForSingleObject(handle, 15000) != WAIT_OBJECT_0)
            (*env)->FatalError(env, "JNI TLS probe timed out");
        CloseHandle(handle);
        if (!worker.passed) {
            fprintf(stderr, "Worker %d failed its JNI attach/detach cycle\n", index);
            (*env)->FatalError(env, "JNI TLS probe failed");
        }
    }
    if (!check_java_call(env, 42))
        (*env)->FatalError(env, "JNI TLS probe failed on the launch thread");
    puts("PASS external-thread JNI attach and detach");
    fflush(stdout);
}

JNIEXPORT jint JNICALL Agent_OnLoad(JavaVM *java_vm, char *options, void *reserved)
{
    jvmtiEnv *jvmti = NULL;
    jvmtiEventCallbacks callbacks;

    (void)reserved;
    concurrent_mode = options != NULL && strcmp(options, "concurrent") == 0;
    vm = java_vm;
    if ((*vm)->GetEnv(vm, (void **)&jvmti, JVMTI_VERSION_1_0) != JNI_OK)
        return JNI_ERR;
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.VMInit = run_probe;
    if ((*jvmti)->SetEventCallbacks(jvmti, &callbacks, sizeof(callbacks)) != JVMTI_ERROR_NONE ||
        (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_ENABLE, JVMTI_EVENT_VM_INIT, NULL)
            != JVMTI_ERROR_NONE)
        return JNI_ERR;
    return JNI_OK;
}
