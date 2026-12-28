#define INCL_DOSEXCEPTIONS
#define INCL_DOSERRORS
#define INCL_DOSMEMMGR
#define INCL_DOSMODULEMGR
#define INCL_DOSPROCESS
#include <os2wrap2.h>
#include <windows.h>
#include <jni.h>
#include <float.h>
#include <process.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#undef DosAllocMem
#undef DosExit
#undef DosFreeMem
#undef DosGetInfoBlocks
#undef DosQueryMem
#undef DosQueryModFromEIP
#undef DosQueryProcAddr
#undef DosRaiseException
#undef DosSetExceptionHandler
#undef DosSetMem
#undef DosUnsetExceptionHandler

extern USHORT WINAPI ODIN_ThreadEnterOdinContext(void *, BOOL);
extern void WINAPI ODIN_ThreadLeaveOdinContext(void *, USHORT);

enum { guard_bytes = 4096 };
enum { stack_scan_bytes = 16 * 1024 * 1024 };

static int query_stack_object(uintptr_t sp, uintptr_t *low, uintptr_t *high)
{
    const os2_ULONG outside = os2_PAG_FREE | os2_PAG_SHARED;
    uintptr_t page = sp & ~(uintptr_t)(guard_bytes - 1);
    os2_ULONG scanned;

    for (scanned = 0; scanned < stack_scan_bytes && page >= guard_bytes;
         scanned += guard_bytes, page -= guard_bytes) {
        os2_ULONG bytes = guard_bytes;
        os2_ULONG flags = 0;
        if (DosQueryMem((os2_PVOID)page, &bytes, &flags) != os2_NO_ERROR ||
            bytes != guard_bytes || (flags & outside))
            return 1;
        if (flags & os2_PAG_BASE)
            break;
    }
    if (scanned == stack_scan_bytes || page < guard_bytes ||
        page > UINTPTR_MAX - stack_scan_bytes)
        return 2;

    *low = page;
    while (page - *low < stack_scan_bytes) {
        const os2_ULONG remaining = stack_scan_bytes - (page - *low);
        os2_ULONG bytes = remaining;
        os2_ULONG flags = 0;
        os2_APIRET rc = DosQueryMem((os2_PVOID)page, &bytes, &flags);
        if (rc != os2_NO_ERROR) {
            bytes = guard_bytes;
            flags = 0;
            rc = DosQueryMem((os2_PVOID)page, &bytes, &flags);
        }
        if (page > sp && (rc == os2_ERROR_INVALID_ADDRESS ||
                          (rc == os2_NO_ERROR && (flags & (outside | os2_PAG_BASE))))) {
            *high = page;
            return 0;
        }
        if (rc != os2_NO_ERROR || bytes == 0 || bytes > remaining || bytes % guard_bytes != 0 ||
            (flags & outside) || ((flags & os2_PAG_BASE) && page != *low))
            return 3;
        page += bytes;
    }
    return 5;
}

static void print_stack_page(const char *name, uintptr_t address)
{
    os2_ULONG bytes = guard_bytes;
    os2_ULONG flags = 0;
    os2_APIRET rc = DosQueryMem((os2_PVOID)address, &bytes, &flags);
    printf(" %s=%p/rc%lu/flags0x%lx", name, (void *)address,
           (unsigned long)rc, (unsigned long)flags);
}

