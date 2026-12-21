#define INCL_DOSPROCESS
#define INCL_DOSFILEMGR
#define INCL_DOSNMPIPES
#define INCL_DOSERRORS
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { pipe_capacity = 4096, transfer_size = 256 * 1024 };

struct connection {
    char name[2][80];
    HPIPE server[2];
    int connected[2];
    PID child;
};

struct writer {
    HFILE handle;
    char byte;
    ULONG total;
};

struct cancel_test {
    HPIPE server;
    HEV idle;
    HEV cancel;
    HEV done;
    int writing;
    ULONG bytes;
    APIRET idle_result;
};

static void check(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL %s\n", message);
        exit(EXIT_FAILURE);
    }
}

static void success(APIRET rc, const char *message)
{
    if (rc != NO_ERROR) {
        fprintf(stderr, "FAIL %s rc=%lu\n", message, (unsigned long)rc);
        exit(EXIT_FAILURE);
    }
}

static void join(TID tid)
{
    APIRET rc = DosWaitThread(&tid, DCWW_WAIT);
    check(rc == NO_ERROR || rc == ERROR_INVALID_THREADID, "join fixture worker");
}

static int no_progress(APIRET rc, ULONG count)
{
    return count == 0 && (rc == NO_ERROR || rc == ERROR_NO_DATA);
}

static HPIPE make_server(char *name, unsigned lane, unsigned stream, int writing)
{
    PTIB tib;
    PPIB pib;
    HPIPE server;
    APIRET rc;
    ULONG mode;
    success(DosGetInfoBlocks(&tib, &pib), "identify named-pipe parent");
    snprintf(name, 80, "\\PIPE\\OPENJDK-F2-%lx-%u-%u", (unsigned long)pib->pib_ulpid, lane, stream);
    success(DosCreateNPipe((PCSZ)name, &server,
                           (writing ? NP_ACCESS_OUTBOUND : NP_ACCESS_INBOUND) | NP_NOINHERIT,
                           NP_NOWAIT | NP_TYPE_BYTE | NP_READMODE_BYTE | 1,
                           pipe_capacity, pipe_capacity, 0), "create non-inheritable named pipe");
    rc = DosConnectNPipe(server);
    check(rc == ERROR_PIPE_NOT_CONNECTED, "nonblocking server enters listening state");
    success(DosQueryFHState(server, &mode), "query server inheritance");
    check((mode & OPEN_FLAGS_NOINHERIT) != 0, "server handle stays private");
    return server;
}

static HFILE open_client(const char *name, int writing)
{
    ULONG action, mode;
    HFILE client;
    APIRET rc = DosOpen((PCSZ)name, &client, &action, 0, FILE_NORMAL, OPEN_ACTION_OPEN_IF_EXISTS,
                        OPEN_SHARE_DENYNONE | OPEN_FLAGS_NOINHERIT |
                        (writing ? OPEN_ACCESS_WRITEONLY : OPEN_ACCESS_READONLY), NULL);
    if (rc != NO_ERROR)
        fprintf(stderr, "client pipe name=%s\n", name);
    success(rc, "open named-pipe client");
    success(DosQueryNPHState(client, &mode), "query client blocking mode");
    check((mode & NP_NOWAIT) == 0, "client end remains blocking");
    return client;
}

static void verify_bytes(const char *buf, ULONG count, char byte)
{
    ULONG index;
    for (index = 0; index < count; index++)
        check(buf[index] == byte, "verify lane data");
}

static void write_payload(void *arg)
{
    struct writer *writer = arg;
    char data[1024];
    memset(data, writer->byte, sizeof(data));
    while (writer->total < transfer_size) {
        ULONG count, left = transfer_size - writer->total;
        success(DosWrite(writer->handle, data, left < sizeof(data) ? left : sizeof(data), &count),
                "client blocking write");
        check(count > 0, "client writer made progress");
        writer->total += count;
    }
}

static void run_payload(unsigned lane, HFILE reader, HFILE writer_handle)
{
    ULONG seen = 0;
    struct writer writer = {writer_handle, (char)('a' + lane), 0};
    char data[1024];
    int tid;
    tid = _beginthread(write_payload, NULL, 65536, &writer);
    check(tid > 0, "start client writer");
    while (seen < transfer_size) {
        ULONG count;
        success(DosRead(reader, data, sizeof(data), &count), "client blocking read");
        check(count > 0, "client reader made progress");
        verify_bytes(data, count, (char)('A' + lane));
        seen += count;
    }
    join((TID)tid);
    check(writer.total == transfer_size && seen == transfer_size, "complete both client directions");
    success(DosClose(reader), "close client reader");
    success(DosClose(writer.handle), "close client writer");
}

