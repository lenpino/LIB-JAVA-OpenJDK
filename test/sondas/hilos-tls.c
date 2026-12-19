#define INCL_DOSERRORS
#define INCL_DOSMISC
#define INCL_DOSPROCESS
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <stdint.h>
#include <stdio.h>
#include "modulos-f1.h"

#define WORKERS 4
#define ROUNDS 8
#define INCREMENTS 1024
#define STACK_BYTES (64UL * 1024UL)
#define START_TIMEOUT_MS 3000UL
#define CONTENDED_TIMEOUT_MS 20UL

typedef struct {
    TID thread;
    HEV ready;
    HEV done;
    ULONG token;
    volatile ULONG initial;
    volatile ULONG final;
    volatile APIRET event_probe;
    volatile APIRET mutex_probe;
    volatile APIRET work_result;
} Worker;

static Worker workers[WORKERS];
static HEV start_event;
static HMTX counter_lock;
static PULONG tls_slot;
static ULONG counter;

static int expect(const char *step, APIRET actual, APIRET expected)
{
    if (actual == expected)
        return 1;
    printf("%s rc=%lu expected=%lu\n", step,
           (unsigned long)actual, (unsigned long)expected);
    return 0;
}

static APIRET increment_counter(void)
{
    unsigned iteration;
    for (iteration = 0; iteration < INCREMENTS; ++iteration) {
        APIRET rc = DosRequestMutexSem(counter_lock, START_TIMEOUT_MS);
        if (rc != NO_ERROR)
            return rc;
        ++counter;
        rc = DosReleaseMutexSem(counter_lock);
        if (rc != NO_ERROR)
            return rc;
    }
    return NO_ERROR;
}

static VOID APIENTRY work(ULONG argument)
{
    Worker *worker = (Worker *)(uintptr_t)argument;
    volatile ULONG *local = tls_slot;

    worker->initial = *local;
    *local = worker->token;
    worker->event_probe = DosWaitEventSem(start_event, 0);
    worker->mutex_probe = DosRequestMutexSem(counter_lock, CONTENDED_TIMEOUT_MS);
    if (worker->mutex_probe == NO_ERROR)
        worker->work_result = DosReleaseMutexSem(counter_lock);

    if (DosPostEventSem(worker->ready) == NO_ERROR && worker->work_result == NO_ERROR) {
        worker->work_result = DosWaitEventSem(start_event, START_TIMEOUT_MS);
        if (worker->work_result == NO_ERROR)
            worker->work_result = increment_counter();
    }
    worker->final = *local;
    DosPostEventSem(worker->done);
}

static int event_control(void)
{
    HEV event;
    ULONG posts = 0;
    int passed;

    if (!expect("create-control-event", DosCreateEventSem(NULL, &event, 0, FALSE), NO_ERROR))
        return 0;
    passed = expect("control-before-post", DosWaitEventSem(event, CONTENDED_TIMEOUT_MS),
                    ERROR_TIMEOUT) &&
             expect("control-post", DosPostEventSem(event), NO_ERROR) &&
             expect("control-after-post", DosWaitEventSem(event, 0), NO_ERROR) &&
             expect("control-reset", DosResetEventSem(event, &posts), NO_ERROR) &&
             expect("control-after-reset", DosWaitEventSem(event, 0), ERROR_TIMEOUT) &&
             posts == 1;
    printf("event-control posts=%lu result=%s\n", (unsigned long)posts,
           passed ? "pass" : "fail");
    return expect("control-close", DosCloseEventSem(event), NO_ERROR) && passed;
}

static APIRET reap_worker(TID *thread)
{
    ULONG start;
    ULONG now;
    APIRET rc;

    rc = DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &start, sizeof(start));
    if (rc != NO_ERROR)
        return rc;
    do {
        rc = DosWaitThread(thread, DCWW_NOWAIT);
        if (rc != ERROR_THREAD_NOT_TERMINATED)
            return rc;
        rc = DosSleep(1);
        if (rc != NO_ERROR)
            return rc;
        rc = DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &now, sizeof(now));
        if (rc != NO_ERROR)
            return rc;
    } while (now - start < START_TIMEOUT_MS);
    return ERROR_TIMEOUT;
}

static int collect_worker(Worker *worker, unsigned index, ULONG round)
{
    APIRET rc;
    int passed;

    if (!expect("wait-done", DosWaitEventSem(worker->done, START_TIMEOUT_MS), NO_ERROR))
        return 0;
    rc = reap_worker(&worker->thread);
    printf("worker round=%lu index=%u initial=%#lx final=%#lx event=%lu mutex=%lu "
           "work=%lu join=%lu\n",
           (unsigned long)round, index, (unsigned long)worker->initial,
           (unsigned long)worker->final, (unsigned long)worker->event_probe,
           (unsigned long)worker->mutex_probe, (unsigned long)worker->work_result,
           (unsigned long)rc);
    /* A short-lived thread can disappear before it can be collected. */
    passed = (rc == NO_ERROR || rc == ERROR_INVALID_THREADID) &&
             worker->event_probe == ERROR_TIMEOUT && worker->mutex_probe == ERROR_TIMEOUT &&
             worker->work_result == NO_ERROR &&
             worker->initial == 0 && worker->final == worker->token;
    if (!expect("close-ready", DosCloseEventSem(worker->ready), NO_ERROR))
        passed = 0;
    if (!expect("close-done", DosCloseEventSem(worker->done), NO_ERROR))
        passed = 0;
    return passed;
}