static int check_stack_bounds(const char *thread)
{
    MEMORY_BASIC_INFORMATION info;
    os2_PTIB tib = NULL;
    const uintptr_t sp = (uintptr_t)&info;
    uintptr_t native_low = 0, native_high = 0;
    uintptr_t odin_low, odin_high;
    int native_status;

    if (DosGetInfoBlocks(&tib, NULL) != os2_NO_ERROR || tib == NULL ||
        VirtualQuery(&info, &info, sizeof(info)) != sizeof(info))
        return 1;

    /* Match the existing HotSpot calculation, bounded for this probe. */
    odin_low = (uintptr_t)info.AllocationBase;
    odin_high = odin_low;
    if (odin_low == 0 || odin_low > sp || odin_low > UINTPTR_MAX - stack_scan_bytes)
        return 2;
    while (odin_high - odin_low < stack_scan_bytes) {
        if (info.RegionSize == 0 || info.RegionSize > stack_scan_bytes - (odin_high - odin_low))
            return 3;
        odin_high += info.RegionSize;
        if (VirtualQuery((void *)odin_high, &info, sizeof(info)) != sizeof(info))
            return 4;
        if ((uintptr_t)info.AllocationBase != odin_low)
            break;
    }
    if (sp >= odin_high || (uintptr_t)info.AllocationBase == odin_low)
        return 5;

    native_status = query_stack_object(sp, &native_low, &native_high);
    printf("Stack bounds %s tid=%lu sp=%p tib_top=%p tib_limit=%p native_status=%d",
           thread, (unsigned long)tib->tib_ptib2->tib2_ultid, (void *)sp,
           tib->tib_pstack, tib->tib_pstacklimit, native_status);
    print_stack_page("odin_low", odin_low);
    print_stack_page("odin_top_page", odin_high - guard_bytes);
    print_stack_page("odin_high", odin_high);
    if (native_status == 0) {
        print_stack_page("native_low", native_low);
        print_stack_page("native_top_page", native_high - guard_bytes);
        print_stack_page("native_high", native_high);
    }
    putchar('\n');
    fflush(stdout);
    return native_status == 0 && native_low == odin_low && native_high == odin_high ? 0 : 6;
}

JNIEXPORT jint JNICALL Java_GuardContract_stackBounds(JNIEnv *env, jclass type, jstring label)
{
    const char *thread = (*env)->GetStringUTFChars(env, label, NULL);
    int status;
    (void)type;
    if (thread == NULL)
        return 1;
    status = check_stack_bounds(thread);
    (*env)->ReleaseStringUTFChars(env, label, thread);
    return status;
}

enum stack_case { ordinary_stack, fixture_guard, committed_stack, changed_boundary };

struct attach_probe {
    JavaVM *vm;
    LONG status;
    jint red_pages;
    jint yellow_pages;
    enum stack_case scenario;
    jobject rejected_group;
    jclass work_class;
    jmethodID work;
    int use_bridge;
};

static DWORD WINAPI attached_stack_bounds(LPVOID arg)
{
    struct attach_probe *probe = (struct attach_probe *)arg;
    JavaVM *vm = probe->vm;
    JNIEnv *env = NULL;
    int before = check_stack_bounds("external-before-attach");
    int attached, after;

    if ((*vm)->AttachCurrentThread(vm, (void **)&env, NULL) != JNI_OK)
        return 1;
    attached = check_stack_bounds("external-attached");
    if ((*vm)->DetachCurrentThread(vm) != JNI_OK)
        return 2;
    after = check_stack_bounds("external-after-detach");
    InterlockedExchange(&probe->status, before || attached || after ? 3 : 0);
    return 0;
}

static int print_stack_zones(uintptr_t low, const struct attach_probe *probe,
                             os2_ULONG tid, int cycle, const char *phase)
{
    int page;
    const int zone_pages = probe->red_pages + probe->yellow_pages;
    const int prefix = probe->scenario == committed_stack ? 1 : 0;
    int status = 0;

    /* Include the first page above the zones as a comparison. */
    for (page = 0; page <= prefix + zone_pages; ++page) {
        const char *zone = page < prefix ? "system" : page < prefix + probe->red_pages ? "red" :
                           page < prefix + zone_pages ? "yellow" : "adjacent";
        const uintptr_t address = low + page * guard_bytes;
        os2_ULONG bytes = guard_bytes;
        os2_ULONG flags = 0;
        os2_APIRET rc = DosQueryMem((os2_PVOID)address, &bytes, &flags);
        MEMORY_BASIC_INFORMATION info;
        SIZE_T queried = VirtualQuery((void *)address, &info, sizeof(info));

        if (rc != os2_NO_ERROR || bytes != guard_bytes ||
            queried != sizeof(info) || (uintptr_t)info.AllocationBase != low)
            status = 1;
        printf("Stack zone tid=%lu cycle=%d phase=%s page=%d zone=%s address=%p"
               " rc=%lu bytes=%lu flags=0x%lx odin_state=0x%lx odin_protect=0x%lx\n",
               (unsigned long)tid, cycle, phase, page, zone, (void *)address,
               (unsigned long)rc, (unsigned long)bytes, (unsigned long)flags,
               queried == sizeof(info) ? (unsigned long)info.State : 0UL,
               queried == sizeof(info) ? (unsigned long)info.Protect : 0UL);
    }
    const uintptr_t top = (uintptr_t)&status & ~(uintptr_t)(guard_bytes - 1);
    uintptr_t cursor = low + (prefix + zone_pages + 1) * guard_bytes;
    while (cursor < top) {
        os2_ULONG bytes = top - cursor;
        os2_ULONG flags = 0;
        if (DosQueryMem((os2_PVOID)cursor, &bytes, &flags) != os2_NO_ERROR ||
            bytes == 0 || bytes > top - cursor || bytes % guard_bytes != 0 ||
            (flags & (os2_PAG_BASE | os2_PAG_FREE | os2_PAG_SHARED)))
            return 1;
        if (flags & os2_PAG_GUARD) {
            printf("Stack guard above zones tid=%lu cycle=%d phase=%s address=%p"
                   " bytes=%lu flags=0x%lx\n", (unsigned long)tid, cycle, phase,
                   (void *)cursor, (unsigned long)bytes, (unsigned long)flags);
        }
        cursor += bytes;
    }
    fflush(stdout);
    return status;
}