static RESULTCODES reap_child(PID expected)
{
    PID actual;
    RESULTCODES result;
    success(DosWaitChild(DCWA_PROCESS, DCWW_WAIT, &result, &actual, expected), "reap the specified child");
    check(actual == expected, "verify reaped child identity");
    return result;
}

static void run_client(char **argv)
{
    unsigned lane = atoi(argv[2]);
    ULONG type, device;
    HFILE reader, writer;
    check(DosQueryHType(atoi(argv[5]), &type, &device) == ERROR_INVALID_HANDLE &&
          DosQueryHType(atoi(argv[6]), &type, &device) == ERROR_INVALID_HANDLE,
          "both server handles absent in client");
    reader = open_client(argv[3], 0);
    writer = open_client(argv[4], 1);
    if (strcmp(argv[1], "helper") == 0) {
        HFILE stdin_handle = 0, stdout_handle = 1;
        RESULTCODES result;
        char args[640], failed[260];
        size_t offset = strlen(argv[0]) + 1;
        int length;
        success(DosDupHandle(reader, &stdin_handle), "map stdin inside helper");
        success(DosDupHandle(writer, &stdout_handle), "map stdout inside helper");
        success(DosSetFHState(stdin_handle, 0), "make mapped stdin inheritable");
        success(DosSetFHState(stdout_handle, 0), "make mapped stdout inheritable");
        success(DosClose(reader), "close original helper reader");
        success(DosClose(writer), "close original helper writer");
        memcpy(args, argv[0], offset);
        length = snprintf(args + offset, sizeof(args) - offset - 1, "payload %u", lane);
        check(length > 0 && offset + length + 1 < sizeof(args), "encode payload launch");
        args[offset + length + 1] = '\0';
        success(DosExecPgm(failed, sizeof(failed), EXEC_ASYNCRESULT, (PCSZ)args, NULL,
                           &result, (PCSZ)argv[0]), "launch payload with mapped standards");
        success(DosClose(stdin_handle), "close helper copy of payload stdin");
        success(DosClose(stdout_handle), "close helper copy of payload stdout");
        result = reap_child(result.codeTerminate);
        check(result.codeTerminate == 0 && result.codeResult == 0, "verify helper-owned payload result");
    } else {
        run_payload(lane, reader, writer);
    }
}

static void launch_client(struct connection *connection, const char *exe, unsigned lane, int helper)
{
    RESULTCODES result;
    char args[768], failed[260];
    size_t offset = strlen(exe) + 1;
    int length;
    connection->server[0] = make_server(connection->name[0], lane, 0, 1);
    connection->server[1] = make_server(connection->name[1], lane, 1, 0);
    memcpy(args, exe, offset);
    length = snprintf(args + offset, sizeof(args) - offset - 1, "%s %u %s %s %lu %lu",
                      helper ? "helper" : "client", lane, connection->name[0], connection->name[1],
                      (unsigned long)connection->server[0], (unsigned long)connection->server[1]);
    check(length > 0 && offset + length + 1 < sizeof(args), "encode named-pipe launch");
    args[offset + length + 1] = '\0';
    success(DosExecPgm(failed, sizeof(failed), EXEC_ASYNCRESULT, (PCSZ)args, NULL,
                       &result, (PCSZ)exe), "launch independent named-pipe client");
    connection->child = result.codeTerminate;
}

static unsigned exchange_chunk(HPIPE pipe, int writing, unsigned lane, unsigned left)
{
    char data[1024];
    ULONG count = 0;
    ULONG length = left < sizeof(data) ? left : sizeof(data);
    APIRET rc;
    if (writing)
        memset(data, 'A' + lane, length);
    rc = writing ? DosWrite(pipe, data, length, &count) : DosRead(pipe, data, length, &count);
    if (no_progress(rc, count) || rc == ERROR_PIPE_NOT_CONNECTED)
        return 0;
    success(rc, "exchange nonblocking named-pipe data");
    if (!writing)
        verify_bytes(data, count, (char)('a' + lane));
    return count;
}

static int connected(struct connection *connection, unsigned stream)
{
    if (!connection->connected[stream]) {
        APIRET rc = DosConnectNPipe(connection->server[stream]);
        if (rc == ERROR_PIPE_NOT_CONNECTED)
            return 0;
        success(rc, "confirm named-pipe connection");
        connection->connected[stream] = 1;
    }
    return 1;
}

