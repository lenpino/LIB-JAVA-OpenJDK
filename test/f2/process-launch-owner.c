#define INCL_DOSPROCESS
#define INCL_DOSFILEMGR
#define INCL_DOSNMPIPES
#define INCL_DOSERRORS
#define INCL_DOSQUEUES
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { input, output, error_output, command, status, channels };
enum { ready = 1, started, failed, finished };
enum { chunk_size = 1024, transfer_size = 256 * 1024 };

struct record {
    ULONG phase, launch, pid, parent, payload, reason, code;
};

struct launch {
    ULONG token;
    PID helper;
    HPIPE server[channels];
    char names[channels][80];
};

static ULONG association_word(unsigned channel)
{
    return 0x4a415600UL + channel;
}

static void queue_name(char *name, PID parent, ULONG token)
{
    snprintf(name, 80, "\\QUEUES\\OPENJDK-OWNER-%lx-%lx", (unsigned long)parent, (unsigned long)token);
}

static void verify(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL launch owner %s\n", message);
        exit(1);
    }
}

static void check(APIRET rc, const char *message)
{
    if (rc != NO_ERROR) {
        fprintf(stderr, "FAIL launch owner %s rc=%lu\n", message, (unsigned long)rc);
        exit(1);
    }
}

static PPIB process_info(void)
{
    PTIB tib;
    PPIB result;
    check(DosGetInfoBlocks(&tib, &result), "query process identity");
    return result;
}

static void pipe_name(char *name, PID parent, ULONG token, unsigned channel)
{
    snprintf(name, 80, "\\PIPE\\OPENJDK-OWNER-%lx-%lx-%u",
             (unsigned long)parent, (unsigned long)token, channel);
}

static int sends_to_helper(unsigned channel)
{
    return channel == input || channel == command;
}

static APIRET spawn(const char *exe, const char *options, PID *pid)
{
    RESULTCODES result;
    char args[768], failed_object[260];
    size_t head = strlen(exe) + 1, tail = strlen(options) + 1;
    APIRET rc;
    verify(head + tail + 1 <= sizeof(args), "encode OS/2 argument strings");
    memcpy(args, exe, head);
    memcpy(args + head, options, tail);
    args[head + tail] = '\0';
    rc = DosExecPgm(failed_object, sizeof(failed_object), EXEC_ASYNCRESULT, (PCSZ)args, NULL,
                    &result, (PCSZ)exe);
    if (rc == NO_ERROR)
        *pid = result.codeTerminate;
    return rc;
}

static APIRET reap(PID pid, RESULTCODES *result, int wait)
{
    PID actual;
    APIRET rc = DosWaitChild(DCWA_PROCESS, wait ? DCWW_WAIT : DCWW_NOWAIT, result, &actual, pid);
    if (rc == NO_ERROR)
        verify(actual == pid, "reap exact child");
    return rc;
}

static void assert_consumed(PID pid)
{
    RESULTCODES result;
    APIRET rc = reap(pid, &result, 0);
    verify(rc == ERROR_WAIT_NO_CHILDREN || rc == ERROR_INVALID_PROCID, "terminal result consumed once");
}

static void write_exact(HFILE handle, const void *data, ULONG bytes)
{
    ULONG actual;
    check(DosWrite(handle, (PVOID)data, bytes, &actual), "send control frame");
    verify(actual == bytes, "complete control frame write");
}

static void read_frame(HFILE handle, void *data, ULONG bytes, int poll)
{
    unsigned retries = 0;
    char *next = data;
    while (bytes != 0) {
        ULONG actual = 0;
        APIRET rc = DosRead(handle, next, bytes, &actual);
        if (poll && rc == ERROR_NO_DATA) {
            verify(++retries < 1000, "bounded wait for control frame");
            DosSleep(1);
            continue;
        }
        check(rc, "read control frame");
        verify(actual > 0, "control frame was truncated");
        bytes -= actual;
        next += actual;
    }
}

static int receive_command(HFILE handle, char *action)
{
    ULONG count = 0;
    APIRET rc = DosRead(handle, action, 1, &count);
    if (rc == ERROR_BROKEN_PIPE || rc == ERROR_PIPE_NOT_CONNECTED)
        return 0;
    check(rc, "read blocking command");
    return count == 1;
}

