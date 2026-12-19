#define INCL_DOSMEMMGR
#define INCL_DOSMISC
#define INCL_DOSERRORS
#include <os2.h>
#include <stdint.h>
#include <stdio.h>
#include "modulos-f1.h"

static int check_rc(const char *step, APIRET actual, APIRET expected)
{
    printf("%s rc=%lu expected=%lu\n", step,
           (unsigned long)actual, (unsigned long)expected);
    return actual == expected;
}

static int check_pages(const char *step, PVOID address, ULONG bytes,
                       ULONG expected, ULONG mask)
{
    ULONG size = bytes;
    ULONG flags = 0;
    APIRET rc = DosQueryMem(address, &size, &flags);

    printf("%s rc=%lu bytes=%lu flags=%#lx expected=%#lx mask=%#lx\n",
           step, (unsigned long)rc, (unsigned long)size,
           (unsigned long)flags, (unsigned long)expected, (unsigned long)mask);
    return rc == NO_ERROR && size == bytes && (flags & mask) == expected;
}

static int release_object(PVOID object, ULONG size)
{
    uintptr_t address = (uintptr_t)object;
    ULONG span = size;
    ULONG flags = 0;
    APIRET rc = DosFreeMem(object);
    APIRET query_rc;

    if (rc != NO_ERROR)
        return check_rc("free", rc, NO_ERROR);

    query_rc = DosQueryMem((PVOID)address, &span, &flags);
    check_rc("free", rc, NO_ERROR);
    printf("after-free rc=%lu bytes=%lu flags=%#lx\n", (unsigned long)query_rc,
           (unsigned long)span, (unsigned long)flags);
    return query_rc == ERROR_INVALID_ADDRESS ||
           (query_rc == NO_ERROR && span == size && (flags & PAG_FREE));
}

int main(void)
{
    const ULONG writable = PAG_READ | PAG_WRITE;
    const ULONG state = PAG_COMMIT | PAG_FREE;
    const ULONG protection = state | writable;
    ULONG page_size = 0;
    PVOID object = NULL;
    unsigned char *base;
    volatile unsigned char *middle;
    APIRET rc;
    int passed = 0;

    rc = DosQuerySysInfo(QSV_PAGE_SIZE, QSV_PAGE_SIZE, &page_size,
                         sizeof(page_size));
    if (!check_rc("page-size", rc, NO_ERROR) || page_size < 2)
        return 1;
    printf("page-size bytes=%lu\n", (unsigned long)page_size);

    rc = DosAllocMem(&object, 2 * page_size + 1, writable);
    if (!check_rc("reserve", rc, NO_ERROR))
        return 1;
    base = object;
    middle = base + page_size;

    if (!check_pages("reserved-rounded", base, 3 * page_size, 0, state))
        goto cleanup;
    if (!check_rc("commit-middle",
                  DosSetMem(base + page_size, page_size, PAG_COMMIT | writable),
                  NO_ERROR))
        goto cleanup;
    if (!check_pages("committed-middle", base + page_size, page_size,
                     PAG_COMMIT | writable, protection))
        goto cleanup;

    middle[0] = 0x5a;
    middle[page_size - 1] = 0xa5;
    if (!check_rc("protect-middle-read",
                  DosSetMem(base + page_size, page_size, PAG_READ), NO_ERROR))
        goto cleanup;
    if (!check_pages("read-only-middle", base + page_size, page_size,
                     PAG_COMMIT | PAG_READ, protection))
        goto cleanup;
    if (!f1_modules("memory-read-only", NULL, 0))
        goto cleanup;
    if (middle[0] != 0x5a || middle[page_size - 1] != 0xa5) {
        puts("read-only-middle data mismatch");
        goto cleanup;
    }
    if (!check_pages("left-neighbor", base, page_size, 0, state) ||
        !check_pages("right-neighbor", base + 2 * page_size, page_size, 0, state))
        goto cleanup;

    if (!check_rc("restore-middle",
                  DosSetMem(base + page_size, page_size, writable), NO_ERROR))
        goto cleanup;
    if (!check_pages("writable-middle", base + page_size, page_size,
                     PAG_COMMIT | writable, protection))
        goto cleanup;
    middle[0] = 0xc3;
    if (middle[0] != 0xc3) {
        puts("writable-middle data mismatch");
        goto cleanup;
    }

    if (!check_rc("invalid-combined-flags",
                  DosSetMem(base + page_size, page_size,
                            PAG_COMMIT | PAG_DECOMMIT | writable),
                  ERROR_INVALID_PARAMETER))
        goto cleanup;
    if (!check_pages("after-invalid-flags", base + page_size, page_size,
                     PAG_COMMIT | writable, protection))
        goto cleanup;
    if (!check_rc("decommit-middle",
                  DosSetMem(base + page_size, page_size, PAG_DECOMMIT), NO_ERROR))
        goto cleanup;
    if (!check_pages("decommitted-middle", base + page_size, page_size, 0, state))
        goto cleanup;
    if (!check_rc("recommit-middle",
                  DosSetMem(base + page_size, page_size, PAG_COMMIT | writable),
                  NO_ERROR))
        goto cleanup;
    if (!check_pages("recommitted-middle", base + page_size, page_size,
                     PAG_COMMIT | writable, protection))
        goto cleanup;
    printf("recommitted-middle data=%#x,%#x\n",
           (unsigned)middle[0], (unsigned)middle[page_size - 1]);
    passed = middle[0] == 0 && middle[page_size - 1] == 0;

cleanup:
    if (!release_object(object, 3 * page_size))
        passed = 0;
    puts(passed ? "PASS F1-MEM basic" : "FAIL F1-MEM basic");
    return passed ? 0 : 1;
}