static int run_round(unsigned count, ULONG round)
{
    const ULONG main_token = 0x10000UL + round;
    const ULONG create_flags = (round == 0 ? CREATE_SUSPENDED : CREATE_READY) | STACK_SPARSE;
    unsigned index;
    int passed = 1;

    *tls_slot = main_token;
    counter = 0;
    if (!expect("create-gate", DosCreateEventSem(NULL, &start_event, 0, FALSE), NO_ERROR) ||
        !expect("create-owned-mutex", DosCreateMutexSem(NULL, &counter_lock, 0, TRUE), NO_ERROR))
        return 0;

    for (index = 0; index < count; ++index) {
        Worker *worker = &workers[index];
        worker->token = 0x20000UL + round * WORKERS + index;
        worker->work_result = NO_ERROR;
        if (!expect("create-ready", DosCreateEventSem(NULL, &worker->ready, 0, FALSE), NO_ERROR) ||
            !expect("create-done", DosCreateEventSem(NULL, &worker->done, 0, FALSE), NO_ERROR) ||
            !expect("create-thread", DosCreateThread(&worker->thread, work,
                                                     (ULONG)(uintptr_t)worker,
                                                     create_flags, STACK_BYTES),
                    NO_ERROR))
            return 0;
    }

    if (round == 0) {
        TID thread = workers[0].thread;
        APIRET wait = DosWaitEventSem(workers[0].ready, CONTENDED_TIMEOUT_MS);
        APIRET active = DosWaitThread(&thread, DCWW_NOWAIT);
        APIRET resume = DosResumeThread(workers[0].thread);
        printf("suspended-start ready=%lu join=%lu resume=%lu\n",
               (unsigned long)wait, (unsigned long)active, (unsigned long)resume);
        if (wait != ERROR_TIMEOUT || active != ERROR_THREAD_NOT_TERMINATED || resume != NO_ERROR)
            return 0;
    }
    for (index = 0; index < count; ++index) {
        if (!expect("wait-ready", DosWaitEventSem(workers[index].ready, START_TIMEOUT_MS),
                    NO_ERROR))
            return 0;
    }
    if (round == 0) {
        APIRET rc = DosResumeThread(workers[0].thread);
        printf("already-runnable resume=%lu\n", (unsigned long)rc);
        if (rc != ERROR_NOT_FROZEN)
            return 0;
    }
    if (round == 1 && !f1_modules("threads-waiting", NULL, 0))
        return 0;
    if (!expect("release-main-mutex", DosReleaseMutexSem(counter_lock), NO_ERROR) ||
        !expect("release-gate", DosPostEventSem(start_event), NO_ERROR))
        return 0;

    for (index = 0; index < count; ++index) {
        if (!collect_worker(&workers[index], index, round))
            return 0;
    }
    printf("round=%lu workers=%u counter=%lu main-tls=%#lx\n",
           (unsigned long)round, count, (unsigned long)counter, (unsigned long)*tls_slot);
    if (!expect("close-mutex", DosCloseMutexSem(counter_lock), NO_ERROR))
        passed = 0;
    if (!expect("close-gate", DosCloseEventSem(start_event), NO_ERROR))
        passed = 0;
    return passed && counter == count * INCREMENTS && *tls_slot == main_token;
}

int main(void)
{
    ULONG cpus;
    ULONG round;
    int passed;

    if (!expect("query-cpus", DosQuerySysInfo(QSV_NUMPROCESSORS, QSV_NUMPROCESSORS, &cpus,
                                             sizeof(cpus)), NO_ERROR))
        return 1;
    printf("cpus=%lu stack-bytes=%lu increments-per-worker=%u\n",
           (unsigned long)cpus, STACK_BYTES, INCREMENTS);
    if (!event_control() ||
        !expect("alloc-tls", DosAllocThreadLocalMemory(1, &tls_slot), NO_ERROR))
        return 1;
    printf("main-initial-tls=%#lx\n", (unsigned long)*tls_slot);
    passed = *tls_slot == 0;
    for (round = 0; passed && round <= ROUNDS; ++round)
        passed = run_round(round == 0 ? 1 : WORKERS, round);
    if (!passed)
        return 1;
    if (!expect("free-tls", DosFreeThreadLocalMemory(tls_slot), NO_ERROR))
        return 1;
    if (!f1_modules("threads-complete", NULL, 0))
        return 1;
    puts("PASS F1-HIL F1-TLS");
    return 0;
}