/* Use ordinary stack frames well above the pages being observed. */
static unsigned int __attribute__((noinline)) native_stack_work(unsigned int depth)
{
    volatile unsigned char buffer[1024];

    buffer[0] = (unsigned char)depth;
    buffer[sizeof(buffer) - 1] = (unsigned char)(2 * depth);
    unsigned int below = depth == 0 ? 0 : native_stack_work(depth - 1);
    return below + buffer[0] + buffer[sizeof(buffer) - 1];
}

static DWORD WINAPI attached_stack_lifecycle(LPVOID arg)
{
    struct attach_probe *probe = (struct attach_probe *)arg;
    JavaVM *vm = probe->vm;
    MEMORY_BASIC_INFORMATION info;
    const uintptr_t sp = (uintptr_t)&info;
    uintptr_t low = 0, high = 0;
    os2_PTIB tib = NULL;
    os2_ULONG tid;
    int cycle;
    int bad_snapshot = 0;

    if (DosGetInfoBlocks(&tib, NULL) != os2_NO_ERROR || tib == NULL ||
        tib->tib_ptib2 == NULL)
        return 1;
    tid = tib->tib_ptib2->tib2_ultid;
    if (query_stack_object(sp, &low, &high) != 0 ||
        VirtualQuery(&info, &info, sizeof(info)) != sizeof(info) ||
        (uintptr_t)info.AllocationBase != low ||
        sp - low < (probe->red_pages + probe->yellow_pages + 1) * guard_bytes +
                   64 * 1024U)
        return 2;

    if (probe->rejected_group != NULL) {
        JavaVMAttachArgs args = {JNI_VERSION_1_2, NULL, probe->rejected_group};
        for (cycle = 1; cycle <= 2; ++cycle) {
            JNIEnv *env = NULL;
            void *current = NULL;
            bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "before-failure");
            if ((*vm)->AttachCurrentThread(vm, (void **)&env, &args) != JNI_ERR ||
                (*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) != JNI_EDETACHED)
                return 19;
            bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "after-failure");
        }
    }

    if (probe->scenario == fixture_guard) {
        os2_PVOID page = (os2_PVOID)(low + probe->red_pages * guard_bytes);
        const os2_ULONG guard = os2_PAG_COMMIT | os2_PAG_GUARD;
        os2_ULONG length = guard_bytes;
        os2_ULONG flags = 0;
        if (DosQueryMem(page, &length, &flags) != os2_NO_ERROR || length != guard_bytes ||
             (flags & (os2_PAG_COMMIT | os2_PAG_GUARD | os2_PAG_FREE | os2_PAG_SHARED)) ||
             DosSetMem(page, guard_bytes, guard | os2_PAG_READ | os2_PAG_WRITE) != os2_NO_ERROR)
            return 10;
        length = guard_bytes;
        os2_ULONG original = 0;
        if (DosQueryMem(page, &length, &original) != os2_NO_ERROR ||
            length != guard_bytes || (original & guard) != guard)
            return 10;
        for (cycle = 1; cycle <= 2; ++cycle) {
            JNIEnv *env = NULL;
            void *current = NULL;
            bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "before");
            if ((*vm)->AttachCurrentThreadAsDaemon(vm, (void **)&env, NULL) != JNI_ERR ||
                (*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) != JNI_EDETACHED)
                return 11;
            bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "rejected");
            length = guard_bytes;
            if (DosQueryMem(page, &length, &flags) != os2_NO_ERROR ||
                length != guard_bytes || flags != original)
                return 11;
        }
        /* The stack owner releases this page at native thread exit. */
        if (bad_snapshot || native_stack_work(16) != 408)
            return 12;
        return 0;
    }

    volatile unsigned char *sample = NULL;
    if (probe->scenario == committed_stack) {
        os2_ULONG length = guard_bytes;
        os2_ULONG flags = 0;
        os2_PVOID page = (os2_PVOID)(low + guard_bytes);
        if (DosQueryMem(page, &length, &flags) != os2_NO_ERROR || length != guard_bytes ||
            flags != (os2_PAG_COMMIT | os2_PAG_READ | os2_PAG_WRITE))
            return 16;
        sample = (volatile unsigned char *)page;
        *sample = 0x5a;
    }

    const int cycles = probe->scenario == changed_boundary ? 1 : 3;
    for (cycle = 1; cycle <= cycles; ++cycle) {
        JNIEnv *env = NULL;
        void *current = NULL;
        if ((*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) != JNI_EDETACHED)
            return 3;
        bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "before");
        if ((*vm)->AttachCurrentThread(vm, (void **)&env, NULL) != JNI_OK)
            return 4;
        int attached = (*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) == JNI_OK &&
                       current == env;
        if (attached && probe->work != NULL) {
            (*env)->CallStaticVoidMethod(env, probe->work_class, probe->work);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionDescribe(env);
                (*env)->ExceptionClear(env);
                attached = 0;
            }
        }
        bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "attached");
        if (probe->scenario == changed_boundary) {
            os2_PVOID page = (os2_PVOID)(low + (probe->red_pages + probe->yellow_pages) * guard_bytes);
            os2_ULONG length = guard_bytes;
            os2_ULONG flags = 0;
            if (DosQueryMem(page, &length, &flags) != os2_NO_ERROR || length != guard_bytes ||
                (flags & (os2_PAG_COMMIT | os2_PAG_GUARD | os2_PAG_FREE | os2_PAG_SHARED)) ||
                DosSetMem(page, guard_bytes, os2_PAG_COMMIT | os2_PAG_GUARD |
                          os2_PAG_READ | os2_PAG_WRITE) != os2_NO_ERROR)
                return 17;
            bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "changed");
        }
        if ((*vm)->DetachCurrentThread(vm) != JNI_OK)
            return 5;
        bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "detached");
        if (!attached || (*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) != JNI_EDETACHED)
            return 6;
        if (native_stack_work(16) != 408 ||
            (*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) != JNI_EDETACHED)
            return 7;
        bad_snapshot |= print_stack_zones(low, probe, tid, cycle, "native-after");
        printf("PASS native execution after detach tid=%lu cycle=%d\n",
               (unsigned long)tid, cycle);
        if (sample != NULL) {
            os2_ULONG length = guard_bytes;
            os2_ULONG flags = 0;
            if (DosQueryMem((os2_PVOID)sample, &length, &flags) != os2_NO_ERROR ||
                flags != (os2_PAG_COMMIT | os2_PAG_READ | os2_PAG_WRITE) || *sample != 0x5a)
                return 18;
        }
    }
    return bad_snapshot ? 8 : 0;
}

