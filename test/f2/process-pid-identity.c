#define INCL_DOSPROCESS
#define INCL_DOSQUEUES
#define INCL_DOSSEMAPHORES
#define INCL_DOSERRORS
#define INCL_DOSMISC
#include <os2.h>
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

enum { normal_status = 37, churn_status = 19, attempted_claim = 101, wide_status = 0x1234 };
static const char *const self = "pidid.exe";

static void expect(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL %s\n", message);
        exit(1);
    }
}

static void ok(APIRET rc, const char *message)
{
    if (rc != NO_ERROR) {
        fprintf(stderr, "FAIL %s rc=%lu\n", message, (unsigned long)rc);
        exit(1);
    }
}

static PID pid(void)
{
    PTIB tib;
    PPIB pib;
    ok(DosGetInfoBlocks(&tib, &pib), "read own PID");
    return pib->pib_ulpid;
}

static PID start(const char *options)
{
    char args[170], failed[260];
    RESULTCODES result;
    size_t head = strlen(self) + 1, tail = strlen(options) + 1;
    expect(head + tail + 1 < sizeof(args), "fit launch arguments");
    memcpy(args, self, head);
    memcpy(args + head, options, tail);
    args[head + tail] = '\0';
    ok(DosExecPgm(failed, sizeof(failed), EXEC_ASYNCRESULT, (PCSZ)args, NULL, &result, (PCSZ)self),
       "create isolated child with a retained result");
    return result.codeTerminate;
}

static RESULTCODES finish(PID child)
{
    PID actual;
    RESULTCODES result;
    ok(DosWaitChild(DCWA_PROCESS, DCWW_WAIT, &result, &actual, child), "reap specific child");
    expect(actual == child, "collect child by expected identity");
    return result;
}

static void send_queue(const char *name, PID expected_owner, ULONG claimed_pid)
{
    PID actual_owner;
    HQUEUE queue;
    ok(DosOpenQueue(&actual_owner, &queue, (PCSZ)name), "open owner queue");
    expect(actual_owner == expected_owner, "kernel queue owner PID");
    ok(DosWriteQueue(queue, claimed_pid, 0, NULL, 0), "send scalar queue message");
    ok(DosCloseQueue(queue), "close sender queue handle");
}

static REQUESTDATA receive_queue(HQUEUE queue)
{
    REQUESTDATA result;
    ULONG bytes;
    PVOID data;
    BYTE priority;
    ok(DosReadQueue(queue, &result, &bytes, &data, 0, DCWW_WAIT, &priority, 0), "receive queue message");
    expect(bytes == 0, "no shared pointer in queue message");
    return result;
}

static void queue_identity(void)
{
    char name[72], args[160];
    HQUEUE queue;
    PID child, peer;
    HEV gate;
    RESULTCODES result;
    REQUESTDATA first, second;
    snprintf(name, sizeof(name), "\\QUEUES\\OPENJDK-F2-PID-%lu", (unsigned long)pid());
    ok(DosCreateQueue(&queue, QUE_FIFO, (PCSZ)name), "create controller queue");
    ok(DosCreateEventSem(NULL, &gate, DC_SEM_SHARED, FALSE), "create child release gate");
    snprintf(args, sizeof(args), "send %s %lu %u %lu", name, (unsigned long)pid(), attempted_claim,
             (unsigned long)gate);
    child = start(args);
    snprintf(args, sizeof(args), "send %s %lu %lu 0", name, (unsigned long)pid(), (unsigned long)child);
    peer = start(args);
    first = receive_queue(queue);
    expect(first.pid == peer && first.ulData == child, "kernel writer PID differs from claimed PID");
    ok(DosPostEventSem(gate), "allow expected child to send next");
    second = receive_queue(queue);
    expect(second.pid == child && second.ulData == attempted_claim, "identify the expected child");
    result = finish(child);
    expect(result.codeTerminate == 0 && result.codeResult == 0, "queue child exit");
    result = finish(peer);
    expect(result.codeTerminate == 0 && result.codeResult == 0, "queue peer exit");
    ok(DosCloseEventSem(gate), "close queue test gate");
    ok(DosCloseQueue(queue), "close controller queue");
    printf("PASS queue owner=%lu expected=%lu other=%lu claimed=%lu kernel-sender=%lu\n",
           (unsigned long)pid(), (unsigned long)child, (unsigned long)peer,
           (unsigned long)first.ulData, (unsigned long)first.pid);
}