static void exchange(const char *exe, int helper)
{
    struct connection connections[2];
    unsigned lane, pass, sent[2] = {0, 0}, received[2] = {0, 0};
    memset(connections, 0, sizeof(connections));
    for (lane = 0; lane < 2; lane++)
        launch_client(&connections[lane], exe, lane, helper);
    check(connections[0].child != connections[1].child, "separate child identity");
    for (pass = 0; pass < 5000; pass++) {
        unsigned activity = 0, completed = 0;
        for (lane = 0; lane < 2; lane++) {
            unsigned count;
            if (sent[lane] < transfer_size && connected(&connections[lane], 0)) {
                count = exchange_chunk(connections[lane].server[0], 1, lane, transfer_size - sent[lane]);
                sent[lane] += count;
                activity += count;
            }
            if (received[lane] < transfer_size && connected(&connections[lane], 1)) {
                count = exchange_chunk(connections[lane].server[1], 0, lane, transfer_size - received[lane]);
                received[lane] += count;
                activity += count;
            }
            completed += (sent[lane] == transfer_size && received[lane] == transfer_size);
        }
        if (completed == 2)
            break;
        if (!activity)
            DosSleep(1);
    }
    for (lane = 0; lane < 2; lane++) {
        RESULTCODES result;
        ULONG count = 0;
        char eof;
        APIRET rc;
        check(sent[lane] == transfer_size && received[lane] == transfer_size, "complete both parent directions");
        result = reap_child(connections[lane].child);
        check(result.codeTerminate == 0 && result.codeResult == 0, "verify child result");
        rc = DosRead(connections[lane].server[1], &eof, 1, &count);
        check(count == 0 && (rc == NO_ERROR || rc == ERROR_BROKEN_PIPE || rc == ERROR_PIPE_NOT_CONNECTED),
              "distinguish drained EOF from an empty connected pipe");
        success(DosClose(connections[lane].server[0]), "close server writer");
        success(DosClose(connections[lane].server[1]), "close server reader");
        printf("PASS helper=%d lane=%u child=%lu sent=%u received=%u eof-rc=%lu\n",
               helper, lane, (unsigned long)connections[lane].child, sent[lane], received[lane], (unsigned long)rc);
    }
}

static void await_cancel(void *arg)
{
    struct cancel_test *test = arg;
    char data[1024] = {0};
    ULONG count;
    APIRET rc;
    do {
        count = 0;
        rc = test->writing ? DosWrite(test->server, data, sizeof(data), &count)
                           : DosRead(test->server, data, sizeof(data), &count);
        test->bytes += count;
        check(test->bytes <= 4 * pipe_capacity, "non-draining pipe reaches capacity");
        success(no_progress(rc, count) ? NO_ERROR : rc, "nonblocking pipe attempt");
    } while (count > 0);
    test->idle_result = rc;
    success(DosPostEventSem(test->idle), "report would block");
    success(DosWaitEventSem(test->cancel, 2000), "observe cancellation");
    success(DosPostEventSem(test->done), "report retired operation");
}

static void cancel_io(int writing)
{
    struct cancel_test test;
    char name[80];
    HFILE client;
    int tid;
    memset(&test, 0, sizeof(test));
    test.writing = writing;
    test.server = make_server(name, 2, writing, writing);
    client = open_client(name, !writing);
    success(DosCreateEventSem(NULL, &test.idle, 0, FALSE), "create idle event");
    success(DosCreateEventSem(NULL, &test.cancel, 0, FALSE), "create cancellation event");
    success(DosCreateEventSem(NULL, &test.done, 0, FALSE), "create retirement event");
    tid = _beginthread(await_cancel, NULL, 65536, &test);
    check(tid > 0, "start cancelable operation");
    success(DosWaitEventSem(test.idle, 2000), "reach empty read or full write");
    check(writing ? test.bytes > 0 : test.bytes == 0, "reach distinct I/O boundary");
    success(DosPostEventSem(test.cancel), "cancel operation without closing its handle");
    success(DosWaitEventSem(test.done, 2000), "operation retires before handle close");
    join((TID)tid);
    success(DosClose(test.server), "close retired server handle");
    success(DosClose(client), "close peer handle");
    success(DosCloseEventSem(test.idle), "close idle event");
    success(DosCloseEventSem(test.cancel), "close cancellation event");
    success(DosCloseEventSem(test.done), "close retirement event");
    printf("PASS canceled %s idle-rc=%lu bytes=%lu\n", writing ? "full write" : "empty read",
           (unsigned long)test.idle_result, (unsigned long)test.bytes);
}

static int pipe_state(HEV ready, unsigned expected)
{
    PIPESEMSTATE entries[8];
    unsigned i;
    success(DosQueryNPipeSemState((HSEM)ready, entries, sizeof(entries)), "query pipe readiness records");
    for (i = 0; i < sizeof(entries) / sizeof(entries[0]) && entries[i].fStatus != NPSS_EOI; i++)
        if (entries[i].fStatus == expected && entries[i].usKey == 7)
            return 1;
    return 0;
}

