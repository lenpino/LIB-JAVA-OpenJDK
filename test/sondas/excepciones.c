#define INCL_DOSEXCEPTIONS
#define INCL_DOSERRORS
#define INCL_DOSMEMMGR
#define INCL_DOSMISC
#define INCL_DOSMODULEMGR
#define INCL_DOSPROCESS
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TEST_EXCEPTION (XCPT_CUSTOMER_CODE | 1UL)
#define WAIT_LIMIT_MS 5000UL
#define STACK_BYTES (64UL * 1024UL)

static volatile ULONG trail;
static volatile ULONG worker_result = 1;
static void *volatile guard_address;
static volatile ULONG guard_hits;
static volatile ULONG stack_result = 1;
static HEV worker_done;

static int checked(const char *step, APIRET rc)
{
    printf("%s rc=%lu\n", step, (unsigned long)rc);
    return rc == NO_ERROR;
}

static ULONG raise_test(void)
{
    EXCEPTIONREPORTRECORD report = {.ExceptionNum = TEST_EXCEPTION};
    return DosRaiseException(&report);
}

static ULONG APIENTRY outer_handler(PEXCEPTIONREPORTRECORD report,
                                    PEXCEPTIONREGISTRATIONRECORD registration,
                                    PCONTEXTRECORD context, PVOID dispatcher)
{
    (void)registration;
    (void)context;
    (void)dispatcher;
    if (report->ExceptionNum != TEST_EXCEPTION)
        return XCPT_CONTINUE_SEARCH;
    trail = 10 * trail + 1;
    return XCPT_CONTINUE_EXECUTION;
}

static ULONG APIENTRY inner_handler(PEXCEPTIONREPORTRECORD report,
                                    PEXCEPTIONREGISTRATIONRECORD registration,
                                    PCONTEXTRECORD context, PVOID dispatcher)
{
    (void)registration;
    (void)context;
    (void)dispatcher;
    if (report->ExceptionNum == TEST_EXCEPTION)
        trail = 10 * trail + 2;
    return XCPT_CONTINUE_SEARCH;
}

/* Keep the inner registration in a separate, deeper stack frame. */
static int __attribute__((noinline)) raise_nested(void)
{
    EXCEPTIONREGISTRATIONRECORD inner = {NULL, inner_handler};
    int raised;

    if (!checked("register-inner", DosSetExceptionHandler(&inner)))
        return 0;
    raised = checked("raise-nested", raise_test());
    return checked("unregister-inner", DosUnsetExceptionHandler(&inner)) && raised;
}

static int chain_test(void)
{
    EXCEPTIONREGISTRATIONRECORD outer = {NULL, outer_handler};
    ULONG nested;
    int passed;

    if (!checked("register-outer", DosSetExceptionHandler(&outer)))
        return 1;
    trail = 0;
    passed = raise_nested();
    nested = trail;
    trail = 0;
    if (!checked("raise-after-unregister", raise_test()))
        passed = 0;
    printf("chain nested=%lu after-removal=%lu\n",
           (unsigned long)nested, (unsigned long)trail);
    return !(checked("unregister-outer", DosUnsetExceptionHandler(&outer)) &&
             passed && nested == 21 && trail == 1);
}

static ULONG APIENTRY worker_handler(PEXCEPTIONREPORTRECORD report,
                                     PEXCEPTIONREGISTRATIONRECORD registration,
                                     PCONTEXTRECORD context, PVOID dispatcher)
{
    (void)registration;
    (void)context;
    (void)dispatcher;
    if (report->ExceptionNum != TEST_EXCEPTION)
        return XCPT_CONTINUE_SEARCH;
    trail = 10 * trail + 3;
    return XCPT_CONTINUE_EXECUTION;
}

static VOID APIENTRY raise_worker(ULONG argument)
{
    EXCEPTIONREGISTRATIONRECORD local = {NULL, worker_handler};
    PTIB tib;
    PPIB pib;
    PVOID initial;
    APIRET rc;

    rc = DosGetInfoBlocks(&tib, &pib);
    if (rc != NO_ERROR || tib->tib_pexchain == (PVOID)(uintptr_t)argument) {
        worker_result = 1;
        DosPostEventSem(worker_done);
        return;
    }
    initial = tib->tib_pexchain;
    rc = DosSetExceptionHandler(&local);
    if (rc == NO_ERROR) {
        rc = tib->tib_pexchain == &local ? raise_test() : 1;
        if (DosUnsetExceptionHandler(&local) != NO_ERROR || tib->tib_pexchain != initial)
            rc = 1;
    }
    worker_result = rc;
    DosPostEventSem(worker_done);
}

static APIRET milliseconds(ULONG *value)
{
    return DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, value, sizeof(*value));
}

