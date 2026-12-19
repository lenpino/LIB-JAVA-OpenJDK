#define INCL_DOSERRORS
#define INCL_DOSMISC
#define INCL_DOSMODULEMGR
#define INCL_DOSPROCESS
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "modulos-f1.h"

#define WAIT_MS 3000UL

typedef uint32_t (APIENTRY *StateFn)(void);
typedef uint32_t (APIENTRY *Args32Fn)(uint32_t, uint32_t);
typedef uint32_t (APIENTRY *Args64Fn)(uint64_t, uint32_t);
typedef uint64_t (APIENTRY *Return64Fn)(void);
typedef ULONG (APIENTRY *ExchangeFn)(PULONG, ULONG);

typedef struct {
    HEV done;
    PULONG slot;
    ExchangeFn exchange;
    volatile ULONG initial;
    volatile ULONG final;
} TlsProbe;

static const char fixture_name[] = "F1ABIDLL.DLL";

static int check(const char *step, APIRET rc)
{
    printf("%s rc=%lu\n", step, (unsigned long)rc);
    return rc == NO_ERROR;
}

static VOID APIENTRY tls_worker(ULONG argument)
{
    TlsProbe *probe = (TlsProbe *)(uintptr_t)argument;
    probe->initial = probe->exchange(probe->slot, 0xb02);
    probe->final = *probe->slot;
    DosPostEventSem(probe->done);
}

static int reap(TID thread)
{
    ULONG start;
    ULONG now;
    APIRET rc;

    if (DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &start, sizeof(start)) != NO_ERROR)
        return 0;
    do {
        rc = DosWaitThread(&thread, DCWW_NOWAIT);
        if (rc != ERROR_THREAD_NOT_TERMINATED) {
            printf("tls-worker-reap rc=%lu\n", (unsigned long)rc);
            return rc == NO_ERROR || rc == ERROR_INVALID_THREADID;
        }
        if (DosSleep(1) != NO_ERROR ||
            DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &now, sizeof(now)) != NO_ERROR)
            return 0;
    } while (now - start < WAIT_MS);
    puts("tls-worker-reap timeout");
    return 0;
}

static int test_tls(ExchangeFn exchange, PULONG slot)
{
    TlsProbe probe = {0, slot, exchange, 0, 0};
    TID thread;
    ULONG main_initial;
    int passed;

    *slot = 0xa01;
    main_initial = exchange(slot, 0xa02);
    if (!check("tls-create-completion", DosCreateEventSem(NULL, &probe.done, 0, FALSE)))
        return 0;
    if (!check("tls-create-worker", DosCreateThread(&thread, tls_worker,
                                                    (ULONG)(uintptr_t)&probe,
                                                    CREATE_READY | STACK_SPARSE, 65536))) {
        check("tls-close-completion", DosCloseEventSem(probe.done));
        return 0;
    }
    if (!check("tls-wait-completion", DosWaitEventSem(probe.done, WAIT_MS)) || !reap(thread)) {
        /* Terminate this probe while its worker may still hold the DLL entry. */
        fflush(stdout);
        DosExit(EXIT_PROCESS, 1);
    }
    printf("dll-tls main-initial=%#lx main-final=%#lx worker-initial=%#lx worker-final=%#lx\n",
           (unsigned long)main_initial, (unsigned long)*slot,
           (unsigned long)probe.initial, (unsigned long)probe.final);
    passed = main_initial == 0xa01 && *slot == 0xa02 &&
             probe.initial == 0 && probe.final == 0xb02;
    return check("tls-close-completion", DosCloseEventSem(probe.done)) && passed;
}

static PFN resolve(HMODULE module, const char *name)
{
    PFN address = NULL;
    return check(name, DosQueryProcAddr(module, 0, (PCSZ)name, &address)) ? address : NULL;
}

