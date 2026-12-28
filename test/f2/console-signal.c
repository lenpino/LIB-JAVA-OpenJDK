#define INCL_DOSEXCEPTIONS
#define INCL_DOSPROCESS
#include <os2.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    char arguments[2 * CCHMAXPATH + 256];
    char failure[CCHMAXPATH] = "";
    RESULTCODES result;
    PID child, waited;
    APIRET rc, break_rc = 1, interrupt_rc = 1;
    unsigned int attempt;
    size_t program_size;
    int length;
    const char *collector = "-XX:+UseSerialGC";

    if ((argc != 3 && argc != 4) ||
        strlen(argv[1]) >= CCHMAXPATH || strlen(argv[2]) >= CCHMAXPATH)
        return 1;
    if (argc == 4) {
        if (strcmp(argv[3], "parallel") == 0)
            collector = "-XX:+UseParallelGC -XX:+UseParallelOldGC -XX:ParallelGCThreads=3";
        else if (strcmp(argv[3], "cms") == 0)
            collector = "-XX:+UseConcMarkSweepGC -XX:ParallelGCThreads=3 -XX:ConcGCThreads=2";
        else if (strcmp(argv[3], "g1") == 0)
            collector = "-XX:+UnlockExperimentalVMOptions -XX:+UseG1GC "
                        "-XX:ParallelGCThreads=3 -XX:ConcGCThreads=2";
        else
            return 1;
    }
    program_size = strlen(argv[1]) + 1;
    memcpy(arguments, argv[1], program_size);
    length = snprintf(arguments + program_size, sizeof(arguments) - program_size - 1,
                      "-client -Xint -Xms8m -Xmx64m %s "
                      "-XX:+DisableAttachMechanism -cp %s SignalDispatchContract console",
                      collector, argv[2]);
    if (length < 0 || program_size + length + 1 >= sizeof(arguments))
        return 1;
    arguments[program_size + length + 1] = '\0';

    rc = DosExecPgm(failure, sizeof(failure), EXEC_ASYNCRESULT, arguments, NULL, &result, argv[1]);
    if (rc != 0) {
        printf("DosExecPgm rc=%lu module=%s\n", (unsigned long)rc, failure);
        return 2;
    }
    child = result.codeTerminate;
    for (attempt = 0; attempt < 100; ++attempt) {
        FILE *ready = fopen("console.ready", "rb");
        if (ready != NULL) {
            fclose(ready);
            break_rc = DosSendSignalException(child, XCPT_SIGNAL_BREAK);
            printf("DosSendSignalException Ctrl+Break rc=%lu\n", (unsigned long)break_rc);
            fflush(stdout);
            DosSleep(750);
            interrupt_rc = DosSendSignalException(child, XCPT_SIGNAL_INTR);
            printf("DosSendSignalException Ctrl+C rc=%lu\n", (unsigned long)interrupt_rc);
            fflush(stdout);
            break;
        }
        DosSleep(100);
    }
    rc = DosWaitChild(DCWA_PROCESS, DCWW_WAIT, &result, &waited, child);
    printf("Console child rc=%lu termination=%lu result=%lu\n",
           (unsigned long)rc, (unsigned long)result.codeTerminate, (unsigned long)result.codeResult);
    return attempt == 100 || break_rc != 0 || interrupt_rc != 0 || rc != 0 ||
           waited != child || result.codeTerminate != 0 || result.codeResult != 0;
}