static int churn(PID retained, PID released, unsigned limit)
{
    unsigned iteration, marker_reuse = 0, wraps = 0;
    PID prior = pid(), child;
    int reused = 0;
    ULONG started, sample;
    ok(DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &started, sizeof(started)), "start churn budget");
    for (iteration = 1; iteration <= limit; ++iteration) {
        RESULTCODES result;
        child = start("quick");
        reused = child == retained;
        if (child < prior) ++wraps;
        if (child == released && marker_reuse == 0) marker_reuse = iteration;
        prior = child;
        result = finish(child);
        if (result.codeTerminate != 0 || result.codeResult != churn_status) {
            fprintf(stderr, "churn child=%lu iteration=%u reason=%lu code=%lu\n",
                    (unsigned long)child, iteration, (unsigned long)result.codeTerminate,
                    (unsigned long)result.codeResult);
        }
        expect(result.codeTerminate == 0 && result.codeResult == churn_status, "churn child raw result");
        if (iteration % 2048 == 0 || reused || iteration == marker_reuse) {
            printf("churn count=%u allocated=%lu wraps=%u marker-reuse=%u retained-match=%d\n",
                   iteration, (unsigned long)child, wraps, marker_reuse, reused);
            fflush(stdout);
        }
        if (reused || (marker_reuse != 0 && iteration - marker_reuse >= 256))
            break;
        if (iteration % 16 == 0) {
            DosSleep(1);
            ok(DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &sample, sizeof(sample)), "check churn budget");
            if (sample - started >= 240000)
                break;
        }
    }
    printf("PASS churn child-owner=%lu tested=%u wraps=%u marker-reuse=%u retained-match=%d\n",
           (unsigned long)pid(), iteration > limit ? limit : iteration, wraps, marker_reuse, reused);
    return 0;
}

static void retention(unsigned limit)
{
    char args[160];
    HEV gate;
    PID marker, retained, worker, actual;
    RESULTCODES result;
    marker = start("quick");
    result = finish(marker);
    expect(result.codeTerminate == 0 && result.codeResult == churn_status, "retire reuse marker");
    ok(DosCreateEventSem(NULL, &gate, DC_SEM_SHARED, FALSE), "create natural-exit gate");
    snprintf(args, sizeof(args), "hold %lu", (unsigned long)gate);
    retained = start(args);
    expect(DosWaitChild(DCWA_PROCESS, DCWW_NOWAIT, &result, &actual, retained) == ERROR_CHILD_NOT_COMPLETE,
           "observe original live while gate is closed");
    ok(DosVerifyPidTid(retained, 1), "observe live original main thread");
    ok(DosPostEventSem(gate), "release natural exit before the first status collection");
    {
        unsigned probe;
        APIRET state = NO_ERROR;
        for (probe = 0; probe < 200 && state == NO_ERROR; ++probe) {
            DosSleep(1);
            state = DosVerifyPidTid(retained, 1);
        }
        expect(state == ERROR_INVALID_PROCID || state == ERROR_INVALID_THREADID,
               "observe natural exit without consuming the result");
        printf("original pending=%lu released-control=%lu verify-after-exit=%lu\n",
               (unsigned long)retained, (unsigned long)marker, (unsigned long)state);
    }
    fflush(stdout);
    snprintf(args, sizeof(args), "churn %lu %lu %u", (unsigned long)retained, (unsigned long)marker, limit);
    worker = start(args);
    result = finish(worker);
    expect(result.codeTerminate == 0 && result.codeResult == 0, "collect independent churn process");
    result = finish(retained);
    expect(result.codeTerminate == 0 && result.codeResult == normal_status, "original natural result preserved");
    printf("PASS retained pid=%lu reason=%lu code=%lu\n", (unsigned long)retained,
           (unsigned long)result.codeTerminate, (unsigned long)result.codeResult);
    ok(DosCloseEventSem(gate), "close original exit gate");
}

