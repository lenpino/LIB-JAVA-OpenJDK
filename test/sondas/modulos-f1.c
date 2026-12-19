#define INCL_DOSPROCESS
#define INCL_DOSPROFILE
#define INCL_DOSMODULEMGR
#include <os2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "modulos-f1.h"

#define SNAPSHOT_SIZE (2U * 1024U * 1024U)
#define HANDLE_COUNT 65536U

static QSLREC *records[HANDLE_COUNT];
static unsigned char visited[HANDLE_COUNT];
static USHORT queue[HANDLE_COUNT];

static int contains(const void *buffer, const void *item, size_t size)
{
    uintptr_t base = (uintptr_t)buffer;
    uintptr_t address = (uintptr_t)item;
    return address >= base && size <= SNAPSHOT_SIZE &&
           address - base <= SNAPSHOT_SIZE - size;
}

static void enqueue(USHORT handle, size_t *count)
{
    if (!visited[handle]) {
        visited[handle] = 1;
        queue[(*count)++] = handle;
    }
}

/* Follow the process and module records as in the F0 module inventory. */
static int collect(void *buffer, PID pid, const char *stage,
                   const char *fixture_name, int expected_fixture)
{
    QSPTRREC *snapshot = buffer;
    QSPREC *process = snapshot->pProcRec;
    QSLREC *module;
    size_t count = 0;
    size_t index;
    int fixture = 0;

    if (!contains(buffer, process, sizeof(*process)) || process->pid != pid ||
        (process->cLib && !contains(buffer, process->pLibRec,
                                    process->cLib * sizeof(USHORT))))
        return 0;
    memset(records, 0, sizeof(records));
    memset(visited, 0, sizeof(visited));
    for (module = snapshot->pLibRec; module; module = (QSLREC *)module->pNextRec) {
        if (!contains(buffer, module, sizeof(*module)) || records[module->hmte])
            return 0;
        records[module->hmte] = module;
    }
    enqueue(process->hMte, &count);
    for (index = 0; index < process->cLib; ++index)
        enqueue(process->pLibRec[index], &count);
    for (index = 0; index < count; ++index) {
        USHORT handle = queue[index];
        char path[CCHMAXPATH];
        const char *base;
        const USHORT *imports;
        size_t edge;

        module = records[handle];
        if (!module || DosQueryModuleName(handle, sizeof(path), path) != 0) {
            printf("module-unresolved %s %04x\n", stage, (unsigned)handle);
            return 0;
        }
        printf("module %s %s\n", stage, path);
        base = strrchr(path, '\\');
        if (fixture_name && strcasecmp(base ? base + 1 : path, fixture_name) == 0)
            fixture = 1;
        imports = (const USHORT *)(module + 1);
        if (!contains(buffer, imports, module->ctImpMod * sizeof(*imports)))
            return 0;
        for (edge = 0; edge < module->ctImpMod; ++edge) {
            if (imports[edge])
                enqueue(imports[edge], &count);
        }
    }
    if (!fixture_name) {
        printf("snapshot %s modules=%lu\n", stage, (unsigned long)count);
        return 1;
    }
    printf("snapshot %s modules=%lu fixture=%d expected=%d\n",
           stage, (unsigned long)count, fixture, expected_fixture);
    return fixture == expected_fixture;
}

int f1_modules(const char *stage, const char *fixture_name, int expected_fixture)
{
    PTIB tib;
    PPIB pib;
    APIRET rc = DosGetInfoBlocks(&tib, &pib);
    void *buffer;
    int passed;

    if (rc != 0)
        return 0;
    buffer = calloc(1, SNAPSHOT_SIZE);
    if (!buffer)
        return 0;
    rc = DosQuerySysState(QS_PROCESS | QS_MTE, 0, pib->pib_ulpid, 0,
                          buffer, SNAPSHOT_SIZE);
    passed = rc == 0 && collect(buffer, pib->pib_ulpid, stage, fixture_name, expected_fixture);
    if (!passed)
        printf("snapshot-error %s rc=%lu\n", stage, (unsigned long)rc);
    free(buffer);
    return passed;
}
