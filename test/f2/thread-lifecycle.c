#define INCL_DOSPROCESS
#define INCL_DOSSEMAPHORES
#define INCL_DOSMODULEMGR
#define INCL_DOSERRORS
#define INCL_DOSEXCEPTIONS
#include <os2wrap2.h>
#include <windows.h>
#include <odinlx.h>
#include <errno.h>
#include <process.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern USHORT WINAPI ODIN_ThreadEnterOdinContext(void *, BOOL);
extern void WINAPI ODIN_ThreadLeaveOdinContext(void *, USHORT);

typedef int (_System *register_observer)(unsigned long);
typedef void (_System *read_observer)(long *, long *);
typedef void (_System *unregister_observer)(void);

enum backend { dos_suspended, klibc_gated, odin_control };
enum scenario { normal, cancel_before_publication, fail_initialization, force_selector };
enum event_index { start, ready, finish, cleaned, exit_gate, event_count };

struct worker {
    os2_HMTX publication;
    os2_HEV events[event_count];
    enum backend backend;
    enum scenario scenario;
    int published;
    int saw_published;
    int payload;
    int context_left;
    int errno_initial;
    int errno_independent;
    int native_tls_zero;
    int stack_contains_frame;
    unsigned entry_sp_mod16;
    uintptr_t stack_bound_a, stack_bound_b, stack_sample;
    os2_TID tid;
    USHORT fs_before, fs_inside, fs_after;
    USHORT fpu_before, fpu_inside, fpu_after;
    unsigned mxcsr_inside;
    USHORT saved_fs;
    HANDLE borrowed;
    HANDLE borrowed_after_leave;
    HANDLE duplicate;
    DWORD packed_id, duplicate_error, exit_code;
    int priority, exit_query, time_query;
};

static os2_PULONG tls_slot;
static read_observer read_notifications;

static USHORT fs_selector(void)
{
    USHORT selector;
    __asm__ volatile ("mov %%fs, %0" : "=r" (selector));
    return selector;
}

static USHORT fpu_control(void)
{
    USHORT control;
    __asm__ volatile ("fnstcw %0" : "=m" (control));
    return control;
}

static unsigned mxcsr(void)
{
    unsigned state;
    __asm__ volatile ("stmxcsr %0" : "=m" (state));
    return state;
}

static void check(os2_APIRET rc, const char *operation)
{
    if (rc != os2_NO_ERROR) {
        fprintf(stderr, "%s rc=%lu\n", operation, (unsigned long)rc);
        fflush(stderr);
        exit(EXIT_FAILURE);
    }
}