static void await_connection(HPIPE server)
{
    unsigned i;
    for (i = 0; i < 1000; ++i) {
        APIRET rc = DosConnectNPipe(server);
        if (rc == NO_ERROR)
            return;
        verify(rc == ERROR_PIPE_NOT_CONNECTED, "connect named channel");
        DosSleep(1);
    }
    verify(0, "connection timed out");
}

static HFILE open_peer(PID parent, ULONG token, unsigned channel)
{
    char name[80];
    ULONG action;
    HFILE peer;
    pipe_name(name, parent, token, channel);
    check(DosOpen((PCSZ)name, &peer, &action, 0, FILE_NORMAL, OPEN_ACTION_OPEN_IF_EXISTS,
                  OPEN_SHARE_DENYNONE | OPEN_FLAGS_NOINHERIT |
                  (sends_to_helper(channel) ? OPEN_ACCESS_READONLY : OPEN_ACCESS_WRITEONLY), NULL),
          "open helper channel");
    return peer;
}

static HQUEUE open_association_queue(PID parent, ULONG token)
{
    char name[80];
    PID owner;
    HQUEUE queue;
    queue_name(name, parent, token);
    check(DosOpenQueue(&owner, &queue, (PCSZ)name), "open controller association queue");
    verify(owner == parent, "verify queue owner through OS/2");
    return queue;
}

static void report_association(HFILE peers[], PID parent, ULONG token, int mismatch)
{
    HQUEUE queue = open_association_queue(parent, token);
    unsigned i;
    for (i = 0; i < channels; ++i) {
        ULONG word = association_word(i);
        if (sends_to_helper(i))
            read_frame(peers[i], &word, sizeof(word), 0);
        else
            write_exact(peers[i], &word, sizeof(word));
        if (mismatch && i == error_output)
            word = association_word(output);
        check(DosWriteQueue(queue, word, 0, NULL, 0), "report endpoint word through OS/2 queue");
    }
    check(DosCloseQueue(queue), "close helper association queue");
}

static REQUESTDATA take_association(HQUEUE queue)
{
    REQUESTDATA message = {0, 0};
    ULONG count, bytes;
    PVOID data;
    BYTE priority;
    unsigned tries;
    for (tries = 0; tries < 1000; ++tries) {
        check(DosQueryQueue(queue, &count), "check association queue readiness");
        if (count != 0) {
            check(DosReadQueue(queue, &message, &bytes, &data, 0, DCWW_WAIT, &priority, 0),
                  "take association word from controller queue");
            verify(bytes == 0, "association message contains only a scalar");
            return message;
        }
        DosSleep(1);
    }
    verify(0, "association queue timed out");
    return message;
}

static void stream_header(HFILE peer, ULONG token, unsigned index, const char *mode)
{
    ULONG code[2] = {token, index};
    if (index == input) {
        ULONG received[2];
        read_frame(peer, received, sizeof(received), 0);
        verify(memcmp(code, received, sizeof(code)) == 0, "input belongs to this launch");
    } else {
        if (index == output) {
            if (strcmp(mode, "crossed") == 0)
                code[1] = error_output;
            if (strcmp(mode, "wrong-launch") == 0)
                code[0]++;
        }
        write_exact(peer, code, sizeof(code));
    }
}

static void install_stdio(HFILE peer, unsigned index)
{
    HFILE target = index;
    check(DosDupHandle(peer, &target), "install payload standard handle");
    check(DosSetFHState(target, 0), "allow payload to inherit its standard handle");
    check(DosClose(peer), "close helper's original standard endpoint");
}

