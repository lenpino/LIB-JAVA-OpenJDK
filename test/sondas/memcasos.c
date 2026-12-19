#define INCL_DOSMEMMGR
#define INCL_DOSMISC
#define INCL_DOSEXCEPTIONS
#define INCL_DOSERRORS
#define INCL_EXAPIS
#include <os2.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "modulos-f1.h"

static const ULONG writable = PAG_READ | PAG_WRITE;
static void *volatile fault_page;
static volatile ULONG fault_access;
static volatile ULONG fault_count;
static volatile ULONG fault_result;
static volatile ULONG fault_number;
static volatile ULONG fault_ip;
static volatile uintptr_t fault_address;
static ULONG page_size;

static int checked(const char *step, APIRET rc)
{
    printf("%s rc=%lu\n", step, (unsigned long)rc);
    return rc == NO_ERROR;
}

static int placement(void)
{
    PVOID low = NULL;
    PVOID high = NULL;
    ULONG max_high = 0;
    int passed = 1;

    if (!checked("max-high-private",
                 DosQuerySysInfo(QSV_MAXHPRMEM, QSV_MAXHPRMEM, &max_high,
                                 sizeof(max_high))))
        return 1;
    printf("max-high-private bytes=%lu\n", (unsigned long)max_high);
    if (!checked("reserve-default", DosAllocMem(&low, page_size, writable)))
        return 1;
    if (!checked("reserve-any", DosAllocMem(&high, page_size, writable | OBJ_ANY))) {
        checked("free-default", DosFreeMem(low));
        return 1;
    }
    printf("placement default=%p any=%p\n", low, high);
    passed = (uintptr_t)high >= 512UL * 1024UL * 1024UL;

    if (!checked("commit-any", DosSetMem(high, page_size, PAG_COMMIT | writable)))
        passed = 0;
    else {
        volatile unsigned char *byte = high;
        *byte = 0xa7;
        if (*byte != 0xa7)
            passed = 0;
    }
    if (passed && !f1_modules("memory-high", NULL, 0))
        passed = 0;
    if (!checked("free-any", DosFreeMem(high)))
        passed = 0;
    if (!checked("free-default", DosFreeMem(low)))
        passed = 0;
    return passed ? 0 : 1;
}

static int exact_address(void)
{
    PVOID object = NULL;
    uintptr_t requested;
    PVOID result;
    APIRET rc;
    int occupied_rejected;
    int exact;

    if (!checked("reserve-address-control", DosAllocMem(&object, page_size,
                                                        PAG_COMMIT | writable)))
        return 1;

    requested = (uintptr_t)object;
    result = object;
    *(volatile unsigned char *)object = 0x6d;
    rc = DosAllocMemEx(&result, page_size, writable | OBJ_LOCATION);
    printf("exact-occupied rc=%lu requested=%p returned=%p\n",
           (unsigned long)rc, (void *)requested, result);
    occupied_rejected = rc != NO_ERROR && *(volatile unsigned char *)object == 0x6d;
    if (rc == NO_ERROR && result != object &&
        !checked("free-unexpected-object", DosFreeMemEx(result)))
        return 1;
    if (!checked("free-address-control", DosFreeMem(object)))
        return 1;

    result = (PVOID)requested;
    rc = DosAllocMemEx(&result, page_size, writable | OBJ_LOCATION);
    printf("exact-released rc=%lu requested=%p returned=%p\n",
           (unsigned long)rc, (void *)requested, result);
    if (rc != NO_ERROR)
        return 1;
    exact = (uintptr_t)result == requested && f1_modules("memory-exact", NULL, 0);
    if (!checked("free-exact", DosFreeMemEx(result)))
        return 1;
    return occupied_rejected && exact ? 0 : 1;
}

