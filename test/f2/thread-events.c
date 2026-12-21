#define INCL_DOSERRORS
#define INCL_DOSPROCESS
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>

enum { waiter_count = 3 };
static HEV event;
static HEV ready[waiter_count];
static APIRET wait_result[waiter_count];

static void expect(APIRET actual, APIRET expected, const char *operation)
{
    if (actual != expected) {
        fprintf(stderr, "%s returned %lu, expected %lu\n",
                operation, (unsigned long)actual, (unsigned long)expected);
        exit(EXIT_FAILURE);
    }
}

static void APIENTRY wait_for_post(ULONG index)
{
    expect(DosPostEventSem(ready[index]), NO_ERROR, "post ready");
    wait_result[index] = DosWaitEventSem(event, 3000);
}

int main(void)
{
    TID workers[waiter_count];
    ULONG count;
    int index;

    expect(DosCreateEventSem(NULL, &event, 0, FALSE), NO_ERROR, "create event");
    expect(DosWaitEventSem(event, 25), ERROR_TIMEOUT, "initial timeout");
    expect(DosResetEventSem(event, &count), ERROR_ALREADY_RESET, "reset idle event");
    for (index = 0; index < waiter_count; ++index) {
        wait_result[index] = ERROR_TIMEOUT;
        expect(DosCreateEventSem(NULL, &ready[index], 0, FALSE), NO_ERROR, "create ready event");
        expect(DosCreateThread(&workers[index], wait_for_post, index, CREATE_READY, 65536),
               NO_ERROR, "create waiter");
        expect(DosWaitEventSem(ready[index], 3000), NO_ERROR, "await ready");
    }
    DosSleep(50);
    expect(DosPostEventSem(event), NO_ERROR, "post shared event");
    expect(DosPostEventSem(event), ERROR_ALREADY_POSTED, "post already signaled event");
    expect(DosWaitEventSem(event, 0), NO_ERROR, "poll posted event");
    for (index = 0; index < waiter_count; ++index) {
        APIRET rc = DosWaitThread(&workers[index], DCWW_WAIT);
        if (rc != ERROR_INVALID_THREADID)
            expect(rc, NO_ERROR, "join waiter");
        expect(wait_result[index], NO_ERROR, "waiter observed post");
        expect(DosCloseEventSem(ready[index]), NO_ERROR, "close ready event");
    }
    expect(DosResetEventSem(event, &count), NO_ERROR, "reset posted event");
    printf("Native post count after two posts=%lu\n", (unsigned long)count);
    expect(DosWaitEventSem(event, 25), ERROR_TIMEOUT, "timeout after reset");
    expect(DosPostEventSem(event), NO_ERROR, "post after reset");
    expect(DosWaitEventSem(event, 0), NO_ERROR, "poll after repost");
    expect(DosCloseEventSem(event), NO_ERROR, "close event");
    puts("PASS native event semaphore");
    return EXIT_SUCCESS;
}
