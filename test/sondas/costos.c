#define INCL_DOSMEMMGR
#define INCL_DOSMISC
#define INCL_DOSPROCESS
#define INCL_DOSPROFILE
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void check(const char *operation, APIRET rc)
{
    if (rc != 0) {
        fprintf(stderr, "%s failed: rc=%lu\n", operation, (unsigned long)rc);
        exit(EXIT_FAILURE);
    }
}

static ULONG sysinfo(ULONG index)
{
    ULONG value;
    check("DosQuerySysInfo", DosQuerySysInfo(index, index, &value, sizeof(value)));
    return value;
}

static uint64_t ticks(void)
{
    QWORD value;
    check("DosTmrQueryTime", DosTmrQueryTime(&value));
    return ((uint64_t)value.ulHi << 32) | value.ulLo;
}

static void report(const char *name, unsigned sample, unsigned count,
                   uint64_t start)
{
    uint64_t end = ticks();

    if (end <= start) {
        fprintf(stderr, "%s: timer did not advance\n", name);
        exit(EXIT_FAILURE);
    }
    printf("cost case=%s sample=%u count=%u ticks=%llu\n", name, sample,
           count, (unsigned long long)(end - start));
}

int main(void)
{
    enum { TLS_PAIRS = 5000000, READY_WAITS = 200000, PROTECTION_PAIRS = 20000 };
    PULONG slot;
    volatile ULONG *tls;
    PVOID page;
    HEV event;
    ULONG frequency;
    ULONG page_size = sysinfo(QSV_PAGE_SIZE);
    unsigned sample, i;
    ULONG sum;
    uint64_t start;

    check("DosTmrQueryFreq", DosTmrQueryFreq(&frequency));
    if (frequency == 0)
        return EXIT_FAILURE;
    printf("environment cpu=%lu ram_bytes=%lu address_limit_mb=%lu timer_hz=%lu\n",
           (unsigned long)sysinfo(QSV_NUMPROCESSORS),
           (unsigned long)sysinfo(QSV_TOTPHYSMEM),
           (unsigned long)sysinfo(QSV_VIRTUALADDRESSLIMIT),
           (unsigned long)frequency);
    check("DosAllocThreadLocalMemory", DosAllocThreadLocalMemory(1, &slot));
    tls = slot;
    check("DosCreateEventSem", DosCreateEventSem(NULL, &event, 0, TRUE));
    check("DosAllocMem", DosAllocMem(&page, page_size,
                                    PAG_COMMIT | PAG_READ | PAG_WRITE));

    for (sample = 0; sample <= 10; ++sample) {
        sum = 0;
        start = ticks();
        for (i = 0; i < TLS_PAIRS; ++i) {
            *tls = i;
            sum += *tls;
        }
        report("tls-write-read", sample, TLS_PAIRS, start);
        if (sum != (ULONG)((uint64_t)TLS_PAIRS * (TLS_PAIRS - 1) / 2))
            return EXIT_FAILURE;

        start = ticks();
        for (i = 0; i < READY_WAITS; ++i)
            check("DosWaitEventSem", DosWaitEventSem(event, 0));
        report("event-ready-wait", sample, READY_WAITS, start);

        start = ticks();
        for (i = 0; i < PROTECTION_PAIRS; ++i) {
            check("DosSetMem R", DosSetMem(page, page_size, PAG_READ));
            check("DosSetMem RW", DosSetMem(page, page_size, PAG_READ | PAG_WRITE));
        }
        report("protect-r-rw", sample, PROTECTION_PAIRS, start);
    }

    check("DosFreeMem", DosFreeMem(page));
    check("DosCloseEventSem", DosCloseEventSem(event));
    check("DosFreeThreadLocalMemory", DosFreeThreadLocalMemory(slot));
    return EXIT_SUCCESS;
}