static void _System committed_stack_lifecycle(os2_ULONG arg)
{
    struct attach_probe *probe = (struct attach_probe *)arg;
    os2_EXCEPTIONREGISTRATIONRECORD frame;
    memset(&frame, 0, sizeof(frame));
    USHORT selector = ODIN_ThreadEnterOdinContext(&frame, FALSE);
    DWORD status = 13;
    if (selector != 0) {
        status = attached_stack_lifecycle(probe);
        ODIN_ThreadLeaveOdinContext(&frame, selector);
    }
    InterlockedExchange(&probe->status, status);
}

static void libc_stack_lifecycle(void *arg)
{
    struct attach_probe *probe = (struct attach_probe *)arg;
    _control87(MCW_EM | RC_NEAR | PC_53, MCW_EM | MCW_RC | MCW_PC);
    if (probe->use_bridge) {
        committed_stack_lifecycle((os2_ULONG)arg);
    } else {
        InterlockedExchange(&probe->status, attached_stack_lifecycle(probe));
    }
}

static jint run_external_probe(JNIEnv *env, LPTHREAD_START_ROUTINE entry,
                               jint red_pages, jint yellow_pages, enum stack_case scenario,
                               jobject group, jclass worker_class, int use_bridge)
{
    JavaVM *vm = NULL;
    struct attach_probe *probe;
    HANDLE worker;
    LONG status;
    if ((*env)->GetJavaVM(env, &vm) != JNI_OK)
        return 1;
    probe = (struct attach_probe *)malloc(sizeof(*probe));
    if (probe == NULL)
        return 2;
    probe->vm = vm;
    probe->status = 5;
    probe->red_pages = red_pages;
    probe->yellow_pages = yellow_pages;
    probe->scenario = scenario;
    probe->rejected_group = NULL;
    probe->work_class = NULL;
    probe->work = NULL;
    probe->use_bridge = use_bridge;
    if (scenario == committed_stack) {
        /* IBM Toolkit BSEDOS.H defines STACK_COMMITTED as 2. */
        const os2_ULONG stack_committed = 2;
        os2_TID tid = 0;
        os2_APIRET rc;
        if (worker_class == NULL) {
            rc = DosCreateThread(&tid, committed_stack_lifecycle,
                                 (os2_ULONG)probe, stack_committed, 256 * 1024);
            if (rc != os2_NO_ERROR) {
                free(probe);
                return 14;
            }
        } else {
            probe->work = (*env)->GetStaticMethodID(env, worker_class, "nativeWorkerBody", "()V");
            if (probe->work == NULL) {
                free(probe);
                return 21;
            }
            probe->work_class = (*env)->NewGlobalRef(env, worker_class);
            if (probe->work_class == NULL) {
                free(probe);
                return 21;
            }
            int id = _beginthread(libc_stack_lifecycle, NULL, 256 * 1024, probe);
            if (id == -1) {
                (*env)->DeleteGlobalRef(env, probe->work_class);
                free(probe);
                return 14;
            }
            tid = (os2_TID)id;
        }
        rc = DosWaitThread(&tid, DCWW_WAIT);
        if (rc != os2_NO_ERROR && rc != os2_ERROR_INVALID_THREADID)
            return 15;
        status = InterlockedCompareExchange(&probe->status, 0, 0);
        (*env)->DeleteGlobalRef(env, probe->work_class);
        free(probe);
        return (jint)status;
    }
    if (group != NULL) {
        probe->rejected_group = (*env)->NewGlobalRef(env, group);
        if (probe->rejected_group == NULL) {
            free(probe);
            return 20;
        }
    }
    worker = CreateThread(NULL, 256 * 1024, entry, probe, 0, NULL);
    if (!worker) {
        (*env)->DeleteGlobalRef(env, probe->rejected_group);
        free(probe);
        return 2;
    }
    if (WaitForSingleObject(worker, 10000) != WAIT_OBJECT_0) {
        /* The worker may still use the probe until the process exits. */
        CloseHandle(worker);
        return 4;
    }
    CloseHandle(worker);
    status = InterlockedCompareExchange(&probe->status, 0, 0);
    (*env)->DeleteGlobalRef(env, probe->rejected_group);
    free(probe);
    return (jint)status;
}

