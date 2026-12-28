#define INCL_DOSMODULEMGR
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <jni.h>
#include <float.h>
#include <stdio.h>
#include <string.h>

typedef jint (JNICALL *CreateVM)(JavaVM **, void **, void *);
typedef jint (JNICALL *GetCreatedVMs)(JavaVM **, jsize, jsize *);

static int check(const char *operation, APIRET rc)
{
    if (rc == 0) return 1;
    fprintf(stderr, "%s rc=%lu\n", operation, (unsigned long)rc);
    return 0;
}

int main(int argc, char **argv)
{
    HEV entered, release, finished;
    HMODULE jvm, mapped;
    PFN create_vm, get_created;
    char loader_error[CCHMAXPATH] = "";
    char agent_option[CCHMAXPATH + 64];
    JavaVMOption options[] = {
        { "-Xint", NULL },
        { "-Xms8m", NULL },
        { "-Xmx64m", NULL },
        { "-XX:+UseSerialGC", NULL },
        { "-XX:+UnlockDiagnosticVMOptions", NULL },
        { "-XX:+VerifyBeforeExit", NULL },
        { agent_option, NULL }
    };
    JavaVMInitArgs init = { JNI_VERSION_1_6, sizeof(options) / sizeof(options[0]), options, JNI_FALSE };
    JavaVM *vm = NULL;
    JNIEnv *env = NULL;
    jsize created = -1;
    ULONG posts = 0;
    int direct_exit = argc == 4 && strcmp(argv[3], "exit") == 0;
    int length;
    jint result;

    if ((argc != 3 && !direct_exit) || strlen(argv[2]) >= CCHMAXPATH) return 1;
    if (!check("Create entered event", DosCreateEventSem(NULL, &entered, 0, FALSE)) ||
        !check("Create release event", DosCreateEventSem(NULL, &release, 0, FALSE)) ||
        !check("Create finished event", DosCreateEventSem(NULL, &finished, 0, FALSE)))
        return 2;

    if (direct_exit) {
        length = snprintf(agent_option, sizeof(agent_option), "-agentpath:%s", argv[2]);
    } else {
        length = snprintf(agent_option, sizeof(agent_option), "-agentpath:%s=%lu,%lu,%lu",
                          argv[2], (unsigned long)entered, (unsigned long)release,
                          (unsigned long)finished);
    }
    if (length < 0 || (size_t)length >= sizeof(agent_option)) return 3;
    if (!check("Load JVM", DosLoadModule(loader_error, sizeof(loader_error), argv[1], &jvm))) {
        fprintf(stderr, "Loader module: %s\n", loader_error);
        return 4;
    }
    if (!check("Resolve JNI_CreateJavaVM", DosQueryProcAddr(jvm, 0, "JNI_CreateJavaVM", &create_vm)))
        return 5;
    // Match the OS/2 launcher and the primordial JNI invocation probe.
    _control87(MCW_EM | RC_NEAR | PC_53, MCW_EM | MCW_RC | MCW_PC);
    result = ((CreateVM)create_vm)(&vm, (void **)&env, &init);
    if (result != JNI_OK) {
        fprintf(stderr, "JNI_CreateJavaVM returned %d\n", (int)result);
        return 6;
    }
    if (direct_exit) {
        jclass system = (*env)->FindClass(env, "java/lang/System");
        jmethodID exit_method = system == NULL ? NULL :
            (*env)->GetStaticMethodID(env, system, "exit", "(I)V");
        if (exit_method == NULL) return 10;
        puts("Calling System.exit(0) from an embedded VM");
        fflush(stdout);
        (*env)->CallStaticVoidMethod(env, system, exit_method, 0);
        return 11;
    }
    result = (*vm)->DestroyJavaVM(vm);
    if (result != JNI_OK) {
        fprintf(stderr, "DestroyJavaVM returned %d\n", (int)result);
        return 7;
    }
    if (!check("Release caller JVM reference", DosFreeModule(jvm)) ||
        !check("Wait for VMThread CRT exit", DosWaitEventSem(entered, 5000)) ||
        !check("Inspect CRT completion", DosQueryEventSem(finished, &posts)) || posts != 0 ||
        !check("Find retained JVM", DosQueryModuleHandle(argv[1], &mapped)) || mapped != jvm ||
        !check("Resolve JNI_GetCreatedJavaVMs", DosQueryProcAddr(mapped, 0, "JNI_GetCreatedJavaVMs", &get_created)) ||
        ((GetCreatedVMs)get_created)(NULL, 0, &created) != JNI_OK || created != 0)
        return 8;
    puts("PASS DestroyJavaVM returned with zero VMs while the VMThread CRT callback was held");
    fflush(stdout);
    if (!check("Release VMThread CRT callback", DosPostEventSem(release)) ||
        !check("Wait for CRT observer acknowledgement", DosWaitEventSem(finished, 5000)))
        return 9;
    puts("PASS VMThread CRT observer acknowledged release and Java remained stopped");
    return 0;
}
