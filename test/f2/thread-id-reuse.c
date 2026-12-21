#define INCL_DOSERRORS
#define INCL_DOSPROCESS
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>

static HEV gate;

static void require(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL %s\n", message);
        exit(EXIT_FAILURE);
    }
}

static void APIENTRY worker(ULONG wait)
{
    if (wait)
        require(DosWaitEventSem(gate, 5000) == NO_ERROR, "replacement release");
}

int main(void)
{
    TID first, replacement;
    APIRET rc;
    unsigned attempt;

    require(DosCreateEventSem(NULL, &gate, 0, FALSE) == NO_ERROR, "create release gate");
    require(DosCreateThread(&first, worker, 0, CREATE_SUSPENDED, 65536) == NO_ERROR, "create original");
    require(DosResumeThread(first) == NO_ERROR, "resume original");
    {
        TID original = first;
        rc = DosWaitThread(&original, DCWW_WAIT);
        require(rc == NO_ERROR || rc == ERROR_INVALID_THREADID, "join original");
    }
    for (attempt = 1; attempt <= 32; ++attempt) {
        TID stale = first;
        int reused;
        require(DosCreateThread(&replacement, worker, 1, CREATE_READY, 65536) == NO_ERROR, "create replacement");
        reused = replacement == first;
        rc = DosWaitThread(&stale, DCWW_NOWAIT);
        printf("original=%lu replacement=%lu stale-poll=%lu attempt=%u\n",
               (unsigned long)first, (unsigned long)replacement, (unsigned long)rc, attempt);
        require(rc == (reused ? ERROR_THREAD_NOT_TERMINATED : ERROR_INVALID_THREADID),
                "stale lookup follows the live numeric TID");
        require(DosPostEventSem(gate) == NO_ERROR, "release replacement");
        rc = DosWaitThread(&replacement, DCWW_WAIT);
        require(rc == NO_ERROR || rc == ERROR_INVALID_THREADID, "join replacement");
        if (reused)
            break;
        {
            ULONG count;
            require(DosResetEventSem(gate, &count) == NO_ERROR, "reset release gate");
        }
    }
    require(attempt <= 32, "observed TID reuse");
    require(DosCloseEventSem(gate) == NO_ERROR, "close release gate");
    puts("PASS stale TID resolved to a different live thread");
    return 0;
}