static DWORD WINAPI attached_stack_lifecycle_entry(LPVOID arg)
{
    struct attach_probe *probe = (struct attach_probe *)arg;
    DWORD status = attached_stack_lifecycle(arg);
    InterlockedExchange(&probe->status, status);
    return 0;
}

JNIEXPORT jint JNICALL Java_GuardContract_attachedStackBounds(JNIEnv *env, jclass type)
{
    (void)type;
    return run_external_probe(env, attached_stack_bounds, 0, 0, ordinary_stack, NULL, NULL, 0);
}

JNIEXPORT jint JNICALL Java_GuardContract_attachedStackLifecycle(JNIEnv *env, jclass type,
                                                                jint red_pages, jint yellow_pages)
{
    (void)type;
    if (red_pages < 1 || red_pages > 16 || yellow_pages < 1 || yellow_pages > 16)
        return 9;
    return run_external_probe(env, attached_stack_lifecycle_entry, red_pages, yellow_pages,
                              ordinary_stack, NULL, NULL, 0);
}

JNIEXPORT jint JNICALL Java_GuardContract_existingStackGuard(JNIEnv *env, jclass type)
{
    (void)type;
    return run_external_probe(env, attached_stack_lifecycle_entry, 1, 2, fixture_guard,
                              NULL, NULL, 0);
}