static void mixed_wait_ownership(void)
{
    char gate_arg[32];
    char *args[] = {"pidid.exe", "hold", gate_arg, NULL};
    RESULTCODES raw;
    PID native = start("wide"), actual;
    pid_t libc_child, observed = 0;
    int status = -1, libc_status;
    unsigned attempt;
    APIRET rc;
    HEV gate;
    raw = finish(native);
    expect(raw.codeTerminate == 0 && raw.codeResult == wide_status, "native result preserves the wide exit code");
    printf("PASS native wait raw reason=%lu code=%lu\n", (unsigned long)raw.codeTerminate,
           (unsigned long)raw.codeResult);

    ok(DosCreateEventSem(NULL, &gate, DC_SEM_SHARED, FALSE), "hold kLIBC child while the native child exits");
    snprintf(gate_arg, sizeof(gate_arg), "%lu", (unsigned long)gate);
    expect(posix_spawn(&libc_child, self, NULL, NULL, args, environ) == 0, "start the kLIBC completion worker");
    native = start("wide");
    for (attempt = 0; attempt < 80; ++attempt) {
        observed = waitpid((pid_t)native, &status, WNOHANG);
        if (observed == (pid_t)native)
            break;
        expect(observed == 0 || (observed == -1 && errno == ECHILD), "poll only the selected native child");
        DosSleep(100);
    }
    rc = DosWaitChild(DCWA_PROCESS, DCWW_NOWAIT, &raw, &actual, native);
    printf("mixed wait native-child=%lu waitpid=%ld status=%#x dos-wait=%lu\n",
           (unsigned long)native, (long)observed, (unsigned)status, (unsigned long)rc);
    if (rc == NO_ERROR)
        printf("mixed native record reason=%lu code=%lu\n", (unsigned long)raw.codeTerminate,
               (unsigned long)raw.codeResult);
    ok(DosPostEventSem(gate), "release the kLIBC child after measuring the native result");
    expect(waitpid(libc_child, &libc_status, 0) == libc_child &&
           WIFEXITED(libc_status) && WEXITSTATUS(libc_status) == normal_status,
           "collect the kLIBC child");
    ok(DosCloseEventSem(gate), "close the kLIBC child's release gate");
    expect(observed == (pid_t)native && WIFEXITED(status), "kLIBC collected the native child");
    expect(rc == ERROR_WAIT_NO_CHILDREN || rc == ERROR_INVALID_PROCID, "native result was consumed by kLIBC");
    printf("PASS mixed wait native-child=%lu posix-status=%d dos-wait=%lu\n", (unsigned long)native,
           WEXITSTATUS(status), (unsigned long)rc);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "quick") == 0)
        return churn_status;
    if (argc == 2 && strcmp(argv[1], "wide") == 0)
        DosExit(EXIT_PROCESS, wide_status);
    if (argc == 2 && strcmp(argv[1], "mixed-wait") == 0) {
        mixed_wait_ownership();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "hold") == 0) {
        HEV gate = strtoul(argv[2], NULL, 10);
        ok(DosOpenEventSem(NULL, &gate), "open the original exit gate");
        ok(DosWaitEventSem(gate, 10000), "await natural exit release");
        ok(DosCloseEventSem(gate), "close child gate handle");
        return normal_status;
    }
    if (argc == 6 && strcmp(argv[1], "send") == 0) {
        HEV gate = strtoul(argv[5], NULL, 10);
        if (gate != 0) {
            ok(DosOpenEventSem(NULL, &gate), "open queue gate");
            ok(DosWaitEventSem(gate, 10000), "await approved sender release");
            ok(DosCloseEventSem(gate), "close queue gate");
        }
        send_queue(argv[2], strtoul(argv[3], NULL, 10), strtoul(argv[4], NULL, 10));
        return 0;
    }
    if (argc == 5 && strcmp(argv[1], "churn") == 0)
        return churn(strtoul(argv[2], NULL, 10), strtoul(argv[3], NULL, 10), atoi(argv[4]));
    expect(argc == 3 && strcmp(argv[1], "probe") == 0, "select bounded probe");
    queue_identity();
    retention(atoi(argv[2]));
    return 0;
}
