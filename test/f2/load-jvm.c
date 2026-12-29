#define INCL_DOSMODULEMGR
#define INCL_DOSERRORS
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

static int require_odin_absent(void)
{
    static const char *const names[] = {
        "KERNEL32", "USER32", "ADVAPI32", "NTDLL", "WINMM", "ODINCRT"
    };
    size_t index;
    int absent = 1;

    for (index = 0; index < sizeof(names) / sizeof(names[0]); ++index) {
        char failure[CCHMAXPATH] = "";
        char filename[CCHMAXPATH];
        HMODULE module = 0;
        snprintf(filename, sizeof(filename), "%s.DLL", names[index]);
        APIRET rc = DosLoadModule((PSZ)failure, sizeof(failure), (PCSZ)names[index], &module);
        printf("search %s rc=%lu failed_module=%s\n", names[index], (unsigned long)rc, failure);
        if (rc == NO_ERROR) {
            char loaded[CCHMAXPATH];
            if (DosQueryModuleName(module, sizeof(loaded), loaded) == NO_ERROR)
                fprintf(stderr, "Unexpected module on loader path: %s\n", loaded);
            DosFreeModule(module);
        }
        /* A missing dependency does not establish absence of the requested DLL. */
        if ((rc != ERROR_FILE_NOT_FOUND && rc != ERROR_MOD_NOT_FOUND) ||
            (strcasecmp(failure, names[index]) != 0 && strcasecmp(failure, filename) != 0))
            absent = 0;
    }
    return absent;
}

int main(int argc, char **argv)
{
    HMODULE module;
    char failure[CCHMAXPATH] = "";
    int passed;
    int path_arg = 1;

    if (argc > 1 && strcmp(argv[1], "--require-no-odin") == 0)
        ++path_arg;
    if (argc != path_arg + 1 || strlen(argv[path_arg]) < 4 ||
        argv[path_arg][1] != ':' || argv[path_arg][2] != '\\') {
        fputs("Usage: loadjvm [--require-no-odin] X:\\absolute\\path\\jvm.dll\n", stderr);
        return EXIT_FAILURE;
    }
    if (path_arg == 2 && !require_odin_absent())
        return EXIT_FAILURE;
    if (!check("DosLoadModule",
               DosLoadModule((PSZ)failure, sizeof(failure), (PCSZ)argv[path_arg], &module))) {
        fprintf(stderr, "Load failed for %s, loader reported: %s\n", argv[path_arg], failure);
        return EXIT_FAILURE;
    }
    passed = probe_invocation_api(module, argv[path_arg]);
    if (!check("DosFreeModule", DosFreeModule(module)))
        passed = 0;
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
