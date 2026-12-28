#define INCL_DOSMEMMGR
#define INCL_DOSMODULEMGR
#define INCL_DOSPROCESS
#include <os2.h>
#include <float.h>
#include <jni.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef jint (JNICALL *create_vm_fn)(JavaVM **, void **, void *);
enum { page_bytes = 4096, max_stack_pages = 4096 };

static uintptr_t stack_base(void)
{
    ULONG flags = 0;
    uintptr_t page = (uintptr_t)&flags & ~(uintptr_t)(page_bytes - 1);
    unsigned int count;

    for (count = 0; page >= page_bytes && count < max_stack_pages; ++count, page -= page_bytes) {
        ULONG size = page_bytes;
        if (DosQueryMem((PVOID)page, &size, &flags) != 0 || size != page_bytes ||
            (flags & (PAG_FREE | PAG_SHARED)) != 0)
            return 0;
        if (flags & PAG_BASE)
            return page;
    }
    return 0;
}

static int snapshot(const char *phase, uintptr_t base)
{
    PTIB tib = NULL;
    unsigned int page;

    if (DosGetInfoBlocks(&tib, NULL) != 0 || tib == NULL || tib->tib_ptib2 == NULL)
        return 1;
    printf("Primordial phase=%s tid=%lu chain=%p base=%p", phase,
           (unsigned long)tib->tib_ptib2->tib2_ultid, (void *)tib->tib_pexchain, (void *)base);
    for (page = 0; page < 4; ++page) {
        ULONG size = page_bytes;
        ULONG flags = 0;
        if (DosQueryMem((PVOID)(base + page * page_bytes), &size, &flags) != 0 || size != page_bytes)
            return 1;
        printf(" page%u=0x%lx", page, (unsigned long)flags);
    }
    putchar('\n');
    fflush(stdout);
    return 0;
}

int main(int argc, char **argv)
{
    HMODULE module;
    PFN entry = NULL;
    char failure[CCHMAXPATH] = "";
    char home[CCHMAXPATH + sizeof("-Djava.home=")];
    JavaVM *vm = NULL;
    JNIEnv *env = NULL;
    void *current = NULL;
    jclass harness;
    jmethodID run;
    jstring library;
    JavaVMOption options[] = {
        { "-Xint", NULL }, { "-Xms8m", NULL }, { "-Xmx64m", NULL }, { "-XX:+UseSerialGC", NULL },
        { "-XX:StackRedPages=1", NULL }, { "-XX:StackYellowPages=2", NULL },
        { "-Djava.class.path=.", NULL }, { home, NULL }
    };
    JavaVMInitArgs init = { JNI_VERSION_1_4, sizeof(options) / sizeof(options[0]), options, JNI_FALSE };
    uintptr_t base;

    if (argc != 4 || strlen(argv[2]) >= CCHMAXPATH)
        return 1;
    snprintf(home, sizeof(home), "-Djava.home=%s", argv[2]);
    base = stack_base();
    if (base == 0 || snapshot("before-load", base) != 0)
        return 2;
    if (DosLoadModule((PSZ)failure, sizeof(failure), (PCSZ)argv[1], &module) != 0 ||
        DosQueryProcAddr(module, 0, "JNI_CreateJavaVM", &entry) != 0 ||
        snapshot("before-create", base) != 0)
        return 3;
    /* Match the OS/2 launcher before initializing the VM on thread 1. */
    _control87(MCW_EM | RC_NEAR | PC_53, MCW_EM | MCW_RC | MCW_PC);
    if (((create_vm_fn)entry)(&vm, (void **)&env, &init) != JNI_OK ||
        snapshot("created", base) != 0)
        return 4;
    harness = (*env)->FindClass(env, "GuardContract");
    if (harness == NULL)
        return 5;
    run = (*env)->GetStaticMethodID(env, harness, "primordial", "(Ljava/lang/String;)V");
    library = (*env)->NewStringUTF(env, argv[3]);
    if (run == NULL || library == NULL)
        return 6;
    (*env)->CallStaticVoidMethod(env, harness, run, library);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionDescribe(env);
        return 7;
    }
    if (snapshot("after-java", base) != 0 ||
        (*vm)->DetachCurrentThread(vm) != JNI_OK ||
        (*vm)->GetEnv(vm, &current, JNI_VERSION_1_4) != JNI_EDETACHED ||
        snapshot("detached", base) != 0)
        return 8;
    if ((*vm)->DestroyJavaVM(vm) != JNI_OK || snapshot("destroyed", base) != 0)
        return 9;
    puts("PASS primordial JNI invocation");
    return 0;
}