static int helper(ULONG token, PID parent, const char *mode)
{
    PPIB own = process_info();
    HFILE peers[channels];
    struct record result = {ready, token, own->pib_ulpid, own->pib_ulppid, 0, 0, 0};
    RESULTCODES terminal;
    PID payload;
    APIRET rc;
    const char *executable = "payload.exe";
    const char *arguments = mode;
    unsigned i;
    char action;
    int waits_for_destroy = strcmp(mode, "hold") == 0 || strcmp(mode, "exit-before-destroy") == 0;
    int crash_before = strcmp(mode, "launcher-before") == 0;
    int crash_after = strcmp(mode, "launcher-after") == 0;
    int crash_published = strcmp(mode, "launcher-published") == 0;
    int controller_closes = strcmp(mode, "controller-close") == 0;
    int controller_releases_all = strcmp(mode, "controller-all-close") == 0;
    int command_open;
    verify(result.parent == parent, "helper was created by the claimed parent");
    peers[status] = open_peer(parent, token, status);
    peers[command] = open_peer(parent, token, command);
    peers[input] = open_peer(parent, token, input);
    if (strcmp(mode, "partial") == 0) {
        result.phase = failed;
        result.code = ERROR_OPEN_FAILED;
        write_exact(peers[status], &result, sizeof(result));
        read_frame(peers[command], &action, 1, 0);
        verify(action == 'A', "acknowledge partial rollback result");
        check(DosClose(peers[input]), "retire partially connected input");
        check(DosClose(peers[command]), "retire partial command");
        check(DosClose(peers[status]), "retire partial status");
        return 0;
    }
    peers[output] = open_peer(parent, token, output);
    peers[error_output] = open_peer(parent, token, error_output);
    if (strcmp(mode, "associated") == 0 || strcmp(mode, "association-mismatch") == 0)
        report_association(peers, parent, token, strcmp(mode, "association-mismatch") == 0);
    write_exact(peers[status], &result, sizeof(result));
    for (i = 0; i < command; ++i) {
        stream_header(peers[i], token, i, mode);
        install_stdio(peers[i], i);
    }
    command_open = receive_command(peers[command], &action);
    verify(!command_open || action == 'G' || action == 'X', "start only after all channels were validated");
    if (command_open && action == 'G' && crash_before)
        DosExit(EXIT_PROCESS, 93);
    if (strcmp(mode, "java-streams") == 0) {
        executable = getenv("F2_JAVA");
        verify(executable != NULL, "select Java payload executable");
        arguments = "-client -Xint -XX:+UseSerialGC -Xms8m -Xmx64m -cp . ProcessContract child";
    } else if (strcmp(mode, "missing") == 0) {
        executable = "missing-owner-payload.exe";
    } else if (crash_after || crash_published) {
        arguments = "survive";
    } else if (controller_releases_all) {
        arguments = "exit-on-eof";
    } else if (waits_for_destroy || controller_closes) {
        arguments = "hold";
    }
    if (!command_open)
        rc = ERROR_BROKEN_PIPE;
    else
        rc = action == 'X' ? ERROR_INVALID_DATA : spawn(executable, arguments, &payload);
    for (i = 0; i < command; ++i)
        check(DosClose(i), "close helper copies of mapped streams");
    if (rc != NO_ERROR) {
        result.phase = failed;
        result.code = rc;
        write_exact(peers[status], &result, sizeof(result));
    } else {
        if (crash_after) {
            verify(receive_command(peers[command], &action) && action == 'C',
                   "trigger launcher disappearance before startup status");
            DosExit(EXIT_PROCESS, 93);
        }
        result.phase = started;
        result.payload = payload;
        write_exact(peers[status], &result, sizeof(result));
        if (crash_published) {
            verify(receive_command(peers[command], &action) && action == 'C',
                   "trigger launcher disappearance after startup status");
            DosExit(EXIT_PROCESS, 93);
        }
        if (controller_closes || controller_releases_all) {
            verify(!receive_command(peers[command], &action), "controller closed command while payload was live");
            check(reap(payload, &terminal, 1), "reap payload without a destroy command");
        } else if (strcmp(mode, "hold") == 0) {
            read_frame(peers[command], &action, 1, 0);
            verify(action == 'D', "route destroy to the payload owner");
            rc = reap(payload, &terminal, 0);
            if (rc == ERROR_CHILD_NOT_COMPLETE) {
                rc = DosKillProcess(DKP_PROCESS, payload);
                verify(rc == NO_ERROR || rc == ERROR_INVALID_PROCID || rc == ERROR_ZOMBIE_PROCESS,
                       "destroy live payload or observe its concurrent exit");
                check(reap(payload, &terminal, 1), "reap after destroy");
            } else {
                check(rc, "inspect payload before destroy");
            }
        } else {
            check(reap(payload, &terminal, 1), "reap normal payload");
        }
        assert_consumed(payload);
        result.phase = finished;
        result.reason = terminal.codeTerminate;
        result.code = terminal.codeResult;
        if (controller_releases_all) {
            ULONG count;
            verify(result.reason == 0 && result.code == 37, "all endpoints closed with natural payload result");
            rc = DosWrite(peers[status], &result, sizeof(result), &count);
            verify(rc == ERROR_BROKEN_PIPE || rc == ERROR_PIPE_NOT_CONNECTED,
                   "retired status endpoint cannot receive terminal frame");
            check(DosClose(peers[status]), "close released status channel");
            check(DosClose(peers[command]), "close released command channel");
            return 0;
        }
        write_exact(peers[status], &result, sizeof(result));
    }
    command_open = receive_command(peers[command], &action);
    if (command_open && action == 'D' && result.phase == finished) {
        write_exact(peers[status], &result, sizeof(result));
        command_open = receive_command(peers[command], &action);
    }
    verify(!command_open || action == 'A', "acknowledge terminal result");
    check(DosClose(peers[status]), "close terminal channel");
    check(DosClose(peers[command]), "close command channel");
    return 0;
}