static void reset_readiness(HEV ready)
{
    ULONG posts;
    APIRET rc = DosResetEventSem(ready, &posts);
    check(rc == NO_ERROR || rc == ERROR_ALREADY_RESET, "rearm pipe readiness event");
}

static void readiness_mux(int writing)
{
    char name[80], data[pipe_capacity] = {0};
    HEV ready, cancel;
    HPIPE server = make_server(name, 3, writing, writing);
    HFILE client = open_client(name, !writing);
    HMUX mux;
    SEMRECORD members[2];
    ULONG count, reason;
    unsigned cycle;

    success(DosCreateEventSem(NULL, &ready, DC_SEM_SHARED, FALSE), "create pipe readiness event");
    success(DosCreateEventSem(NULL, &cancel, 0, FALSE), "create mux cancellation event");
    success(DosSetNPipeSem(server, (HSEM)ready, 7), "attach shared event to pipe server");
    members[0] = (SEMRECORD){(HSEM)ready, 1};
    members[1] = (SEMRECORD){(HSEM)cancel, 2};
    success(DosCreateMuxWaitSem(NULL, &mux, 2, members, DCMW_WAIT_ANY), "combine readiness and cancellation");
    for (cycle = 0; cycle < 32; cycle++) {
        unsigned expected = writing ? NPSS_WSPACE : NPSS_RDATA;
        if (writing) {
            success(DosWrite(server, data, sizeof(data), &count), "fill server output");
            check(count == sizeof(data), "fill complete output buffer");
        }
        if (cycle % 2 == 0) {
            reset_readiness(ready);
            check(!pipe_state(ready, expected), "initially no readiness");
        }
        if (writing) {
            success(DosRead(client, data, sizeof(data), &count), "client frees output space");
            check(count == sizeof(data), "drain output buffer");
        } else {
            success(DosWrite(client, data, 1, &count), "client posts input data");
            check(count == 1, "deliver input byte");
        }
        if (cycle % 2 == 0) {
            success(DosWaitMuxWaitSem(mux, 1000, &reason), "wait for pipe readiness after rearm");
            check(reason == 1, "observe matching readiness event");
        } else {
            reset_readiness(ready);
            check(DosWaitMuxWaitSem(mux, 0, &reason) == ERROR_TIMEOUT,
                  "rearm consumes the already delivered notification");
        }
        check(pipe_state(ready, expected), "observe matching readiness state after rearm");
        if (!writing) {
            success(DosRead(server, data, 1, &count), "consume ready input byte");
            check(count == 1, "consume full input");
        }
    }
    reset_readiness(ready);
    success(DosPostEventSem(cancel), "signal mux cancellation");
    success(DosWaitMuxWaitSem(mux, 1000, &reason), "wait for cancellation");
    check(reason == 2, "observe distinct cancellation event");
    success(DosCloseMuxWaitSem(mux), "close readiness mux");
    success(DosClose(client), "disconnect readiness peer");
    success(DosWaitEventSem(ready, 1000), "observe peer close notification");
    check(pipe_state(ready, NPSS_CLOSE), "read peer close state");
    success(DosClose(server), "close readiness server");
    success(DosCloseEventSem(ready), "close readiness event");
    success(DosCloseEventSem(cancel), "close mux cancellation event");
    printf("PASS readiness=%s notified-after-rearm=%u state-after-reset=%u mux-cancel=1 peer-close=1\n",
           writing ? "write-space" : "read-data", cycle / 2, cycle / 2);
}

int main(int argc, char **argv)
{
    char exe[512], cwd[260];
    int length;
    if (argc == 3 && strcmp(argv[1], "payload") == 0) {
        ULONG mode;
        success(DosQueryNPHState(0, &mode), "query mapped stdin blocking mode");
        check((mode & NP_NOWAIT) == 0, "mapped stdin is blocking");
        success(DosQueryNPHState(1, &mode), "query mapped stdout blocking mode");
        check((mode & NP_NOWAIT) == 0, "mapped stdout is blocking");
        run_payload(atoi(argv[2]), 0, 1);
        return 0;
    }
    if (argc == 7 && (strcmp(argv[1], "client") == 0 || strcmp(argv[1], "helper") == 0)) {
        run_client(argv);
        return 0;
    }
    check(argc == 1, "select parent probe");
    check(getcwd(cwd, sizeof(cwd)) != NULL, "read working directory");
    length = argv[0][1] == ':' ? snprintf(exe, sizeof(exe), "%s", argv[0])
                              : snprintf(exe, sizeof(exe), "%s/%s", cwd, argv[0]);
    check(length > 0 && length < (int)sizeof(exe), "resolve probe executable");
    exchange(exe, 0);
    exchange(exe, 1);
    cancel_io(0);
    cancel_io(1);
    readiness_mux(0);
    readiness_mux(1);
    return 0;
}
