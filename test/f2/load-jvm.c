#define INCL_DOSMODULEMGR
#include <os2.h>
#include <jni.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef jint (JNICALL *GetCreatedVMs)(JavaVM **, jsize, jsize *);

static int check(const char *operation, APIRET rc)
{
    printf("%s rc=%lu\n", operation, (unsigned long)rc);
    return rc == 0;
}

static int probe_invocation_api(HMODULE module, const char *expected_path)
{
    static const char *const names[] = {
        "JNI_GetDefaultJavaVMInitArgs",
        "JNI_CreateJavaVM",
        "JNI_GetCreatedJavaVMs"
    };
    char loaded[CCHMAXPATH];
    PFN address = NULL;
    size_t index;
    JavaVM *vm = NULL;
    jsize count = -1;
    jint status;

    if (!check("DosQueryModuleName", DosQueryModuleName(module, sizeof(loaded), loaded)))
        return 0;
    printf("jvm=%s\n", loaded);
    if (strcasecmp(loaded, expected_path) != 0) {
        fprintf(stderr, "Unexpected JVM path: expected %s\n", expected_path);
        return 0;
    }
    for (index = 0; index < sizeof(names) / sizeof(names[0]); ++index) {
        if (!check(names[index], DosQueryProcAddr(module, 0, (PCSZ)names[index], &address)))
            return 0;
    }
    status = ((GetCreatedVMs)address)(&vm, 1, &count);
    printf("JNI_GetCreatedJavaVMs status=%d count=%d\n", (int)status, (int)count);
    return status == JNI_OK && count == 0;
}

int main(int argc, char **argv)
{
    HMODULE module;
    char failure[CCHMAXPATH] = "";
    int passed;

    if (argc != 2 || strlen(argv[1]) < 4 || argv[1][1] != ':' || argv[1][2] != '\\') {
        fputs("Usage: loadjvm X:\\absolute\\path\\jvm.dll\n", stderr);
        return EXIT_FAILURE;
    }
    if (!check("DosLoadModule",
               DosLoadModule((PSZ)failure, sizeof(failure), (PCSZ)argv[1], &module))) {
        fprintf(stderr, "Load failed for %s, loader reported: %s\n", argv[1], failure);
        return EXIT_FAILURE;
    }
    passed = probe_invocation_api(module, argv[1]);
    if (!check("DosFreeModule", DosFreeModule(module)))
        passed = 0;
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
