#define INCL_DOSPROCESS
#define INCL_DOSERRORS
#define INCL_DOSMEMMGR
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>

static const char event_name[] = "\\SEM32\\OPENJDK\\F2FATAL";

#ifdef F2_FATAL_RELEASE
int main(void)
{
    HEV event = 0;
    if (DosOpenEventSem(event_name, &event) != NO_ERROR)
        return 3;
    puts("F2 fatal owner at OnError. Releasing second reporter.");
    fflush(stdout);
    if (DosPostEventSem(event) != NO_ERROR)
        return 4;
    if (DosSleep(2500) != NO_ERROR)
        return 5;
    puts("F2 fatal owner leaving OnError.");
    fflush(stdout);
    return DosCloseEventSem(event) == NO_ERROR ? 0 : 6;
}
#else
#include <jni.h>

static HEV release_secondary;

static void fail_test(const char *message)
{
    fprintf(stderr, "F2 fatal test setup failed: %s\n", message);
    fflush(stderr);
    exit(2);
}

JNIEXPORT void JNICALL Java_FatalReporters_prepare(JNIEnv *env, jclass unused)
{
    (void)env;
    (void)unused;
    if (DosCreateEventSem(event_name, &release_secondary, DC_SEM_SHARED, FALSE) != NO_ERROR)
        fail_test("DosCreateEventSem");
}

JNIEXPORT void JNICALL Java_FatalReporters_fail(JNIEnv *env, jclass unused, jboolean secondary)
{
    PVOID page = NULL;
    (void)env;
    (void)unused;
    if (secondary && DosWaitEventSem(release_secondary, 15000) != NO_ERROR)
        fail_test("DosWaitEventSem");
    // Reserve a private page without committing it. The fault stays in the test process.
    if (DosAllocMem(&page, 4096, PAG_READ | PAG_WRITE) != NO_ERROR)
        fail_test("DosAllocMem");
    puts(secondary ? "F2 secondary entering fatal report." : "F2 primary entering fatal report.");
    fflush(stdout);
    *(volatile unsigned char *)page = 1;
    fail_test("uncommitted page accepted a write");
}
#endif
