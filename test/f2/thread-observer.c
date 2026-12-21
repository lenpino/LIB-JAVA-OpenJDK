#include <windows.h>
#include <odinlx.h>

static LONG attached;
static LONG detached;
static HINSTANCE registration;

static BOOL WINAPI observe(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void)instance;
    (void)reserved;
    if (reason == DLL_THREAD_ATTACH)
        InterlockedIncrement(&attached);
    if (reason == DLL_THREAD_DETACH)
        InterlockedIncrement(&detached);
    return TRUE;
}

int _System ObserverRegister(unsigned long module)
{
    registration = (HINSTANCE)RegisterLxDll((HINSTANCE)module, observe, NULL,
                                 ODINNT_MAJOR_VERSION, ODINNT_MINOR_VERSION,
                                 IMAGE_SUBSYSTEM_WINDOWS_CUI);
    return registration != 0;
}

void _System ObserverRead(long *attach_count, long *detach_count)
{
    *attach_count = attached;
    *detach_count = detached;
}

void _System ObserverUnregister(void)
{
    UnregisterLxDll(registration);
}