static ULONG APIENTRY observe_access(PEXCEPTIONREPORTRECORD report,
                                     PEXCEPTIONREGISTRATIONRECORD registration,
                                     PCONTEXTRECORD context, PVOID unused)
{
    (void)registration;
    (void)unused;
    if (!fault_page || fault_count != 0 ||
        report->ExceptionNum != XCPT_ACCESS_VIOLATION ||
        report->cParameters < 2 || report->ExceptionInfo[0] != fault_access ||
        report->ExceptionInfo[1] != (uintptr_t)fault_page)
        return XCPT_CONTINUE_SEARCH;

    fault_count = 1;
    fault_number = report->ExceptionNum;
    fault_address = report->ExceptionInfo[1];
    fault_ip = (context->ContextFlags & CONTEXT_CONTROL) ? context->ctx_RegEip : 0;
    fault_result = DosSetMem(fault_page, page_size,
                             writable | (fault_access == XCPT_READ_ACCESS
                                         ? PAG_COMMIT : 0));
    return fault_result == NO_ERROR ? XCPT_CONTINUE_EXECUTION : XCPT_CONTINUE_SEARCH;
}

static int protected_access(ULONG access)
{
    EXCEPTIONREGISTRATIONRECORD registration = {NULL, observe_access};
    PVOID object = NULL;
    volatile unsigned char *byte;
    int iteration;
    int passed = 1;

    if (!checked("reserve-fault-control", DosAllocMem(&object, page_size,
                                                      PAG_COMMIT | writable)))
        return 1;
    byte = object;
    if (!checked("register-handler", DosSetExceptionHandler(&registration))) {
        checked("free-fault-control", DosFreeMem(object));
        return 1;
    }

    for (iteration = 1; iteration <= 2; ++iteration) {
        ULONG flags = access == XCPT_WRITE_ACCESS ? PAG_READ : PAG_DECOMMIT;
        unsigned char value = 0;

        *byte = 0x6d;
        if (!checked("restrict-page", DosSetMem(object, page_size, flags))) {
            passed = 0;
            break;
        }
        fault_access = access;
        fault_count = 0;
        fault_page = object;
        if (access == XCPT_WRITE_ACCESS) {
            *byte = 0xa7;
            value = *byte;
        } else {
            value = *byte;
        }
        fault_page = NULL;
        printf("fault iteration=%d access=%lu count=%lu code=%#lx address=%p ip=%#lx repair=%lu value=%#x\n",
               iteration, (unsigned long)access, (unsigned long)fault_count,
               (unsigned long)fault_number, (void *)fault_address,
               (unsigned long)fault_ip, (unsigned long)fault_result, (unsigned)value);
        if (fault_count != 1 || fault_ip == 0 || fault_result != NO_ERROR ||
            value != (access == XCPT_WRITE_ACCESS ? 0xa7 : 0)) {
            passed = 0;
            break;
        }
    }
    if (!checked("unregister-handler", DosUnsetExceptionHandler(&registration)))
        return 1;
    if (!checked("free-fault-control", DosFreeMem(object)))
        passed = 0;
    return passed ? 0 : 1;
}

int main(int argc, char **argv)
{
    int result;

    if (argc != 2) {
        fputs("Usage: memcasos placement|exact|write|read\n", stderr);
        return 2;
    }
    if (!checked("page-size", DosQuerySysInfo(QSV_PAGE_SIZE, QSV_PAGE_SIZE, &page_size,
                                              sizeof(page_size))))
        return 1;
    if (strcmp(argv[1], "placement") == 0)
        result = placement();
    else if (strcmp(argv[1], "exact") == 0)
        result = exact_address();
    else if (strcmp(argv[1], "write") == 0)
        result = protected_access(XCPT_WRITE_ACCESS);
    else if (strcmp(argv[1], "read") == 0)
        result = protected_access(XCPT_READ_ACCESS);
    else
        return 2;
    printf("%s F1-MEM %s\n", result ? "FAIL" : "PASS", argv[1]);
    return result;
}