static int test_exports(HMODULE module, PULONG slot)
{
    StateFn state = (StateFn)resolve(module, "AbiState");
    Args32Fn args32 = (Args32Fn)resolve(module, "AbiArgs32");
    Args64Fn args64 = (Args64Fn)resolve(module, "AbiArgs64");
    Return64Fn return64 = (Return64Fn)resolve(module, "AbiReturn64");
    ExchangeFn exchange = (ExchangeFn)resolve(module, "AbiExchangeTls");
    uint32_t init;
    uint32_t next;
    uint32_t narrow;
    uint32_t wide;
    uint64_t returned;
    PFN absent = NULL;
    APIRET rc;

    if (!state || !args32 || !args64 || !return64 || !exchange)
        return 0;
    rc = DosQueryProcAddr(module, 0, (PCSZ)"AbiMissing", &absent);
    printf("missing-export rc=%lu\n", (unsigned long)rc);
    if (rc != ERROR_INVALID_NAME && rc != ERROR_PROC_NOT_FOUND)
        return 0;
    init = state();
    next = state();
    narrow = args32(UINT32_C(0xfedc0123), UINT32_C(0x12345678));
    wide = args64(UINT64_C(0x1234567889abcdef), UINT32_C(0x55aa55aa));
    returned = return64();
    printf("abi state=%" PRIx32 ",%" PRIx32 " args32=%" PRIx32
           " args64=%" PRIx32 " return64=%" PRIx64 "\n",
           init, next, narrow, wide, returned);
    return init == UINT32_C(0xa51) && next == UINT32_C(0xa52) &&
           narrow == UINT32_C(0xece8575b) && wide == UINT32_C(0xce35ce3d) &&
           returned == UINT64_C(0xfedcba9876543210) && test_tls(exchange, slot);
}

static int run_cycle(const char *path, PULONG slot)
{
    HMODULE module;
    char fault[CCHMAXPATH];
    char actual[CCHMAXPATH];
    int passed;

    fflush(stdout);
    if (!check("load-fixture", DosLoadModule((PSZ)fault, sizeof(fault), (PCSZ)path, &module)))
        return 0;
    passed = check("query-fixture-path", DosQueryModuleName(module, sizeof(actual), actual)) &&
             strcasecmp(actual, path) == 0 && f1_modules("loaded", fixture_name, 1) &&
             test_exports(module, slot);
    fflush(stdout);
    if (!check("free-fixture", DosFreeModule(module)))
        return 0;
    return f1_modules("unloaded", fixture_name, 0) && passed;
}

int main(void)
{
    PTIB tib;
    PPIB pib;
    HMODULE missing;
    char path[CCHMAXPATH];
    char fault[CCHMAXPATH];
    char *base;
    PULONG slot;
    APIRET rc;
    unsigned cycle;
    int passed = 1;

    if (!check("process-info", DosGetInfoBlocks(&tib, &pib)) ||
        !check("exe-path", DosQueryModuleName(pib->pib_hmte, sizeof(path), path)))
        return 1;
    base = strrchr(path, '\\');
    if (!base || sizeof(path) - (size_t)(base + 1 - path) < sizeof(fixture_name))
        return 1;
    strcpy(base + 1, "F1MISSNG.DLL");
    rc = DosLoadModule((PSZ)fault, sizeof(fault), (PCSZ)path, &missing);
    printf("missing-module rc=%lu\n", (unsigned long)rc);
    if (rc == NO_ERROR) {
        check("free-unexpected-module", DosFreeModule(missing));
        return 1;
    }
    if (rc != ERROR_FILE_NOT_FOUND && rc != ERROR_MOD_NOT_FOUND)
        return 1;
    strcpy(base + 1, fixture_name);
    if (!f1_modules("before", fixture_name, 0) ||
        !check("alloc-tls", DosAllocThreadLocalMemory(1, &slot)))
        return 1;
    for (cycle = 1; cycle <= 2 && passed; ++cycle) {
        printf("cycle=%u\n", cycle);
        passed = run_cycle(path, slot);
    }
    if (!check("free-tls", DosFreeThreadLocalMemory(slot)))
        passed = 0;
    puts(passed ? "PASS F1-ABI F1-TLS-DLL" : "FAIL F1-ABI F1-TLS-DLL");
    return passed ? 0 : 1;
}
