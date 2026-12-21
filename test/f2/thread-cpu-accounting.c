#define INCL_DOSPROCESS
#define INCL_DOSMISC
#define INCL_DOSPROFILE
#define INCL_DOSSEMAPHORES
#define INCL_DOSERRORS
#include <os2emx.h>
#include <stdio.h>
#include <stdlib.h>

static HEV ready, start, held, release;

static void check(APIRET rc, const char *operation)
{
    if (rc != NO_ERROR) {
        fprintf(stderr, "FAIL %s rc=%lu\n", operation, (unsigned long)rc);
        exit(1);
    }
}

static void APIENTRY worker(ULONG busy)
{
    check(DosPostEventSem(ready), "publish worker");
    check(DosWaitEventSem(start, 5000), "await measurement start");
    if (busy) {
        ULONG began, now;
        volatile ULONG work = 1;
        check(DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &began, sizeof(began)), "read start time");
        do {
            unsigned i;
            for (i = 0; i < 16384; ++i)
                work = work * 1664525UL + 1013904223UL;
            check(DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &now, sizeof(now)), "read elapsed time");
        } while (now - began < 1600);
    }
    check(DosPostEventSem(held), "publish measurement end");
    check(DosWaitEventSem(release, 5000), "hold worker identity through final sample");
}

static QSTREC read_thread(PID pid, TID tid)
{
    const ULONG capacity = 64 * 1024;
    QSPTRREC *result = malloc(capacity);
    QSPREC *process;
    unsigned i;
    QSTREC snapshot;
    if (result == NULL) {
        fprintf(stderr, "FAIL allocate process snapshot\n");
        exit(1);
    }
    check(DosQuerySysState(QS_PROCESS, 0, pid, 0, result, capacity), "query process snapshot");
    process = result->pProcRec;
    if (process != NULL && process->RecType == QS_PROCESS && process->pid == pid) {
        for (i = 0; i < process->cTCB; ++i) {
            if (process->pThrdRec[i].tid == tid) {
                snapshot = process->pThrdRec[i];
                free(result);
                return snapshot;
            }
        }
    }
    fprintf(stderr, "FAIL locate live thread %lu\n", (unsigned long)tid);
    exit(1);
}

static unsigned long compare(PID pid, int busy)
{
    TID tid;
    QSTREC before, after;
    APIRET joined;
    check(DosCreateEventSem(NULL, &ready, 0, FALSE), "create ready semaphore");
    check(DosCreateEventSem(NULL, &start, 0, FALSE), "create start semaphore");
    check(DosCreateEventSem(NULL, &held, 0, FALSE), "create measured semaphore");
    check(DosCreateEventSem(NULL, &release, 0, FALSE), "create release semaphore");
    check(DosCreateThread(&tid, worker, busy, 0, 65536), "create measurement thread");
    check(DosWaitEventSem(ready, 5000), "wait for worker");
    before = read_thread(pid, tid);
    check(DosPostEventSem(start), "start worker measurement");
    check(DosWaitEventSem(held, 5000), "wait for measurement worker to block");
    if (!busy) check(DosSleep(1600), "hold idle worker for same interval");
    after = read_thread(pid, tid);
    check(DosPostEventSem(release), "release measurement worker");
    joined = DosWaitThread(&tid, DCWW_WAIT);
    if (joined != ERROR_INVALID_THREADID) check(joined, "join measurement worker");
    check(DosCloseEventSem(release), "close release semaphore");
    check(DosCloseEventSem(held), "close measured semaphore");
    check(DosCloseEventSem(start), "close start semaphore");
    check(DosCloseEventSem(ready), "close ready semaphore");
    printf("CPU mode=%s user=%lu..%lu system=%lu..%lu state=%u..%u\n", busy ? "busy" : "idle",
           (unsigned long)before.usertime, (unsigned long)after.usertime,
           (unsigned long)before.systime, (unsigned long)after.systime, before.state, after.state);
    return (after.usertime - before.usertime) + (after.systime - before.systime);
}

int main(void)
{
    PPIB process;
    unsigned long idle, busy;
    check(DosGetInfoBlocks(NULL, &process), "query current PID");
    idle = compare(process->pib_ulpid, 0);
    busy = compare(process->pib_ulpid, 1);
    printf("CPU raw deltas idle=%lu busy=%lu\n", idle, busy);
    return 0;
}