static int wait_thread(TID thread)
{
    ULONG start;
    ULONG now;
    APIRET rc;

    if (milliseconds(&start) != NO_ERROR)
        return 0;
    do {
        rc = DosWaitThread(&thread, DCWW_NOWAIT);
        if (rc == ERROR_INVALID_THREADID) {
            puts("wait-thread rc=309 after completion event");
            return 1;
        }
        if (rc != ERROR_THREAD_NOT_TERMINATED)
            return checked("wait-thread", rc);
        if (DosSleep(10) != NO_ERROR || milliseconds(&now) != NO_ERROR)
            return 0;
    } while (now - start < WAIT_LIMIT_MS);
    puts("wait-thread timeout");
    return 0;
}

static int run_worker(PFNTHREAD entry, ULONG argument)
{
    TID worker;
    int passed;

    if (!checked("create-completion", DosCreateEventSem(NULL, &worker_done, 0, FALSE)))
        return 0;
    passed = checked("create-worker", DosCreateThread(&worker, entry, argument,
                                                       CREATE_READY | STACK_SPARSE, STACK_BYTES)) &&
             checked("wait-completion", DosWaitEventSem(worker_done, WAIT_LIMIT_MS)) &&
             wait_thread(worker);
    return checked("close-completion", DosCloseEventSem(worker_done)) && passed;
}

static int thread_test(void)
{
    EXCEPTIONREGISTRATIONRECORD outer = {NULL, outer_handler};
    ULONG worker_trail;
    int passed = 0;

    if (!checked("register-main", DosSetExceptionHandler(&outer)))
        return 1;
    trail = 0;
    if (run_worker(raise_worker, (ULONG)(uintptr_t)&outer)) {
        worker_trail = trail;
        trail = 0;
        passed = checked("raise-main", raise_test()) &&
                 worker_result == NO_ERROR && worker_trail == 3 && trail == 1;
        printf("thread worker-rc=%lu worker=%lu main=%lu\n",
               (unsigned long)worker_result, (unsigned long)worker_trail,
               (unsigned long)trail);
    }
    return !(checked("unregister-main", DosUnsetExceptionHandler(&outer)) && passed);
}

static ULONG APIENTRY guard_handler(PEXCEPTIONREPORTRECORD report,
                                    PEXCEPTIONREGISTRATIONRECORD registration,
                                    PCONTEXTRECORD context, PVOID dispatcher)
{
    (void)registration;
    (void)context;
    (void)dispatcher;
    if (guard_hits != 0 || report->ExceptionNum != XCPT_GUARD_PAGE_VIOLATION ||
        report->cParameters < 2 || report->ExceptionInfo[0] != XCPT_WRITE_ACCESS ||
        report->ExceptionInfo[1] != (uintptr_t)guard_address)
        return XCPT_CONTINUE_SEARCH;
    guard_hits = 1;
    return XCPT_CONTINUE_EXECUTION;
}

static int guard_test(void)
{
    EXCEPTIONREGISTRATIONRECORD registration = {NULL, guard_handler};
    const ULONG access = PAG_READ | PAG_WRITE;
    PVOID object = NULL;
    ULONG page;
    unsigned iteration;
    int passed = 1;

    if (!checked("page-size", DosQuerySysInfo(QSV_PAGE_SIZE, QSV_PAGE_SIZE, &page, sizeof(page))) ||
        !checked("guard-allocate", DosAllocMem(&object, page, PAG_COMMIT | access)))
        return 1;
    if (!checked("register-guard", DosSetExceptionHandler(&registration))) {
        checked("guard-free", DosFreeMem(object));
        return 1;
    }
    guard_address = object;
    for (iteration = 1; iteration <= 2; ++iteration) {
        ULONG flags = 0;
        ULONG span = page;
        volatile unsigned char *byte = object;
        guard_hits = 0;
        if (!checked("guard-arm", DosSetMem(object, page, access | PAG_GUARD))) {
            passed = 0;
            break;
        }
        *byte = (unsigned char)iteration;
        if (!checked("guard-query", DosQueryMem(object, &span, &flags))) {
            passed = 0;
            break;
        }
        printf("guard iteration=%u hits=%lu flags=%#lx value=%u\n",
               iteration, (unsigned long)guard_hits, (unsigned long)flags, (unsigned)*byte);
        if (guard_hits != 1 || (flags & PAG_GUARD) || *byte != iteration) {
            passed = 0;
            break;
        }
    }
    if (!checked("unregister-guard", DosUnsetExceptionHandler(&registration)))
        return 1;
    return !(checked("guard-free", DosFreeMem(object)) && passed);
}

static int unhandled_child(void)
{
    PVOID object = NULL;
    ULONG page;

    if (!checked("page-size", DosQuerySysInfo(QSV_PAGE_SIZE, QSV_PAGE_SIZE, &page, sizeof(page))) ||
        !checked("unhandled-allocate", DosAllocMem(&object, page, PAG_COMMIT | PAG_READ)))
        return 1;
    puts("trigger unhandled write");
    fflush(stdout);
    *(volatile unsigned char *)object = 0x7e;
    return 1;
}

