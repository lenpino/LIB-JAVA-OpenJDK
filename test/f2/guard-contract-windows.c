#include <windows.h>
#include <jni.h>
#include <stdio.h>

struct attach_probe {
    JavaVM *vm;
    jint red_pages;
    jint yellow_pages;
};

static int print_stack_zones(const struct attach_probe *probe, ULONG_PTR low,
                             DWORD page_size, DWORD tid, int cycle, const char *phase)
{
    const int zone_pages = probe->red_pages + probe->yellow_pages;
    const ULONG_PTR end = low + (zone_pages + 1) * page_size;
    ULONG_PTR address;
    MEMORY_BASIC_INFORMATION info;
    int page;

    for (page = 0; page <= zone_pages; ++page) {
        const char *zone = page < probe->red_pages ? "red" :
                           page < zone_pages ? "yellow" : "adjacent";
        address = low + page * page_size;
        if (VirtualQuery((void *)address, &info, sizeof(info)) != sizeof(info) ||
            (ULONG_PTR)info.AllocationBase != low)
            return 1;
        printf("Stack zone tid=%lu cycle=%d phase=%s page=%d zone=%s address=%p"
               " win_state=0x%lx win_protect=0x%lx\n",
               (unsigned long)tid, cycle, phase, page, zone, (void *)address,
               (unsigned long)info.State, (unsigned long)info.Protect);
    }

    /* Also observe the stack-growth guard outside HotSpot's range. */
    for (address = end; address - low < 16 * 1024 * 1024; address += info.RegionSize) {
        if (VirtualQuery((void *)address, &info, sizeof(info)) != sizeof(info))
            return 1;
        if ((ULONG_PTR)info.AllocationBase != low) {
            fflush(stdout);
            return 0;
        }
        if ((ULONG_PTR)info.BaseAddress != address || info.RegionSize == 0 ||
            info.RegionSize > 16 * 1024 * 1024 - (address - low))
            return 1;
        if (info.State == MEM_COMMIT && (info.Protect & PAGE_GUARD)) {
            printf("Stack guard above zones tid=%lu cycle=%d phase=%s address=%p"
                   " pages=%lu win_protect=0x%lx\n",
                   (unsigned long)tid, cycle, phase, (void *)address,
                   (unsigned long)(info.RegionSize / page_size),
                   (unsigned long)info.Protect);
        }
    }
    return 1;
}

static __declspec(noinline) unsigned int native_stack_work(unsigned int depth)
{
    volatile unsigned char buffer[1024];
    unsigned int below;

    buffer[0] = (unsigned char)depth;
    buffer[sizeof(buffer) - 1] = (unsigned char)(2 * depth);
    below = depth == 0 ? 0 : native_stack_work(depth - 1);
    return below + buffer[0] + buffer[sizeof(buffer) - 1];
}

static DWORD WINAPI attached_stack_lifecycle(LPVOID arg)
{
    struct attach_probe probe = *(struct attach_probe *)arg;
    JavaVM *vm = probe.vm;
    MEMORY_BASIC_INFORMATION info;
    SYSTEM_INFO system_info;
    const ULONG_PTR sp = (ULONG_PTR)&info;
    const DWORD tid = GetCurrentThreadId();
    ULONG_PTR low;
    DWORD page_size;
    int cycle;
    int bad_snapshot = 0;

    HeapFree(GetProcessHeap(), 0, arg);
    GetSystemInfo(&system_info);
    page_size = system_info.dwPageSize;
    if (page_size == 0 || VirtualQuery(&info, &info, sizeof(info)) != sizeof(info))
        return 1;

    low = (ULONG_PTR)info.AllocationBase;
    if (low == 0 || low >= sp || low > ~(ULONG_PTR)0 - 16 * 1024 * 1024 ||
        sp - low < (probe.red_pages + probe.yellow_pages + 1) * (ULONG_PTR)page_size +
                   64 * 1024)
        return 2;

    for (cycle = 1; cycle <= 3; ++cycle) {
        JNIEnv *env = NULL;
        void *current = NULL;
        int attached;

        if ((*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) != JNI_EDETACHED)
            return 3;
        bad_snapshot |= print_stack_zones(&probe, low, page_size, tid, cycle, "before");
        if ((*vm)->AttachCurrentThread(vm, (void **)&env, NULL) != JNI_OK)
            return 4;
        attached = (*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) == JNI_OK && current == env;
        bad_snapshot |= print_stack_zones(&probe, low, page_size, tid, cycle, "attached");
        if ((*vm)->DetachCurrentThread(vm) != JNI_OK)
            return 5;
        bad_snapshot |= print_stack_zones(&probe, low, page_size, tid, cycle, "detached");
        if (!attached || (*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) != JNI_EDETACHED)
            return 6;
        if (native_stack_work(16) != 408 ||
            (*vm)->GetEnv(vm, &current, JNI_VERSION_1_2) != JNI_EDETACHED)
            return 7;
        bad_snapshot |= print_stack_zones(&probe, low, page_size, tid, cycle, "native-after");
        printf("PASS native execution after detach tid=%lu cycle=%d\n",
               (unsigned long)tid, cycle);
    }
    return bad_snapshot ? 8 : 0;
}

JNIEXPORT jint JNICALL Java_GuardContract_attachedStackLifecycle(JNIEnv *env, jclass type,
                                                                jint red_pages, jint yellow_pages)
{
    JavaVM *vm;
    struct attach_probe *probe;
    HANDLE worker;
    DWORD status;

    (void)type;
    if (red_pages < 1 || red_pages > 16 || yellow_pages < 1 || yellow_pages > 16)
        return 9;
    if ((*env)->GetJavaVM(env, &vm) != JNI_OK)
        return 10;
    probe = HeapAlloc(GetProcessHeap(), 0, sizeof(*probe));
    if (probe == NULL)
        return 11;
    probe->vm = vm;
    probe->red_pages = red_pages;
    probe->yellow_pages = yellow_pages;
    worker = CreateThread(NULL, 256 * 1024, attached_stack_lifecycle, probe, 0, NULL);
    if (worker == NULL) {
        HeapFree(GetProcessHeap(), 0, probe);
        return 12;
    }
    if (WaitForSingleObject(worker, 10000) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(worker, &status))
        status = 13;
    CloseHandle(worker);
    return (jint)status;
}