static void take_record(struct launch *launch, struct record *frame, unsigned phase)
{
    read_frame(launch->server[status], frame, sizeof(*frame), 1);
    verify(frame->phase == phase && frame->launch == launch->token && frame->pid == launch->helper &&
           frame->parent == process_info()->pib_ulpid, "control response matches helper and launch");
}

static void prepare(struct launch *launch, ULONG token, const char *mode)
{
    PID parent = process_info()->pib_ulpid;
    unsigned i;
    char options[120];
    launch->token = token;
    for (i = 0; i < channels; ++i) {
        HPIPE pipe;
        pipe_name(launch->names[i], parent, token, i);
        check(DosCreateNPipe((PCSZ)launch->names[i], &pipe, NP_NOINHERIT |
                             (sends_to_helper(i) ? NP_ACCESS_OUTBOUND : NP_ACCESS_INBOUND),
                             NP_NOWAIT | NP_TYPE_BYTE | NP_READMODE_BYTE | 1, 4096, 4096, 0),
              "create isolated launch channel");
        verify(DosConnectNPipe(pipe) == ERROR_PIPE_NOT_CONNECTED, "arm unconnected channel");
        launch->server[i] = pipe;
    }
    snprintf(options, sizeof(options), "helper %lu %lu %s", (unsigned long)token, (unsigned long)parent, mode);
    check(spawn("owner.exe", options, &launch->helper), "start helper");
    await_connection(launch->server[status]);
}

static int validate_streams(struct launch *launch, int send_start)
{
    unsigned i;
    char start = 'G';
    for (i = 0; i < command; ++i) {
        ULONG expected[2] = {launch->token, i};
        await_connection(launch->server[i]);
        if (i == input) {
            write_exact(launch->server[i], expected, sizeof(expected));
        } else {
            ULONG frame[2];
            read_frame(launch->server[i], frame, sizeof(frame), 1);
            if (memcmp(frame, expected, sizeof(frame)) != 0)
                start = 'X';
        }
    }
    await_connection(launch->server[command]);
    if (send_start)
        write_exact(launch->server[command], &start, 1);
    return start == 'G';
}

static void release_channels(struct launch *launch)
{
    unsigned i;
    for (i = 0; i < channels; ++i) {
        HPIPE reopened;
        HFILE endpoint;
        ULONG action;
        APIRET rc;
        if (launch->server[i] != (HPIPE)-1)
            check(DosClose(launch->server[i]), "close parent channel");
        rc = DosOpen((PCSZ)launch->names[i], &endpoint, &action, 0, FILE_NORMAL, OPEN_ACTION_OPEN_IF_EXISTS,
                     OPEN_SHARE_DENYNONE | (sends_to_helper(i) ? OPEN_ACCESS_READONLY : OPEN_ACCESS_WRITEONLY), NULL);
        verify(rc == ERROR_FILE_NOT_FOUND || rc == ERROR_PATH_NOT_FOUND, "retired namespace has no endpoint");
        check(DosCreateNPipe((PCSZ)launch->names[i], &reopened, NP_NOINHERIT | NP_ACCESS_DUPLEX,
                             NP_NOWAIT | 1, 4096, 4096, 0), "reuse retired channel name");
        check(DosClose(reopened), "close name reuse check");
    }
}