JNIEXPORT jint JNICALL Java_GuardContract_committedStackLifecycle(JNIEnv *env, jclass type)
{
    (void)type;
    return run_external_probe(env, NULL, 1, 2, committed_stack, NULL, NULL, 1);
}

JNIEXPORT jint JNICALL Java_GuardContract_changedStackBoundary(JNIEnv *env, jclass type)
{
    (void)type;
    return run_external_probe(env, attached_stack_lifecycle_entry, 1, 2, changed_boundary,
                              NULL, NULL, 0);
}

JNIEXPORT jint JNICALL Java_GuardContract_failedAttach(JNIEnv *env, jclass type, jobject group)
{
    (void)type;
    return run_external_probe(env, attached_stack_lifecycle_entry, 1, 2, ordinary_stack,
                              group, NULL, 0);
}

JNIEXPORT jint JNICALL Java_GuardContract_klibcStackLifecycle(JNIEnv *env, jclass type,
                                                            jboolean use_bridge)
{
    return run_external_probe(env, NULL, 1, 2, committed_stack, NULL, type, use_bridge);
}

JNIEXPORT jboolean JNICALL Java_GuardContract_nativeWorkerPriority(JNIEnv *env, jclass type,
                                                                  jboolean above_normal)
{
    os2_PTIB tib = NULL;
    const int expected = above_normal ? THREAD_PRIORITY_ABOVE_NORMAL : THREAD_PRIORITY_BELOW_NORMAL;
    const char *native = getenv("OPENJDK_OS2_NATIVE_JAVA_THREADS");
    int observed;
    (void)env;
    (void)type;
    if (DosGetInfoBlocks(&tib, NULL) != os2_NO_ERROR || tib == NULL || tib->tib_ptib2 == NULL)
        return JNI_FALSE;
    if (native != NULL && strcmp(native, "1") == 0) {
        const unsigned long dos_priority = tib->tib_ptib2->tib2_ulpri & 0xffffUL;
        const unsigned long expected_priority = 0x0200UL | (above_normal ? 15 : 0);
        printf("kLIBC live priority expected=0x%lx dos=0x%lx\n", expected_priority, dos_priority);
        return dos_priority == expected_priority ? JNI_TRUE : JNI_FALSE;
    }
    observed = GetThreadPriority(GetCurrentThread());
    printf("kLIBC live priority expected=%d odin=%d dos=0x%lx\n", expected, observed,
           (unsigned long)tib->tib_ptib2->tib2_ulpri);
    return observed == expected ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL Java_GuardContract_ordinaryWorkerLayout(JNIEnv *env, jclass type,
                                                               jint priority_level)
{
    os2_PTIB tib = NULL;
    uintptr_t low = 0, high = 0;
    unsigned index;
    const os2_ULONG committed = os2_PAG_COMMIT | os2_PAG_READ | os2_PAG_WRITE;
    const os2_ULONG wanted = committed | os2_PAG_GUARD;
    (void)env;
    (void)type;
    if (DosGetInfoBlocks(&tib, NULL) != os2_NO_ERROR || tib == NULL || tib->tib_ptib2 == NULL ||
        query_stack_object((uintptr_t)&tib, &low, &high) != 0 ||
        high - low < 5 * guard_bytes)
        return 1;
    for (index = 0; index < 5; ++index) {
        os2_ULONG bytes = guard_bytes;
        os2_ULONG flags = 0;
        const os2_ULONG expected = index < 4 ? wanted : committed;
        if (DosQueryMem((os2_PVOID)(low + index * guard_bytes), &bytes, &flags) != os2_NO_ERROR ||
            (flags & wanted) != expected)
            return 2 + index;
    }
    printf("Ordinary worker tid=%lu stack=%lu native-priority=0x%lx\n",
           (unsigned long)tib->tib_ptib2->tib2_ultid, (unsigned long)(high - low),
           (unsigned long)tib->tib_ptib2->tib2_ulpri);
    fflush(stdout);
    return (tib->tib_ptib2->tib2_ulpri & 0xffff) == (0x0200U | (unsigned)priority_level) ? 0 : 7;
}

JNIEXPORT jboolean JNICALL Java_GuardContract_checkInterruptEvent(JNIEnv *env, jclass type,
                                                                  jboolean expected)
{
    typedef void * (JNICALL *get_interrupt_event)(void);
    os2_HMODULE jvm;
    os2_PFN entry;
    os2_ULONG object, offset;
    char module[os2_CCHMAXPATH];
    (void)type;
    os2_APIRET rc = DosQueryModFromEIP(&jvm, &object, sizeof(module), module, &offset,
                                     (os2_ULONG)(uintptr_t)(*env)->GetVersion);
    if (rc != os2_NO_ERROR) {
        fprintf(stderr, "JVM module lookup returned %lu\n", (unsigned long)rc);
        return JNI_FALSE;
    }
    rc = DosQueryProcAddr(jvm, 0, "JVM_GetThreadInterruptEvent", &entry);
    if (rc != os2_NO_ERROR) {
        fprintf(stderr, "JVM interrupt event export lookup returned %lu\n", (unsigned long)rc);
        return JNI_FALSE;
    }
    int present = ((get_interrupt_event)entry)() != NULL;
    printf("Ordinary Java worker mirror present=%d\n", present);
    fflush(stdout);
    return present == (expected != JNI_FALSE) ? JNI_TRUE : JNI_FALSE;
}

typedef struct GuardHandler {
    os2_EXCEPTIONREGISTRATIONRECORD registration;
    volatile unsigned char *page;
    volatile os2_ULONG hits;
    volatile os2_ULONG passed;
    struct GuardHandler *outer;
    os2_CONTEXTRECORD forwarded;
    volatile os2_ULONG context_verified;
} GuardHandler;

static os2_ULONG _System handle_guard(os2_PEXCEPTIONREPORTRECORD report,
                                     os2_PEXCEPTIONREGISTRATIONRECORD registration,
                                     os2_PCONTEXTRECORD context, os2_PVOID dispatcher)
{
    GuardHandler *handler = (GuardHandler *)registration;
    (void)dispatcher;
    if (report->ExceptionNum != os2_XCPT_GUARD_PAGE_VIOLATION ||
        report->fHandlerFlags != 0 || report->cParameters < 2 ||
        report->ExceptionInfo[0] != os2_XCPT_WRITE_ACCESS ||
        (context->ContextFlags & os2_CONTEXT_CONTROL) != os2_CONTEXT_CONTROL)
        return os2_XCPT_CONTINUE_SEARCH;
    if (report->ExceptionInfo[1] != (os2_ULONG)handler->page) {
        if (handler->outer != NULL &&
            report->ExceptionInfo[1] == (os2_ULONG)handler->outer->page) {
            memcpy(&handler->outer->forwarded, context, sizeof(*context));
        }
        ++handler->passed;
        return os2_XCPT_CONTINUE_SEARCH;
    }

    if (handler->hits == 0 && handler->outer == NULL &&
        memcmp(&handler->forwarded, context, sizeof(*context)) == 0) {
        ++handler->context_verified;
    }
    ++handler->hits;
    return os2_XCPT_CONTINUE_EXECUTION;
}

static int arm_and_write(volatile unsigned char *page, unsigned char value)
{
    if (DosSetMem((os2_PVOID)page, guard_bytes,
                  os2_PAG_READ | os2_PAG_WRITE | os2_PAG_GUARD) != os2_NO_ERROR)
        return 0;
    *page = value;
    return *page == value;
}

static int __attribute__((noinline)) run_owned(GuardHandler *outer, os2_PTIB tib,
                                               volatile unsigned char *page)
{
    GuardHandler inner = {
        .registration = {NULL, handle_guard}, .page = page, .outer = outer
    };
    int passed;

    if (DosSetExceptionHandler(&inner.registration) != os2_NO_ERROR)
        return 0;
    passed = tib->tib_pexchain == &inner.registration &&
             arm_and_write(page, 0x31) && inner.hits == 1 &&
             arm_and_write(page, 0x32) && inner.hits == 2 &&
             arm_and_write(outer->page, 0x23) && inner.passed == 1 &&
             outer->hits == 1 && outer->context_verified == 1;
    if (DosUnsetExceptionHandler(&inner.registration) != os2_NO_ERROR ||
        tib->tib_pexchain != &outer->registration)
        DosExit(EXIT_PROCESS, 4);
    return passed;
}

JNIEXPORT jint JNICALL Java_GuardContract_probe(JNIEnv *env, jclass type)
{
    GuardHandler outer = {.registration = {NULL, handle_guard}};
    os2_PVOID pages = NULL;
    os2_PVOID previous;
    os2_PTIB tib;
    os2_PPIB pib;
    int passed;
    (void)env;
    (void)type;

    if (DosGetInfoBlocks(&tib, &pib) != os2_NO_ERROR)
        return 1;
    if (DosAllocMem(&pages, 2 * guard_bytes,
                    os2_PAG_COMMIT | os2_PAG_READ | os2_PAG_WRITE) != os2_NO_ERROR)
        return 2;
    previous = tib->tib_pexchain;
    outer.page = (volatile unsigned char *)pages + guard_bytes;
    if (DosSetExceptionHandler(&outer.registration) != os2_NO_ERROR) {
        DosFreeMem(pages);
        return 3;
    }
    passed = tib->tib_pexchain == &outer.registration &&
             run_owned(&outer, tib, (volatile unsigned char *)pages) &&
             arm_and_write(outer.page, 0x24) && outer.hits == 2 && outer.passed == 0;
    if (DosUnsetExceptionHandler(&outer.registration) != os2_NO_ERROR ||
        tib->tib_pexchain != previous)
        DosExit(EXIT_PROCESS, 4);
    if (DosFreeMem(pages) != os2_NO_ERROR)
        return 5;
    return passed ? 0 : 6;
}

/* The instrumented VM uses this customer exception to identify the private
 * guard page that its lower observer must handle. */
JNIEXPORT jint JNICALL Java_GuardContract_relay(JNIEnv *env, jclass type)
{
    os2_PVOID page = NULL;
    os2_EXCEPTIONREPORTRECORD report = {
        .ExceptionNum = os2_XCPT_CUSTOMER_CODE | 0x71UL, .cParameters = 1
    };
    int passed;
    (void)env;
    (void)type;

    if (DosAllocMem(&page, guard_bytes,
                    os2_PAG_COMMIT | os2_PAG_READ | os2_PAG_WRITE) != os2_NO_ERROR)
        return 1;
    report.ExceptionInfo[0] = (os2_ULONG)page;
    passed = DosRaiseException(&report) == os2_NO_ERROR &&
             arm_and_write((volatile unsigned char *)page, 0x71);
    return DosFreeMem(page) == os2_NO_ERROR && passed ? 0 : 2;
}

JNIEXPORT void JNICALL Java_GuardContract_fault(JNIEnv *env, jclass type, jboolean red)
{
    volatile unsigned char *page;
    os2_ULONG bytes = guard_bytes;
    os2_ULONG flags;
    os2_PVOID memory;
    (void)env;
    (void)type;

    if (red) {
        MEMORY_BASIC_INFORMATION stack;
        os2_APIRET rc;
        const os2_ULONG protection = os2_PAG_COMMIT | os2_PAG_GUARD | os2_PAG_WRITE;

        /* HotSpot derives its stack reservation limit from this allocation base. */
        if (VirtualQuery(&stack, &stack, sizeof(stack)) != sizeof(stack) ||
            stack.AllocationBase == NULL ||
            (uintptr_t)stack.AllocationBase >= (uintptr_t)&stack) {
            fprintf(stderr, "Red-zone fixture could not locate the stack reservation base\n");
            return;
        }

        page = (volatile unsigned char *)stack.AllocationBase;
        flags = 0;
        rc = DosQueryMem((os2_PVOID)page, &bytes, &flags);
        if (rc != os2_NO_ERROR || bytes < guard_bytes || (flags & protection) != protection) {
            fprintf(stderr, "Red-zone fixture found no armed writable guard at %p (rc=%lu, flags=0x%lx)\n",
                    (void *)page, (unsigned long)rc, (unsigned long)flags);
            return;
        }
    } else {
        if (DosAllocMem(&memory, guard_bytes, os2_PAG_COMMIT | os2_PAG_READ) != os2_NO_ERROR)
            return;
        page = (volatile unsigned char *)memory;
    }
    fprintf(stderr, "Triggering %s at %p\n", red ? "red zone" : "access violation",
            (void *)page);
    fflush(stderr);
    *page = 0x42;
    if (!red)
        DosFreeMem((os2_PVOID)page);
}
