#define INCL_DOSPROCESS
#define INCL_DOSMEMMGR
#define INCL_DOSERRORS
#include <os2.h>
#include <InnoTekLIBC/thread.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>

struct worker {
    PVOID stack;
    unsigned callbacks;
};

static int slot;

static void on_thread_exit(void *value, int index, unsigned flags)
{
    struct worker *worker = value;
    if (index != slot || flags != 0) abort();
    ++worker->callbacks;
}

static void run_worker(void *argument)
{
    struct worker *worker = argument;
    PTIB tib = NULL;
    ULONG flags = 0;
    ULONG size = 4096;
    if (DosGetInfoBlocks(&tib, NULL) != NO_ERROR || tib == NULL ||
        DosQueryMem(tib->tib_pstack, &size, &flags) != NO_ERROR ||
        !(flags & PAG_COMMIT) || __libc_TLSSet(slot, worker) != 0)
        abort();
    worker->stack = tib->tib_pstack;
}

int main(void)
{
    unsigned round;
    slot = __libc_TLSAlloc();
    if (slot < 0 || __libc_TLSDestructor(slot, on_thread_exit, 0) != 0)
        return 1;

    /* The process launches only one thread at a time and never reuses the
       returned TID as an identity after starting the next thread. */
    for (round = 0; round != 48; ++round) {
        struct worker worker = { NULL, 0 };
        const int started = _beginthread(run_worker, NULL, 256 * 1024, &worker);
        if (started < 0) return 2;

        TID tid = (TID)started;
        const APIRET wait_rc = DosWaitThread(&tid, DCWW_WAIT);
        if ((wait_rc != NO_ERROR && wait_rc != ERROR_INVALID_THREADID) ||
            worker.callbacks != 1 || worker.stack == NULL)
            return 3;

        ULONG size = 4096;
        ULONG flags = 0;
        const APIRET query_rc = DosQueryMem(worker.stack, &size, &flags);
        if (query_rc != ERROR_INVALID_ADDRESS &&
            (query_rc != NO_ERROR || !(flags & PAG_FREE))) {
            fprintf(stderr, "Stack still mapped round=%u rc=%lu flags=0x%lx\n",
                    round, (unsigned long)query_rc, (unsigned long)flags);
            return 4;
        }
    }
    if (__libc_TLSDestructor(slot, NULL, 0) != 0 || __libc_TLSFree(slot) != 0)
        return 5;
    puts("PASS kLIBC TLS destructor and stack release for 48 workers");
    return 0;
}
