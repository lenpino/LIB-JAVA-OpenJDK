#define INCL_DOSPROCESS
#define INCL_DOSPROFILE
#define INCL_DOSERRORS
#include <os2wrap2.h>
#include <windows.h>
#include <odinlx.h>
#include <process.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#undef DosTmrQueryFreq
#undef DosTmrQueryTime

enum { worker_count = 3, samples = 10000 };

struct measurement {
    unsigned backward;
    unsigned outside;
    uint64_t largest_bracket;
};

static void check(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL %s\n", message);
        exit(EXIT_FAILURE);
    }
}

static uint64_t read_counter(void)
{
    os2_QWORD value;
    check(DosTmrQueryTime(&value) == os2_NO_ERROR, "query native high-resolution counter");
    return ((uint64_t)value.ulHi << 32) | value.ulLo;
}

static void compare_counters(void *argument)
{
    struct measurement *result = argument;
    uint64_t previous = read_counter();
    unsigned i;
    for (i = 0; i < samples; i++) {
        LARGE_INTEGER odin;
        uint64_t before = read_counter();
        uint64_t after, intermediary;
        check(QueryPerformanceCounter(&odin), "query Odin performance counter");
        after = read_counter();
        intermediary = ((uint64_t)(uint32_t)odin.HighPart << 32) | odin.LowPart;
        if (after < before || before < previous)
            result->backward++;
        if (intermediary < before || intermediary > after)
            result->outside++;
        if (after >= before && after - before > result->largest_bracket)
            result->largest_bracket = after - before;
        previous = after;
        if ((i % 64) == 0)
            DosSleep(0);
    }
}

static int WINAPI run_probe(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show)
{
    os2_ULONG frequency;
    LARGE_INTEGER odin;
    struct measurement results[worker_count] = {{0, 0, 0}};
    os2_TID threads[worker_count];
    int i, failed = 0;
    uint64_t before, after;
    (void)instance;
    (void)previous;
    (void)args;
    (void)show;
    check(DosTmrQueryFreq(&frequency) == os2_NO_ERROR && frequency > 0, "query native frequency");
    check(QueryPerformanceFrequency(&odin) && odin.HighPart == 0 && odin.LowPart == frequency,
          "match the installed Odin frequency");
    before = read_counter();
    DosSleep(100);
    after = read_counter();
    check(after > before && (after - before) * 1000 / frequency >= 70,
          "observe progress through a 100 ms sleep");
    printf("frequency=%lu sleep-ms=%llu\n", (unsigned long)frequency,
           (unsigned long long)((after - before) * 1000 / frequency));
    for (i = 0; i < worker_count; i++) {
        int tid = _beginthread(compare_counters, NULL, 65536, &results[i]);
        check(tid > 0, "start native clock worker");
        threads[i] = tid;
    }
    for (i = 0; i < worker_count; i++) {
        os2_APIRET rc = DosWaitThread(&threads[i], DCWW_WAIT);
        check(rc == os2_NO_ERROR || rc == os2_ERROR_INVALID_THREADID, "join clock worker");
        printf("thread=%d samples=%d backward=%u outside=%u largest-bracket-ticks=%llu\n",
               i, samples, results[i].backward, results[i].outside,
               (unsigned long long)results[i].largest_bracket);
        failed |= results[i].backward != 0 || results[i].outside != 0;
    }
    return failed;
}

int main(void)
{
    return RegisterLxExe((WINMAIN)run_probe, NULL);
}
