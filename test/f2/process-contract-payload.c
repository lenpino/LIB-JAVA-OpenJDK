#define INCL_DOSPROCESS
#define INCL_DOSFILEMGR
#define INCL_DOSERRORS
#include <os2.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { transfer_size = 256 * 1024 };

struct writer {
    HFILE handle;
    char byte;
    int allow_closed;
};

static void require(int condition)
{
    if (!condition)
        exit(125);
}

static void write_all(void *arg)
{
    struct writer *writer = arg;
    char data[1024];
    unsigned remaining = transfer_size;
    memset(data, writer->byte, sizeof(data));
    while (remaining != 0) {
        ULONG bytes = 0;
        APIRET rc = DosWrite(writer->handle, data, remaining < sizeof(data) ? remaining : sizeof(data), &bytes);
        if (writer->allow_closed && (rc == ERROR_BROKEN_PIPE || rc == ERROR_NO_DATA ||
                                    rc == ERROR_PIPE_NOT_CONNECTED))
            return;
        require(rc == NO_ERROR && bytes > 0);
        remaining -= bytes;
    }
}

int main(int argc, char **argv)
{
    struct writer out = {1, 'O', 0}, err = {2, 'E', 0};
    char data[1024];
    unsigned remaining = transfer_size;
    ULONG bytes = 0;
    int a, b;
    require(argc == 2);
    if (strcmp(argv[1], "hold") == 0 || strcmp(argv[1], "survive") == 0 ||
        strcmp(argv[1], "exit-on-eof") == 0) {
        PTIB tib;
        PPIB pib;
        APIRET rc;
        require(DosGetInfoBlocks(&tib, &pib) == NO_ERROR);
        printf("%lu %lu\n", (unsigned long)pib->pib_ulpid, (unsigned long)pib->pib_ulppid);
        fflush(stdout);
        rc = DosRead(0, data, 1, &bytes);
        if (strcmp(argv[1], "exit-on-eof") == 0) {
            require(bytes == 0 && (rc == NO_ERROR || rc == ERROR_BROKEN_PIPE || rc == ERROR_PIPE_NOT_CONNECTED));
            return 37;
        }
        require(rc == NO_ERROR);
        if (strcmp(argv[1], "survive") == 0 && bytes == 1 && data[0] == 'P') {
            require(DosWrite(1, data, 1, &bytes) == NO_ERROR && bytes == 1);
            require(DosRead(0, data, 1, &bytes) == NO_ERROR && bytes == 1 && data[0] == 'Q');
        }
        return 37;
    }
    out.allow_closed = strcmp(argv[1], "short") == 0;
    a = _beginthread(write_all, NULL, 65536, &out);
    b = _beginthread(write_all, NULL, 65536, &err);
    require(a > 0 && b > 0);
    while (remaining != 0) {
        unsigned i;
        require(DosRead(0, data, remaining < sizeof(data) ? remaining : sizeof(data), &bytes) == NO_ERROR &&
                bytes > 0);
        for (i = 0; i < bytes; ++i)
            require(data[i] == 'I');
        remaining -= bytes;
    }
    {
        TID tid = a;
        APIRET rc = DosWaitThread(&tid, DCWW_WAIT);
        require(rc == NO_ERROR || rc == ERROR_INVALID_THREADID);
        tid = b;
        rc = DosWaitThread(&tid, DCWW_WAIT);
        require(rc == NO_ERROR || rc == ERROR_INVALID_THREADID);
    }
    return 37;
}