static void reap_helper(struct launch *launch, unsigned exit_code)
{
    RESULTCODES result;
    check(reap(launch->helper, &result, 1), "reap helper");
    verify(result.codeTerminate == 0 && result.codeResult == exit_code, "verify helper exit independently");
    assert_consumed(launch->helper);
}

static void retire(struct launch *launch)
{
    char acknowledge = 'A';
    if (launch->server[command] != (HPIPE)-1) {
        await_connection(launch->server[command]);
        write_exact(launch->server[command], &acknowledge, 1);
    }
    reap_helper(launch, 0);
    release_channels(launch);
}

static void failure(const char *mode, ULONG token)
{
    struct launch launch;
    struct record frame;
    prepare(&launch, token, mode);
    if (strcmp(mode, "partial") != 0) {
        take_record(&launch, &frame, ready);
        verify(validate_streams(&launch, 1) == (strcmp(mode, "missing") == 0), "detect crossed stream role");
    }
    take_record(&launch, &frame, failed);
    verify(frame.payload == 0 && frame.code != 0, "failure cannot publish a payload");
    retire(&launch);
    printf("PASS rollback %s os-error=%lu\n", mode, (unsigned long)frame.code);
}

static void transfer(struct launch *launch)
{
    unsigned totals[3] = {0, 0, 0}, completed = 0, idle = 0;
    const char expected[3] = {'I', 'O', 'E'};
    while (completed != 3) {
        unsigned i, progress = 0;
        completed = 0;
        for (i = 0; i < command; ++i) {
            if (totals[i] < transfer_size) {
                char data[chunk_size];
                ULONG actual = 0, left = transfer_size - totals[i];
                ULONG length = left < sizeof(data) ? left : sizeof(data);
                APIRET rc;
                if (i == input) {
                    memset(data, expected[i], length);
                    rc = DosWrite(launch->server[i], data, length, &actual);
                } else {
                    unsigned j;
                    rc = DosRead(launch->server[i], data, length, &actual);
                    for (j = 0; j < actual; ++j)
                        verify(data[j] == expected[i], "stream delivered the correct payload bytes");
                }
                verify(rc == NO_ERROR || (rc == ERROR_NO_DATA && actual == 0), "stream transfer");
                totals[i] += actual;
                progress += actual;
            }
            completed += totals[i] == transfer_size;
        }
        if (progress == 0) {
            verify(++idle < 1000, "bounded data exchange");
            DosSleep(1);
        } else {
            idle = 0;
        }
    }
}

static PID read_payload_identity(struct launch *launch)
{
    char identity[100];
    unsigned index = 0;
    unsigned long observed_pid, observed_parent;
    do {
        verify(index + 1 < sizeof(identity), "fit payload identity line");
        read_frame(launch->server[output], &identity[index], 1, 1);
    } while (identity[index++] != '\n');
    identity[index] = '\0';
    verify(sscanf(identity, "%lu %lu", &observed_pid, &observed_parent) == 2 &&
           observed_pid > 0 && observed_parent == launch->helper, "validate payload PID and PPID");
    return (PID)observed_pid;
}

static void check_eof(HPIPE pipe)
{
    unsigned i;
    for (i = 0; i < 1000; ++i) {
        ULONG count = 0;
        char byte;
        APIRET rc = DosRead(pipe, &byte, 1, &count);
        if (rc == ERROR_NO_DATA) {
            DosSleep(1);
            continue;
        }
        verify(count == 0 && (rc == NO_ERROR || rc == ERROR_BROKEN_PIPE || rc == ERROR_PIPE_NOT_CONNECTED),
               "observe peer close without a terminal frame");
        return;
    }
    verify(0, "timed out waiting for closed peer");
}

