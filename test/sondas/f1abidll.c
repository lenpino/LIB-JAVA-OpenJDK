#define INCL_DOSFILEMGR
#include <os2.h>
#include <stdint.h>

static uint32_t initialized;

static void __attribute__((constructor)) attach(void)
{
    static char marker[] = "dll-lifecycle attach\r\n";
    ULONG written = 0;

    if (DosWrite(1, marker, sizeof(marker) - 1, &written) == 0 &&
        written == sizeof(marker) - 1)
        initialized = UINT32_C(0xa51);
}

static void __attribute__((destructor)) detach(void)
{
    static char marker[] = "dll-lifecycle detach\r\n";
    ULONG written;

    DosWrite(1, marker, sizeof(marker) - 1, &written);
}

uint32_t APIENTRY AbiState(void)
{
    return initialized++;
}

uint32_t APIENTRY AbiArgs32(uint32_t first, uint32_t second)
{
    return first ^ second;
}

uint32_t APIENTRY AbiArgs64(uint64_t wide, uint32_t narrow)
{
    return (uint32_t)(wide >> 32) ^ (uint32_t)wide ^ narrow;
}

uint64_t APIENTRY AbiReturn64(void)
{
    return UINT64_C(0xfedcba9876543210);
}

ULONG APIENTRY AbiExchangeTls(PULONG slot, ULONG value)
{
    ULONG previous = *slot;
    *slot = value;
    return previous;
}