static unsigned __attribute__((noinline)) use_stack(unsigned depth)
{
    volatile unsigned char space[4096];
    unsigned below = 0;
    space[0] = (unsigned char)depth;
    if (depth != 0)
        below = use_stack(depth - 1);
    return below + space[0];
}

static VOID APIENTRY grow_stack(ULONG depth)
{
    stack_result = use_stack(depth);
    DosPostEventSem(worker_done);
}

static int stack_child(int control)
{
    ULONG depth = control ? 3 : 32;

    printf("trigger stack depth=%lu stack-bytes=%lu\n",
           (unsigned long)depth, (unsigned long)STACK_BYTES);
    fflush(stdout);
    if (!run_worker(grow_stack, depth))
        return 1;
    printf("stack returned sum=%lu\n", (unsigned long)stack_result);
    return control && stack_result == 6 ? 0 : 1;
}

static APIRET collect_child(PID child, RESULTCODES *result, PID *observed)
{
    ULONG start;
    ULONG now;
    APIRET rc = milliseconds(&start);

    if (rc != NO_ERROR)
        return rc;
    do {
        rc = DosWaitChild(DCWA_PROCESS, DCWW_NOWAIT, result, observed, child);
        if (rc != ERROR_CHILD_NOT_COMPLETE)
            return rc;
        rc = DosSleep(10);
        if (rc != NO_ERROR)
            return rc;
        rc = milliseconds(&now);
        if (rc != NO_ERROR)
            return rc;
    } while (now - start < WAIT_LIMIT_MS);
    return ERROR_CHILD_NOT_COMPLETE;
}

static int run_child(const char *scenario, ULONG expected_termination, ULONG expected_result)
{
    PTIB tib;
    PPIB pib;
    char path[CCHMAXPATH];
    char arguments[CCHMAXPATH + 32];
    char error[CCHMAXPATH];
    RESULTCODES result;
    PID child;
    PID observed = 0;
    APIRET rc;
    size_t length;

    if (!checked("parent-info", DosGetInfoBlocks(&tib, &pib)) ||
        !checked("parent-module", DosQueryModuleName(pib->pib_hmte, sizeof(path), path)))
        return 1;
    length = strlen(path) + 1;
    memcpy(arguments, path, length);
    memcpy(arguments + length, scenario, strlen(scenario) + 1);
    arguments[length + strlen(scenario) + 1] = '\0';
    fflush(stdout);
    rc = DosExecPgm(error, sizeof(error), EXEC_ASYNCRESULT,
                    (PCSZ)arguments, NULL, &result, (PCSZ)path);
    if (!checked("exec-child", rc))
        return 1;
    child = result.codeTerminate;
    rc = collect_child(child, &result, &observed);
    if (rc != NO_ERROR) {
        printf("collect-child rc=%lu\n", (unsigned long)rc);
        checked("kill-child", DosKillProcess(DKP_PROCESS, child));
        checked("reap-child", collect_child(child, &result, &observed));
        return 1;
    }
    printf("child scenario=%s pid=%lu observed=%lu termination=%lu result=%lu\n",
           scenario, (unsigned long)child, (unsigned long)observed,
           (unsigned long)result.codeTerminate, (unsigned long)result.codeResult);
    return observed != child || result.codeTerminate != expected_termination ||
           result.codeResult != expected_result;
}

int main(int argc, char **argv)
{
    int result;
    const char *scenario;

    if (argc != 2)
        return 2;
    scenario = argv[1];
    if (!checked("disable-process-popups", DosError(FERR_DISABLEHARDERR | FERR_DISABLEEXCEPTION)))
        return 1;
    if (strcmp(scenario, "chain") == 0)
        result = chain_test();
    else if (strcmp(scenario, "thread") == 0)
        result = thread_test();
    else if (strcmp(scenario, "guard") == 0)
        result = guard_test();
    else if (strcmp(scenario, "unhandled") == 0)
        /* The F0 runtime reports SIGSEGV and exits with 127. */
        result = run_child("unhandled-child", TC_EXIT, 127);
    else if (strcmp(scenario, "stack-control") == 0)
        result = run_child("stack-control-child", TC_EXIT, 0);
    else if (strcmp(scenario, "stack") == 0)
        /* ArcaOS 14.103 returned this result for the bounded stack fixture. */
        result = run_child("stack-child", TC_EXCEPTION, 5);
    else if (strcmp(scenario, "unhandled-child") == 0)
        return unhandled_child();
    else if (strcmp(scenario, "stack-control-child") == 0)
        return stack_child(1);
    else if (strcmp(scenario, "stack-child") == 0)
        return stack_child(0);
    else
        return 2;
    printf("%s F1-EXC %s\n", result ? "FAIL" : "PASS", scenario);
    return result;
}