static void test_disappearance(const char *mode, ULONG token)
{
    struct launch launch;
    struct record frame;
    char action;
    int closes_controller = strcmp(mode, "controller-close") == 0;
    int closes_before_start = strcmp(mode, "controller-before") == 0;
    int closes_all = strcmp(mode, "controller-all-close") == 0;
    int published = strcmp(mode, "launcher-published") == 0 || closes_controller || closes_all;
    int has_payload = strcmp(mode, "launcher-after") == 0 || published;
    PID payload = 0;
    prepare(&launch, token, mode);
    take_record(&launch, &frame, ready);
    verify(validate_streams(&launch, !closes_before_start), "validate channels before failure injection");
    if (has_payload) {
        if (published)
            take_record(&launch, &frame, started);
        payload = read_payload_identity(&launch);
        if (published)
            verify(frame.payload == payload, "verify payload before controller detaches");
    }
    if (closes_all) {
        unsigned i;
        for (i = channels; i > 0; --i) {
            check(DosClose(launch.server[i - 1]), "release controller endpoint");
            launch.server[i - 1] = (HPIPE)-1;
        }
        reap_helper(&launch, 0);
        release_channels(&launch);
    } else if (closes_controller || closes_before_start) {
        check(DosClose(launch.server[command]), "controller intentionally closes command channel");
        launch.server[command] = (HPIPE)-1;
        if (has_payload) {
            action = 'Q';
            write_exact(launch.server[input], &action, 1);
            take_record(&launch, &frame, finished);
            verify(frame.payload == payload && frame.reason == 0 && frame.code == 37,
                   "controller close leaves natural payload status");
        } else {
            take_record(&launch, &frame, failed);
            verify(frame.payload == 0 && frame.code == ERROR_BROKEN_PIPE, "controller close cancels startup");
        }
        retire(&launch);
    } else {
        if (has_payload) {
            action = 'C';
            write_exact(launch.server[command], &action, 1);
        }
        reap_helper(&launch, 93);
        check_eof(launch.server[status]);
        if (has_payload) {
            action = 'P';
            write_exact(launch.server[input], &action, 1);
            read_frame(launch.server[output], &action, 1, 1);
            verify(action == 'P', "payload still runs after losing the launcher");
            action = 'Q';
            write_exact(launch.server[input], &action, 1);
            check_eof(launch.server[output]);
        }
        release_channels(&launch);
    }
    printf("PASS disappearance mode=%s helper=%lu payload=%lu payload-outcome=%s\n",
           mode, (unsigned long)launch.helper, (unsigned long)payload,
           closes_all ? "natural-status-reaped-by-helper" :
           closes_controller ? "natural-status" : has_payload ? "survived-no-terminal-frame" : "no-payload");
}

static void test_launch(const char *mode, ULONG token)
{
    struct launch launch;
    struct record frame;
    char destroy = 'D';
    int exits_first = strcmp(mode, "exit-before-destroy") == 0;
    PID payload;
    prepare(&launch, token, mode);
    take_record(&launch, &frame, ready);
    verify(validate_streams(&launch, 1), "validate stream channels for a normal launch");
    take_record(&launch, &frame, started);
    payload = frame.payload;
    verify(payload != 0 && payload != launch.helper, "distinct supervised payload");
    if (strcmp(mode, "hold") == 0 || exits_first) {
        verify(read_payload_identity(&launch) == payload, "match announced payload PID");
        if (exits_first) {
            char exit_payload = 'Q';
            write_exact(launch.server[input], &exit_payload, 1);
            take_record(&launch, &frame, finished);
            verify(frame.payload == payload && frame.reason == 0 && frame.code == 37,
                   "observe natural terminal result before destroy");
        }
        write_exact(launch.server[command], &destroy, 1);
    } else {
        transfer(&launch);
    }
    take_record(&launch, &frame, finished);
    verify(frame.payload == payload, "terminal response belongs to original payload");
    if (strcmp(mode, "hold") == 0) {
        verify(frame.reason != 0 || frame.code == 127, "observe forced termination");
    } else {
        verify(frame.reason == 0 && frame.code == 37, "preserve payload exit status");
    }
    retire(&launch);
    printf("PASS owner mode=%s helper=%lu payload=%lu reason=%lu code=%lu\n",
           mode, (unsigned long)launch.helper, (unsigned long)payload,
           (unsigned long)frame.reason, (unsigned long)frame.code);
}