static void worker_body(struct worker *w)
{
    os2_EXCEPTIONREGISTRATIONRECORD frame;
    os2_PTIB tib;
    os2_PIB *pib;
    FILETIME created, exited, kernel, user;
    void *allocation;

    memset(&frame, 0, sizeof(frame));
    check(DosWaitEventSem(w->events[start], 5000), "wait start");
    check(DosRequestMutexSem(w->publication, 5000), "acquire publication");
    w->saw_published = w->published;
    check(DosReleaseMutexSem(w->publication), "release publication");
    w->fs_before = fs_selector();
    w->fpu_before = fpu_control();
    check(DosGetInfoBlocks(&tib, &pib), "DosGetInfoBlocks");
    w->tid = tib->tib_ptib2->tib2_ultid;
    w->stack_bound_a = (uintptr_t)tib->tib_pstack;
    w->stack_bound_b = (uintptr_t)tib->tib_pstacklimit;
    w->stack_sample = (uintptr_t)&frame;
    w->stack_contains_frame =
        (w->stack_bound_a <= w->stack_sample && w->stack_sample < w->stack_bound_b) ||
        (w->stack_bound_b <= w->stack_sample && w->stack_sample < w->stack_bound_a);
    w->native_tls_zero = *tls_slot == 0;
    *tls_slot = 0x42;
    w->errno_initial = errno;
    errno = ERANGE;
    allocation = malloc(128);
    w->errno_independent = allocation != NULL && errno == ERANGE;
    free(allocation);

    if (w->saw_published && w->backend != odin_control) {
        w->saved_fs = ODIN_ThreadEnterOdinContext(&frame, w->scenario == force_selector);
    }
    w->fs_inside = fs_selector();
    w->fpu_inside = fpu_control();
    w->mxcsr_inside = mxcsr();

    if (w->saw_published && (w->backend == odin_control || w->saved_fs)) {
        if (w->scenario != fail_initialization) {
            w->borrowed = GetCurrentThread();
            w->packed_id = GetCurrentThreadId();
            if (w->borrowed &&
                !DuplicateHandle(GetCurrentProcess(), w->borrowed, GetCurrentProcess(),
                                 &w->duplicate, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
                w->duplicate_error = GetLastError();
            }
            if (w->duplicate) {
                w->priority = GetThreadPriority(w->duplicate);
                w->exit_query = GetExitCodeThread(w->duplicate, &w->exit_code);
                w->time_query = GetThreadTimes(w->duplicate, &created, &exited, &kernel, &user);
            }
            w->payload = 1;
        }
    }

    check(DosPostEventSem(w->events[ready]), "post ready");
    check(DosWaitEventSem(w->events[finish], 5000), "wait finish");
    *tls_slot = 0;
    if (w->saved_fs) {
        ODIN_ThreadLeaveOdinContext(&frame, w->saved_fs);
        w->context_left = 1;
        w->borrowed_after_leave = GetCurrentThread();
    }
    w->fs_after = fs_selector();
    w->fpu_after = fpu_control();
    check(DosPostEventSem(w->events[cleaned]), "post cleaned");
    check(DosWaitEventSem(w->events[exit_gate], 5000), "wait exit gate");
}

static void _System dos_worker(os2_ULONG arg)
{
    struct worker *worker = (struct worker *)arg;
    worker->entry_sp_mod16 = ((uintptr_t)__builtin_frame_address(0) + sizeof(void *)) & 15;
    worker_body(worker);
}

static void libc_worker(void *arg)
{
    struct worker *worker = (struct worker *)arg;
    worker->entry_sp_mod16 = ((uintptr_t)__builtin_frame_address(0) + sizeof(void *)) & 15;
    worker_body(worker);
}

static DWORD WINAPI win_worker(LPVOID arg)
{
    struct worker *worker = (struct worker *)arg;
    worker->entry_sp_mod16 = ((uintptr_t)__builtin_frame_address(0) + sizeof(void *)) & 15;
    worker_body(worker);
    return 0;
}

static os2_APIRET poll_thread(os2_TID tid)
{
    return DosWaitThread(&tid, DCWW_NOWAIT);
}

static int run_case(enum backend backend, enum scenario scenario)
{
    static const char *names[] = {"DosCreateThread", "_beginthread", "Odin CreateThread"};
    static const char *scenarios[] = {"normal", "cancel-before-publication",
                                      "fail-after-publication", "forced-win32-fs"};
    struct worker worker;
    os2_TID tid = 0;
    HANDLE created = NULL;
    DWORD packed_id = 0;
    long attach_before, detach_before, attach_during, detach_during;
    long attach_cleaned, detach_cleaned, attach_final, detach_final;
    os2_APIRET at_logical, after_cleanup, joined;
    DWORD handle_live = WAIT_FAILED, handle_ended = WAIT_FAILED;
    DWORD exit_code_after_join = 0;
    CONTEXT context;
    int context_ok = 0, exit_query_after_join = 0;
    int index, parent_errno, passed;
    memset(&worker, 0, sizeof(worker));
    worker.backend = backend;
    worker.scenario = scenario;
    read_notifications(&attach_before, &detach_before);
    printf("CASE %s %s\n", names[backend], scenarios[scenario]);
    fflush(stdout);
    for (index = 0; index < event_count; ++index)
        check(DosCreateEventSem(NULL, &worker.events[index], 0, FALSE), "create event");
    check(DosCreateMutexSem(NULL, &worker.publication, 0, TRUE), "create publication");
    if (backend == dos_suspended) {
        check(DosCreateThread(&tid, dos_worker, (os2_ULONG)&worker,
                              os2_CREATE_SUSPENDED, 256 * 1024), "DosCreateThread");
    } else if (backend == klibc_gated) {
        int native_tid = _beginthread(libc_worker, NULL, 256 * 1024, &worker);
        if (native_tid == -1)
            exit(EXIT_FAILURE);
        tid = (os2_TID)native_tid;
    } else {
        created = CreateThread(NULL, 256 * 1024, win_worker, &worker,
                               CREATE_SUSPENDED | 0x10000, &packed_id);
        if (!created)
            exit(EXIT_FAILURE);
    }
    if (DosWaitEventSem(worker.events[ready], 30) != os2_ERROR_TIMEOUT)
        exit(EXIT_FAILURE);
    worker.published = scenario != cancel_before_publication;
    check(DosReleaseMutexSem(worker.publication), "publish worker");
    errno = EDOM;
    check(DosPostEventSem(worker.events[start]), "post start");
    if (backend == dos_suspended)
        check(DosResumeThread(tid), "DosResumeThread");
    if (backend == odin_control && ResumeThread(created) != 1)
        exit(EXIT_FAILURE);
    check(DosWaitEventSem(worker.events[ready], 5000), "wait ready");
    parent_errno = errno;
    read_notifications(&attach_during, &detach_during);
    if (worker.duplicate) {
        handle_live = WaitForSingleObject(worker.duplicate, 0);
        memset(&context, 0, sizeof(context));
        context.ContextFlags = CONTEXT_CONTROL;
        context_ok = GetThreadContext(worker.duplicate, &context);
    }
    at_logical = poll_thread(worker.tid);
    check(DosPostEventSem(worker.events[finish]), "post finish");
    check(DosWaitEventSem(worker.events[cleaned], 5000), "wait cleaned");
    read_notifications(&attach_cleaned, &detach_cleaned);
    after_cleanup = poll_thread(worker.tid);
    check(DosPostEventSem(worker.events[exit_gate]), "post exit gate");
    if (created && WaitForSingleObject(created, 5000) != WAIT_OBJECT_0)
        exit(EXIT_FAILURE);
    tid = worker.tid;
    joined = DosWaitThread(&tid, DCWW_WAIT);
    if (worker.duplicate) {
        handle_ended = WaitForSingleObject(worker.duplicate, 100);
        exit_query_after_join = GetExitCodeThread(worker.duplicate, &exit_code_after_join);
    }
    read_notifications(&attach_final, &detach_final);

    printf("  tid=%lu packed=%lx creator-packed=%lx stack=%d errno-initial=%d errno-worker=%d errno-parent=%d tls-zero=%d tls-parent=%lx\n",
           (unsigned long)worker.tid, worker.packed_id, packed_id,
           worker.stack_contains_frame, worker.errno_initial, worker.errno_independent,
           parent_errno == EDOM, (int)worker.native_tls_zero, (unsigned long)*tls_slot);
    printf("  tib-bounds=%lx/%lx stack-sample=%lx entry-sp-mod16=%u\n",
           (unsigned long)worker.stack_bound_a, (unsigned long)worker.stack_bound_b,
           (unsigned long)worker.stack_sample, worker.entry_sp_mod16);
    printf("  fs=%x/%x/%x saved=%x fpu=%x/%x/%x mxcsr=%x\n",
           worker.fs_before, worker.fs_inside, worker.fs_after, worker.saved_fs,
           worker.fpu_before, worker.fpu_inside, worker.fpu_after, worker.mxcsr_inside);
    printf("  published=%d ran=%d bridge-left=%d os-live=%lu os-after-cleanup=%lu os-join=%lu\n",
           worker.saw_published, worker.payload, worker.context_left,
           (unsigned long)at_logical, (unsigned long)after_cleanup, (unsigned long)joined);
    printf("  borrowed=%lx after-leave=%lx duplicate=%lx duplicate-error=%lu priority=%d times-ok=%d exit-query=%d exit-code=%lu wait-live=%lu wait-ended=%lu\n",
           (unsigned long)worker.borrowed, (unsigned long)worker.borrowed_after_leave,
           (unsigned long)worker.duplicate,
           (unsigned long)worker.duplicate_error, worker.priority,
           worker.time_query, worker.exit_query, worker.exit_code, handle_live, handle_ended);
    printf("  get-context=%d exit-query-after-join=%d exit-code-after-join=%lu\n",
           context_ok, exit_query_after_join, exit_code_after_join);
    printf("  notifications at-ready=%ld/%ld after-cleanup=%ld/%ld after-exit=%ld/%ld\n",
           attach_during - attach_before, detach_during - detach_before,
           attach_cleaned - attach_before, detach_cleaned - detach_before,
           attach_final - attach_before, detach_final - detach_before);

    passed = worker.saw_published == (scenario != cancel_before_publication) &&
             !((scenario == cancel_before_publication || scenario == fail_initialization) && worker.payload) &&
             worker.fs_before == worker.fs_after && worker.native_tls_zero &&
             *tls_slot == 0x31 && at_logical == os2_ERROR_THREAD_NOT_TERMINATED &&
             after_cleanup == os2_ERROR_THREAD_NOT_TERMINATED &&
             (joined == os2_NO_ERROR || joined == os2_ERROR_INVALID_THREADID);
    if (backend == odin_control)
        passed = passed && worker.payload && attach_during - attach_before == 1 &&
                 detach_final - detach_before == 1;
    if (worker.duplicate)
        printf("  close-duplicate=%d\n", (int)CloseHandle(worker.duplicate));
    if (created)
        printf("  close-created=%d\n", (int)CloseHandle(created));
    check(DosCloseMutexSem(worker.publication), "close publication");
    for (index = event_count - 1; index >= 0; --index) {
        check(DosCloseEventSem(worker.events[index]), "close event");
    }
    printf("  %s publication and cleanup checkpoints\n", passed ? "PASS" : "FAIL");
    fflush(stdout);
    return passed;
}

static void print_module(const char *name)
{
    os2_HMODULE module;
    char path[os2_CCHMAXPATH];
    os2_APIRET rc = DosQueryModuleHandle(name, &module);
    if (rc == os2_NO_ERROR)
        rc = DosQueryModuleName(module, sizeof(path), path);
    if (rc == os2_NO_ERROR)
        printf("runtime %s=%s\n", name, path);
    else
        printf("runtime lookup %s rc=%lu\n", name, (unsigned long)rc);
}

static void print_api_module(const char *label, uintptr_t address)
{
    os2_HMODULE module;
    os2_ULONG object, offset;
    char path[os2_CCHMAXPATH];
    os2_APIRET rc = DosQueryModFromEIP(&module, &object, sizeof(path), path, &offset, address);
    if (rc == os2_NO_ERROR)
        rc = DosQueryModuleName(module, sizeof(path), path);
    if (rc == os2_NO_ERROR)
        printf("module for %s=%s\n", label, path);
    else
        printf("module query for %s rc=%lu\n", label, (unsigned long)rc);
}

static int WINAPI run_matrix(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show)
{
    os2_HMODULE module;
    os2_PFN entry;
    char failure[os2_CCHMAXPATH] = "";
    unregister_observer unregister;
    int passed = 1;
    int backend;
    (void)instance;
    (void)previous;
    (void)args;
    (void)show;

    print_module("KERNEL32.DLL");
    print_module("LIBC063.DLL");
    print_module("LIBC066.DLL");
    print_api_module("GetCurrentThread", (uintptr_t)&GetCurrentThread);
    print_api_module("_beginthread", (uintptr_t)&_beginthread);
    check(DosLoadModule(failure, sizeof(failure), "THROBSE.DLL", &module), "load observer");
    check(DosQueryProcAddr(module, 0, "ObserverRegister", &entry), "find observer register");
    if (!((register_observer)entry)(module))
        return EXIT_FAILURE;
    check(DosQueryProcAddr(module, 0, "ObserverRead", &entry), "find observer read");
    read_notifications = (read_observer)entry;
    check(DosQueryProcAddr(module, 0, "ObserverUnregister", &entry), "find observer unregister");
    unregister = (unregister_observer)entry;

    check(DosAllocThreadLocalMemory(1, &tls_slot), "allocate native TLS");
    *tls_slot = 0x31;
    passed &= run_case(odin_control, normal);
    for (backend = dos_suspended; backend <= klibc_gated; ++backend) {
        passed &= run_case(backend, normal);
        passed &= run_case(backend, cancel_before_publication);
        passed &= run_case(backend, fail_initialization);
        passed &= run_case(backend, force_selector);
    }
    check(DosFreeThreadLocalMemory(tls_slot), "free native TLS");
    unregister();
    check(DosFreeModule(module), "free observer");
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}

int main(void)
{
    return RegisterLxExe((WINMAIN)run_matrix, NULL);
}