static void test_association(ULONG token, int mismatch)
{
    const char *mode = mismatch ? "association-mismatch" : "associated";
    PID parent = process_info()->pib_ulpid, foreign;
    struct launch launch;
    struct record frame;
    char name[80], options[120];
    HQUEUE queue;
    RESULTCODES result;
    REQUESTDATA message;
    unsigned i, wrong_channels = 0;
    char action;
    queue_name(name, parent, token);
    check(DosCreateQueue(&queue, QUE_FIFO, (PCSZ)name), "create association queue");
    snprintf(options, sizeof(options), "queue-peer %lu %lu", (unsigned long)token, (unsigned long)parent);
    check(spawn("owner.exe", options, &foreign), "start independent queue writer");
    prepare(&launch, token, mode);
    message = take_association(queue);
    verify(message.pid == foreign && message.pid != launch.helper && message.ulData == association_word(input),
           "reject independently submitted copy of expected word");
    check(reap(foreign, &result, 1), "collect independent queue writer");
    verify(result.codeTerminate == 0 && result.codeResult == 0, "independent queue writer exited naturally");
    for (i = 0; i < channels; ++i) {
        ULONG word = association_word(i);
        await_connection(launch.server[i]);
        if (sends_to_helper(i))
            write_exact(launch.server[i], &word, sizeof(word));
        else
            read_frame(launch.server[i], &word, sizeof(word), 1);
        message = take_association(queue);
        verify(message.pid == launch.helper, "associate word with OS/2 queue sender");
        wrong_channels += word != message.ulData;
    }
    verify(wrong_channels == (unsigned)mismatch, "compare all five endpoint words to their queue reports");
    check(DosCloseQueue(queue), "retire controller association queue");
    take_record(&launch, &frame, ready);
    verify(validate_streams(&launch, 0), "validate original stream roles alongside endpoint association");
    action = mismatch ? 'X' : 'G';
    write_exact(launch.server[command], &action, 1);
    if (mismatch) {
        take_record(&launch, &frame, failed);
        verify(frame.payload == 0 && frame.code == ERROR_INVALID_DATA, "withhold startup after association mismatch");
    } else {
        take_record(&launch, &frame, started);
        transfer(&launch);
        take_record(&launch, &frame, finished);
        verify(frame.payload != 0 && frame.reason == 0 && frame.code == 37, "associated endpoints carry payload streams");
    }
    retire(&launch);
    printf("PASS association mode=%s channels=%u wrong=%u foreign-rejected=1\n", mode, channels, wrong_channels);
}

int main(int argc, char **argv)
{
    if (argc == 5 && strcmp(argv[1], "helper") == 0)
        return helper(strtoul(argv[2], NULL, 10), strtoul(argv[3], NULL, 10), argv[4]);
    if (argc == 4 && strcmp(argv[1], "queue-peer") == 0) {
        HQUEUE queue = open_association_queue(strtoul(argv[3], NULL, 10), strtoul(argv[2], NULL, 10));
        check(DosWriteQueue(queue, association_word(input), 0, NULL, 0), "send copy from independent process");
        check(DosCloseQueue(queue), "close independent queue handle");
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "association") == 0) {
        test_association(17, 0);
        test_association(18, 1);
        return 0;
    }
    if (argc == 2 && strcmp(argv[1], "disappearance") == 0) {
        test_disappearance("launcher-before", 11);
        test_disappearance("launcher-after", 12);
        test_disappearance("controller-before", 13);
        test_disappearance("controller-close", 14);
        test_disappearance("launcher-published", 15);
        test_disappearance("controller-all-close", 16);
        return 0;
    }
    verify(argc == 1, "select parent probe");
    failure("partial", 1);
    failure("missing", 2);
    failure("crossed", 3);
    failure("wrong-launch", 4);
    test_launch("streams", 5);
    test_launch("hold", 6);
    test_launch("exit-before-destroy", 7);
    test_launch("java-streams", 8);
    return 0;
}
