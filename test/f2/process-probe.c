#define INCL_DOSPROCESS
#define INCL_DOSFILEMGR
#define INCL_DOSQUEUES
#define INCL_DOSERRORS
#define INCL_DOSSEMAPHORES
#include <os2.h>
#include <errno.h>
#include <process.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/wait.h>
#include <unistd.h>

enum { transfer_size = 256 * 1024, short_size = 16384 };
enum { child_input, input_end, output_end, child_output, error_end, child_error };
enum backend { spawn_backend, dos_backend, relay_backend, dos_relay_backend };

extern char **environ;

struct transfer {
    int fd;
    int dos;
    int writing;
    unsigned count;
    char byte;
    int allow_broken_pipe;
    int passed;
};

struct parent_state {
    char cwd[512];
    APIRET handle_rc[3];
    ULONG handle_type[3];
    ULONG handle_device[3];
};

struct parent_observer {
    struct parent_state initial;
    struct parent_state first_change;
    HEV stop;
    unsigned samples;
    unsigned changes;
};

static int uses_dos(enum backend backend)
{
    return backend == dos_backend || backend == dos_relay_backend;
}

struct pending_read {
    int dos;
    int fd;
    HEV ready;
    HEV read_done;
    HEV close_done;
    int result;
    int read_error;
    int close_result;
    char byte;
};

static void require(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL %s (errno=%d)\n", message, errno);
        exit(EXIT_FAILURE);
    }
}

static void parent_snapshot(struct parent_state *state)
{
    ULONG length = sizeof(state->cwd);
    int fd;
    memset(state, 0, sizeof(*state));
    require(DosQueryCurrentDir(0, (PBYTE)state->cwd, &length) == NO_ERROR, "observe DOS parent cwd");
    for (fd = 0; fd < 3; ++fd)
        state->handle_rc[fd] = DosQueryHType(fd, &state->handle_type[fd], &state->handle_device[fd]);
}

static void observe_parent(void *arg)
{
    struct parent_observer *observer = arg;
    struct parent_state state;
    APIRET rc;
    do {
        parent_snapshot(&state);
        if (memcmp(&state, &observer->initial, sizeof(state)) != 0 && observer->changes++ == 0)
            observer->first_change = state;
        observer->samples++;
        rc = DosWaitEventSem(observer->stop, 0);
        DosSleep(0);
    } while (rc == ERROR_TIMEOUT);
    require(rc == NO_ERROR, "stop observing parent");
}

static int pipe_io(int dos, int writing, int fd, void *data, unsigned size)
{
    ULONG count = 0;
    APIRET rc;
    if (!dos)
        return writing ? write(fd, data, size) : read(fd, data, size);
    rc = writing ? DosWrite(fd, data, size, &count) : DosRead(fd, data, size, &count);
    if (rc == ERROR_BROKEN_PIPE || rc == ERROR_NO_DATA) {
        errno = EPIPE;
        return writing ? -1 : 0;
    }
    if (rc != NO_ERROR) {
        fprintf(stderr, "DOS pipe operation returned %lu\n", (unsigned long)rc);
        errno = EIO;
        return -1;
    }
    return (int)count;
}

static void close_pipe(int dos, int fd)
{
    if (dos)
        require(DosClose(fd) == NO_ERROR, "close DOS pipe");
    else
        require(close(fd) == 0, "close kLIBC pipe");
}

static void read_pending_pipe(void *arg)
{
    struct pending_read *test = arg;
    require(DosPostEventSem(test->ready) == NO_ERROR, "signal pending read");
    errno = 0;
    test->result = pipe_io(test->dos, 0, test->fd, &test->byte, 1);
    test->read_error = errno;
    require(DosPostEventSem(test->read_done) == NO_ERROR, "signal completed read");
}

static void close_pending_pipe(void *arg)
{
    struct pending_read *test = arg;
    test->close_result = test->dos ? (int)DosClose(test->fd) : close(test->fd);
    require(DosPostEventSem(test->close_done) == NO_ERROR, "signal completed close");
}

static void check_pending_close(int dos)
{
    struct pending_read test;
    int ends[2], writer_release;
    APIRET close_status, read_status, final_close, final_read;
    char byte = 'X';
    memset(&test, 0, sizeof(test));
    test.dos = dos;
    if (dos) {
        HFILE input, output;
        require(DosCreatePipe(&input, &output, 4096) == NO_ERROR, "create native pending-read pipe");
        ends[0] = input;
        ends[1] = output;
    } else {
        require(pipe(ends) == 0, "create kLIBC pending-read pipe");
    }
    test.fd = ends[0];
    require(DosCreateEventSem(NULL, &test.ready, 0, FALSE) == NO_ERROR, "create reader event");
    require(DosCreateEventSem(NULL, &test.read_done, 0, FALSE) == NO_ERROR, "create read completion event");
    require(DosCreateEventSem(NULL, &test.close_done, 0, FALSE) == NO_ERROR, "create close completion event");
    require(_beginthread(read_pending_pipe, NULL, 128 * 1024, &test) > 0, "start pending reader");
    require(DosWaitEventSem(test.ready, 1000) == NO_ERROR, "reader entered");
    require(DosWaitEventSem(test.read_done, 100) == ERROR_TIMEOUT, "empty pipe blocks reader");
    require(_beginthread(close_pending_pipe, NULL, 128 * 1024, &test) > 0, "start concurrent closer");
    close_status = DosWaitEventSem(test.close_done, 150);
    read_status = DosWaitEventSem(test.read_done, 0);
    writer_release = pipe_io(dos, 1, ends[1], &byte, 1);
    close_pipe(dos, ends[1]);
    final_close = DosWaitEventSem(test.close_done, 1500);
    final_read = DosWaitEventSem(test.read_done, 1500);
    printf("pending-close dos=%d before-release close=%lu read=%lu write=%d after-release close=%lu read=%lu\n",
           dos, (unsigned long)close_status, (unsigned long)read_status, writer_release,
           (unsigned long)final_close, (unsigned long)final_read);
    fflush(stdout);
    require(final_read == NO_ERROR && final_close == NO_ERROR, "release read and close");
    printf("pending-close final-close=%d read=%d errno=%d byte=%d\n",
           test.close_result, test.result, test.read_error, test.byte);
    require(test.close_result == 0, "concurrent close succeeds");
    require(DosCloseEventSem(test.ready) == NO_ERROR && DosCloseEventSem(test.read_done) == NO_ERROR &&
            DosCloseEventSem(test.close_done) == NO_ERROR, "release pending close events");
}

static void transfer_worker(void *argument)
{
    struct transfer *transfer = (struct transfer *)argument;
    char buffer[1024];
    unsigned offset = 0;
    memset(buffer, transfer->byte, sizeof(buffer));
    while (offset < transfer->count) {
        unsigned left = transfer->count - offset;
        int count = pipe_io(transfer->dos, transfer->writing, transfer->fd, buffer,
                            left < sizeof(buffer) ? left : sizeof(buffer));
        int index;
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0) {
            transfer->passed = count < 0 && errno == EPIPE && transfer->allow_broken_pipe;
            break;
        }
        if (!transfer->writing) {
            for (index = 0; index < count; index++)
                if (buffer[index] != transfer->byte)
                    break;
            if (index != count)
                break;
        }
        offset += count;
    }
    if (offset == transfer->count && !transfer->allow_broken_pipe)
        transfer->passed = 1;
    if (!transfer->passed)
        fprintf(stderr, "transfer byte=%c writing=%d completed=%u expected=%u errno=%d\n",
                transfer->byte, transfer->writing, offset, transfer->count, errno);
    close_pipe(transfer->dos, transfer->fd);
}

static TID start_transfer(struct transfer *transfer)
{
    int tid = _beginthread(transfer_worker, NULL, 128 * 1024, transfer);
    require(tid != -1, "start stream worker");
    return (TID)tid;
}

static void join_transfer(TID tid, const struct transfer *transfer)
{
    APIRET rc = DosWaitThread(&tid, DCWW_WAIT);
    require(rc == NO_ERROR || rc == ERROR_INVALID_THREADID, "join stream worker");
    require(transfer->passed, "stream transfer and close");
}

static int child(int dos, int input, int output, int error, int short_read)
{
    struct transfer in = {input, dos, 0, transfer_size, 'I', 0, 0};
    struct transfer out = {output, dos, 1, transfer_size, 'O', short_read, 0};
    struct transfer err = {error, dos, 1, transfer_size, 'E', 0, 0};
    char cwd[512], identity[640];
    PTIB tib;
    PPIB pib;
    int length;
    TID writer, error_writer;

    require(getcwd(cwd, sizeof(cwd)) != NULL, "child cwd");
    require(DosGetInfoBlocks(&tib, &pib) == NO_ERROR, "read OS/2 child identity");
    length = snprintf(identity, sizeof(identity), "%ld %ld %s %s\n",
                      (long)pib->pib_ulpid, (long)pib->pib_ulppid, cwd,
                      getenv("PROCESS_PROBE_MARK") ? getenv("PROCESS_PROBE_MARK") : "absent");
    require(length > 0 && (unsigned)length < sizeof(identity), "format child identity");
    require(pipe_io(dos, 1, output, identity, length) == length, "write child identity");
    writer = start_transfer(&out);
    error_writer = start_transfer(&err);
    transfer_worker(&in);
    require(in.passed, "child stdin transfer");
    join_transfer(writer, &out);
    join_transfer(error_writer, &err);
    return 37;
}

static pid_t start_process(enum backend backend, const char *exe, int *ends,
                           int short_read, const char *leaf, int *failure)
{
    pid_t pid = -1;
    const char *mode = backend == relay_backend ? "child-relay" : "child-posix";
    const char *close_mode = short_read ? "short" : "full";

    if (uses_dos(backend)) {
        char arguments[1024], objects[260];
        static const char environment[] = "PROCESS_PROBE_MARK=inherited\0";
        size_t prefix = strlen(exe) + 1;
        RESULTCODES result;
        int length;
        memcpy(arguments, exe, prefix);
        if (ends) {
            length = snprintf(arguments + prefix, sizeof(arguments) - prefix - 1,
                              "%s %d %d %d %s", backend == dos_relay_backend ? "child-dos-relay" : "child-dos",
                              ends[child_input],
                              ends[child_output], ends[child_error], close_mode);
        } else {
            length = snprintf(arguments + prefix, sizeof(arguments) - prefix - 1, "%s %s", leaf, close_mode);
        }
        require(length > 0 && prefix + length + 1 < sizeof(arguments), "encode DOS arguments");
        arguments[prefix + length + 1] = '\0';
        *failure = DosExecPgm(objects, sizeof(objects), EXEC_ASYNCRESULT,
                              (PCSZ)arguments, (PCSZ)environment, &result, (PCSZ)exe);
        if (*failure == 0)
            pid = (pid_t)result.codeTerminate;
    } else {
        posix_spawn_file_actions_t actions;
        char *args[] = {(char *)exe, (char *)(ends ? mode : leaf), (char *)close_mode, NULL};
        int i;
        *failure = posix_spawn_file_actions_init(&actions);
        if (*failure != 0)
            return -1;
        if (ends) {
            require(posix_spawn_file_actions_adddup2(&actions, ends[child_input], 0) == 0,
                    "spawn child input");
            require(posix_spawn_file_actions_adddup2(&actions, ends[child_output], 1) == 0,
                    "spawn child output");
            require(posix_spawn_file_actions_adddup2(&actions, ends[child_error], 2) == 0,
                    "spawn child error");
            for (i = 0; i < 6; i++)
                require(posix_spawn_file_actions_addclose(&actions, ends[i]) == 0, "spawn close action");
        }
        *failure = posix_spawn(&pid, exe, &actions, NULL, args, environ);
        require(posix_spawn_file_actions_destroy(&actions) == 0, "destroy spawn actions");
    }
    return *failure == 0 ? pid : -1;
}

static int collect(enum backend backend, pid_t pid, int blocking, int *reason, int *code)
{
    if (uses_dos(backend)) {
        PID actual = 0;
        RESULTCODES result;
        APIRET rc = DosWaitChild(DCWA_PROCESS, blocking ? DCWW_WAIT : DCWW_NOWAIT,
                                 &result, &actual, (PID)pid);
        if (rc == ERROR_CHILD_NOT_COMPLETE)
            return 0;
        if (rc == ERROR_WAIT_NO_CHILDREN || rc == ERROR_INVALID_PROCID)
            return -1;
        require(rc == NO_ERROR && actual == (PID)pid, "reap the specified DOS child");
        *reason = result.codeTerminate;
        *code = result.codeResult;
    } else {
        int status;
        pid_t actual;
        do {
            actual = waitpid(pid, &status, blocking ? 0 : WNOHANG);
        } while (actual == -1 && errno == EINTR);
        if (actual == 0)
            return 0;
        if (actual == -1 && errno == ECHILD)
            return -1;
        require(actual == pid, "reap the specified kLIBC child");
        require(WIFEXITED(status) || WIFSIGNALED(status), "terminal kLIBC status");
        *reason = WIFEXITED(status) ? 0 : 1;
        *code = WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status);
    }
    return 1;
}

static int terminate(enum backend backend, pid_t pid)
{
    if (uses_dos(backend))
        return (int)DosKillProcess(DKP_PROCESS, (PID)pid);
    return kill(pid, SIGKILL) == 0 ? 0 : errno;
}

static int finish_after_request(enum backend backend, pid_t pid, int destroy,
                                int *reason, int *code)
{
    int status = collect(backend, pid, 0, reason, code);
    int requested = 0;
    require(status >= 0, "observe owned child before destroy");
    if (status == 0) {
        if (destroy) {
            int rc = terminate(backend, pid);
            require(rc == 0 || rc == (uses_dos(backend) ? ERROR_INVALID_PROCID : ESRCH),
                    "destroy failure other than concurrent exit");
            requested = rc == 0 ? 1 : -1;
        }
        require(collect(backend, pid, 1, reason, code) == 1, "reap owned child");
    }
    return requested;
}

static void run_helper_control(const char *exe, int command_fd, int result_fd)
{
    int result[4], error, bytes;
    pid_t payload;
    char command = 0;
    require(DosSetFHState(command_fd, OPEN_FLAGS_NOINHERIT) == NO_ERROR &&
            DosSetFHState(result_fd, OPEN_FLAGS_NOINHERIT) == NO_ERROR, "keep control ends out of payload");
    payload = start_process(dos_backend, exe, NULL, 0, "peer", &error);
    require(payload > 0, "start controlled payload");
    result[0] = payload;
    require(pipe_io(1, 1, result_fd, result, sizeof(result[0])) == sizeof(result[0]),
            "publish controlled payload identity");
    bytes = pipe_io(1, 0, command_fd, &command, 1);
    require(bytes == 0 || (bytes == 1 && command == 'D'), "read helper destroy or EOF");
    result[1] = finish_after_request(dos_backend, payload, command == 'D', &result[2], &result[3]);
    require(collect(dos_backend, payload, 0, &error, &bytes) == -1, "helper reaps payload exactly once");
    require(pipe_io(1, 1, result_fd, result, sizeof(result)) == sizeof(result), "publish terminal status");
    close_pipe(1, command_fd);
    close_pipe(1, result_fd);
}

static void check_helper_control(const char *exe)
{
    int iteration;
    for (iteration = 0; iteration < 3; iteration++) {
        HFILE command_read, command_write, status_read, status_write;
        int result[4], payload, error, reason, code;
        pid_t helper;
        char args[96], destroy = 'D';
        require(DosCreatePipe(&command_read, &command_write, 4096) == NO_ERROR &&
                DosCreatePipe(&status_read, &status_write, 4096) == NO_ERROR, "create helper control pipes");
        require(DosSetFHState(command_write, OPEN_FLAGS_NOINHERIT) == NO_ERROR &&
                DosSetFHState(status_read, OPEN_FLAGS_NOINHERIT) == NO_ERROR, "keep parent control ends private");
        snprintf(args, sizeof(args), "helper-control %lu %lu",
                 (unsigned long)command_read, (unsigned long)status_write);
        helper = start_process(dos_backend, exe, NULL, 0, args, &error);
        require(helper > 0, "launch controlled helper");
        close_pipe(1, command_read);
        close_pipe(1, status_write);
        require(pipe_io(1, 0, status_read, &payload, sizeof(payload)) == sizeof(payload) &&
                payload > 0 && payload != helper, "separate helper and payload identity");
        if (iteration == 1)
            DosSleep(400);
        if (iteration != 2)
            require(pipe_io(1, 1, command_write, &destroy, 1) == 1, "request destroy through helper");
        close_pipe(1, command_write);
        require(pipe_io(1, 0, status_read, result, sizeof(result)) == sizeof(result) &&
                result[0] == payload, "receive terminal result for payload");
        close_pipe(1, status_read);
        require(collect(dos_backend, helper, 1, &reason, &code) == 1 && reason == 0 && code == 0,
                "reap helper after payload");
        printf("helper case=%d helper=%ld payload=%d destroy=%d reason=%d code=%d\n",
               iteration, (long)helper, payload, result[1], result[2], result[3]);
        if (iteration == 0)
            require(result[1] == 1 && (result[2] != 0 || result[3] == 127), "terminate live payload");
        else
            require(result[1] == 0 && result[2] == 0 && result[3] == 19, "preserve natural payload exit");
    }
}

struct contract_launch {
    const char *exe;
    const char *args;
    HEV ready;
    pid_t pid;
};

static void launch_contract_child(void *argument)
{
    struct contract_launch *launch = argument;
    int error;
    require(DosWaitEventSem(launch->ready, 2000) == NO_ERROR, "release concurrent launch");
    launch->pid = start_process(dos_backend, launch->exe, NULL, 0, launch->args, &error);
    require(launch->pid > 0, "start concurrent DOS child");
}

static void check_inheritance_and_arguments(const char *exe)
{
    HFILE inherited, protected;
    struct contract_launch launches[2];
    char args[100];
    HEV ready;
    TID workers[2];
    int i, reason, code;
    require(DosCreatePipe(&inherited, &protected, 4096) == NO_ERROR, "create inheritance sentinels");
    require(DosSetFHState(protected, OPEN_FLAGS_NOINHERIT) == NO_ERROR, "protect sentinel");
    require(DosCreateEventSem(NULL, &ready, 0, FALSE) == NO_ERROR, "create concurrent launch gate");
    snprintf(args, sizeof(args), "contract-child \"two words\" \"\" %lu %lu",
             (unsigned long)inherited, (unsigned long)protected);
    for (i = 0; i < 2; i++) {
        int tid;
        launches[i] = (struct contract_launch){exe, args, ready, 0};
        tid = _beginthread(launch_contract_child, NULL, 128 * 1024, &launches[i]);
        require(tid > 0, "start concurrent launcher");
        workers[i] = (TID)tid;
    }
    require(DosPostEventSem(ready) == NO_ERROR, "allow both launchers to proceed");
    for (i = 0; i < 2; i++) {
        APIRET rc = DosWaitThread(&workers[i], DCWW_WAIT);
        require(rc == NO_ERROR || rc == ERROR_INVALID_THREADID, "join concurrent launcher");
        require(collect(dos_backend, launches[i].pid, 1, &reason, &code) == 1 && reason == 0 && code == 0,
                "reap quoted-argument and inheritance fixture");
    }
    require(launches[0].pid != launches[1].pid, "distinguish concurrent children");
    require(DosCloseEventSem(ready) == NO_ERROR, "close concurrent launch gate");
    close_pipe(1, inherited);
    close_pipe(1, protected);
    puts("PASS concurrent children received quoted and empty arguments and inherited the unprotected handle");
}

static void check_merged_stream(const char *exe)
{
    HFILE reader, writer;
    int count = 0, error, reason, code;
    pid_t helper;
    char args[64], bytes[3];
    require(DosCreatePipe(&reader, &writer, 4096) == NO_ERROR, "create merged stream");
    require(DosSetFHState(reader, OPEN_FLAGS_NOINHERIT) == NO_ERROR, "keep merged reader in parent");
    snprintf(args, sizeof(args), "merged-helper %lu", (unsigned long)writer);
    helper = start_process(dos_backend, exe, NULL, 0, args, &error);
    require(helper > 0, "launch merged stream helper");
    close_pipe(1, writer);
    while (count < (int)sizeof(bytes)) {
        int received = pipe_io(1, 0, reader, bytes + count, sizeof(bytes) - count);
        require(received >= 0, "read merged stream");
        if (received == 0)
            break;
        count += received;
    }
    require(count == 2 && bytes[0] == 'O' && bytes[1] == 'E', "receive ordered stdout and stderr then EOF");
    close_pipe(1, reader);
    require(collect(dos_backend, helper, 1, &reason, &code) == 1 && reason == 0 && code == 0,
            "reap merged stream helper");
    puts("PASS merged stdout and stderr followed by EOF");
}

static void check_streams(enum backend backend, const char *exe, const char *parent_dir, int short_read)
{
    struct transfer transfers[3];
    TID workers[3];
    int dos = uses_dos(backend);
    int ends[6], i, n = 0, error, reason, code;
    char identity[640], cwd[512], marker[64], after[512];
    long child_pid, child_parent;
    pid_t launched;

    for (i = 0; i < 6; i += 2) {
        if (dos) {
            HFILE read_handle, write_handle;
            require(DosCreatePipe(&read_handle, &write_handle, 4096) == NO_ERROR, "create DOS pipe");
            ends[i] = read_handle;
            ends[i + 1] = write_handle;
        } else {
            require(pipe(&ends[i]) == 0, "create kLIBC pipe");
        }
    }
    if (dos) {
        require(DosSetFHState(ends[input_end], OPEN_FLAGS_NOINHERIT) == 0, "protect parent stdin");
        require(DosSetFHState(ends[output_end], OPEN_FLAGS_NOINHERIT) == 0, "protect parent stdout");
        require(DosSetFHState(ends[error_end], OPEN_FLAGS_NOINHERIT) == 0, "protect parent stderr");
    }
    launched = start_process(backend, exe, ends, short_read, NULL, &error);
    if (launched <= 0)
        fprintf(stderr, "launch error=%d\n", error);
    require(launched > 0, "launch pipe child");
    close_pipe(dos, ends[child_input]);
    close_pipe(dos, ends[child_output]);
    close_pipe(dos, ends[child_error]);
    require(getcwd(after, sizeof(after)) && strcmp(after, parent_dir) == 0, "unchanged parent cwd");
    while (n < (int)sizeof(identity) - 1) {
        require(pipe_io(dos, 0, ends[output_end], &identity[n], 1) == 1, "read child identity");
        if (identity[n++] == '\n')
            break;
    }
    identity[n] = '\0';
    require(sscanf(identity, "%ld %ld %511s %63s", &child_pid, &child_parent, cwd, marker) == 4,
            "decode child identity");
    require(strcmp(marker, "inherited") == 0, "inherit child environment");
    printf("identity launched=%ld observed=%ld parent=%ld cwd=%s short=%d\n",
           (long)launched, child_pid, child_parent, cwd, short_read);
    fflush(stdout);
    if (backend == dos_backend || backend == spawn_backend)
        require(child_pid == launched && child_parent == getpid() && strcmp(cwd, parent_dir) == 0,
                "direct child ownership and cwd");
    else {
        require(strlen(cwd) >= 9 && strcasecmp(cwd + strlen(cwd) - 9, "child-dir") == 0,
                "relay child working directory");
        require(child_pid != launched && child_parent == launched, "helper owns the payload");
    }

    transfers[0] = (struct transfer){ends[input_end], dos, 1, transfer_size, 'I', 0, 0};
    transfers[1] = (struct transfer){ends[output_end], dos, 0, short_read ? short_size : transfer_size, 'O', 0, 0};
    transfers[2] = (struct transfer){ends[error_end], dos, 0, transfer_size, 'E', 0, 0};
    for (i = 0; i < 3; i++)
        workers[i] = start_transfer(&transfers[i]);
    for (i = 0; i < 3; i++)
        join_transfer(workers[i], &transfers[i]);

    require(collect(backend, launched, 1, &reason, &code) == 1, "reap stream child");
    printf("completion reason=%d code=%d\n", reason, code);
    require(reason == 0 && code == 37, "retain nonzero child exit code");
    require(collect(backend, launched, 0, &reason, &code) == -1, "child reaped exactly once");
    printf("PASS streams stdin=%d stdout=%d stderr=%d\n",
           transfer_size, short_read ? short_size : transfer_size, transfer_size);
}

static void check_reaping(enum backend backend, const char *exe)
{
    int iteration, error, reason, code, natural = 0, killed = 0, kill_races = 0, killed_exit_127 = 0;
    pid_t pending;

    require(start_process(backend, "absent-probe.exe", NULL, 0, "exit", &error) == -1 &&
            error != 0, "failed creation produces no child");
    for (iteration = 0; iteration < 8; iteration++) {
        pid_t peer = start_process(backend, exe, NULL, 0, "peer", &error);
        pid_t pid = start_process(backend, exe, NULL, 0, "exit", &error);
        int requested;
        require(peer > 0 && pid > 0 && peer != pid, "distinct owned children");
        DosSleep(iteration * 15);
        requested = finish_after_request(backend, pid, 1, &reason, &code);
        kill_races += requested == -1;
        printf("race %d destroy=%d reason=%d code=%d\n", iteration, requested, reason, code);
        fflush(stdout);
        if (reason == 0 && code == 127 && requested == 1 && uses_dos(backend)) {
            killed_exit_127++;
        } else if (reason == 0) {
            require(code == 37, "normal exit code in race");
            natural++;
        } else {
            killed++;
        }
        require(collect(backend, pid, 0, &reason, &code) == -1, "no second exit result");
        require(collect(backend, peer, 1, &reason, &code) == 1 && reason == 0 && code == 19,
                "specified child wait did not consume sibling");
    }
    printf("PASS reaping natural=%d killed=%d kill-races=%d kill-then-exit-127=%d\n",
           natural, killed, kill_races, killed_exit_127);

    pending = start_process(backend, exe, NULL, 0, "exit", &error);
    require(pending > 0, "start child whose result remains pending");
    DosSleep(100);
    for (iteration = 0; iteration < 16; ++iteration) {
        pid_t churn = start_process(backend, exe, NULL, 0, "quick-exit", &error);
        require(churn > 0 && churn != pending, "foreign launch keeps pending child identity distinct");
        require(collect(backend, churn, 1, &reason, &code) == 1 && reason == 0 && code == 23,
                "reap churn child independently");
    }
    require(collect(backend, pending, 1, &reason, &code) == 1 && reason == 0 && code == 37,
            "retain pending exit status during child churn");
    printf("PASS pending result retained across %d launches\n", iteration);
}

int main(int argc, char **argv)
{
    char exe[512], cwd[512];
    enum backend backend;
    struct parent_observer observer;
    struct parent_state final;
    int observer_id;
    TID observer_tid;
    APIRET rc;

    signal(SIGPIPE, SIG_IGN);
    require(argc >= 2, "select a probe mode");
    if (strcmp(argv[1], "child-posix") == 0)
        return child(0, 0, 1, 2, strcmp(argv[2], "short") == 0);
    if (strcmp(argv[1], "child-dos") == 0)
        return child(1, atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), strcmp(argv[5], "short") == 0);
    if (strcmp(argv[1], "helper-control") == 0) {
        run_helper_control(argv[0], atoi(argv[2]), atoi(argv[3]));
        return 0;
    }
    if (strcmp(argv[1], "contract-child") == 0) {
        ULONG type, device;
        require(argc == 7 && strcmp(argv[2], "two words") == 0 && argv[3][0] == '\0',
                "decode quoted and empty arguments");
        require(DosQueryHType(atoi(argv[4]), &type, &device) == NO_ERROR && (type & 0x7f) == 2,
                "inherit unprotected sentinel");
        require(DosQueryHType(atoi(argv[5]), &type, &device) == ERROR_INVALID_HANDLE,
                "exclude protected sentinel");
        return 0;
    }
    if (strcmp(argv[1], "merged-helper") == 0) {
        int fd, error, reason, code;
        HFILE source = atoi(argv[2]);
        pid_t payload;
        for (fd = 1; fd <= 2; fd++) {
            HFILE target = fd;
            require(DosDupHandle(source, &target) == NO_ERROR &&
                    DosSetFHState(target, 0) == NO_ERROR, "duplicate merged writer");
        }
        close_pipe(1, source);
        payload = start_process(dos_backend, argv[0], NULL, 0, "merged-child", &error);
        require(payload > 0 && collect(dos_backend, payload, 1, &reason, &code) == 1 &&
                reason == 0 && code == 0, "run merged stream payload");
        return 0;
    }
    if (strcmp(argv[1], "merged-child") == 0) {
        char output = 'O', error = 'E';
        require(pipe_io(1, 1, 1, &output, 1) == 1 && pipe_io(1, 1, 2, &error, 1) == 1,
                "write merged stream bytes");
        return 0;
    }
    if (strcmp(argv[1], "child-dos-relay") == 0) {
        pid_t payload;
        int fd, failure, reason, code;
        require(chdir("child-dir") == 0, "change DOS helper cwd");
        for (fd = 0; fd < 3; fd++) {
            HFILE target = fd;
            HFILE source = atoi(argv[fd + 2]);
            require(DosDupHandle(source, &target) == NO_ERROR && target == (HFILE)fd,
                    "map inherited pipe in the DOS helper");
            require(DosSetFHState(target, 0) == NO_ERROR, "inherit mapped stream in payload");
            require(DosClose(source) == NO_ERROR, "close original helper stream");
        }
        payload = start_process(dos_backend, argv[0], NULL, strcmp(argv[5], "short") == 0,
                                "child-posix", &failure);
        require(payload > 0, "start payload from DOS helper");
        require(collect(dos_backend, payload, 1, &reason, &code) == 1 && reason == 0,
                "reap payload from DOS helper");
        return code;
    }
    if (strcmp(argv[1], "child-relay") == 0) {
        char *args[] = {argv[0], "child-posix", argv[2], NULL};
        require(chdir("child-dir") == 0, "change relay cwd");
        execv(argv[0], args);
        require(0, "relay execv");
    }
    if (strcmp(argv[1], "exit") == 0) {
        DosSleep(45);
        return 37;
    }
    if (strcmp(argv[1], "peer") == 0) {
        DosSleep(120);
        return 19;
    }
    if (strcmp(argv[1], "quick-exit") == 0)
        return 23;
    if (strcmp(argv[1], "close-dos") == 0 || strcmp(argv[1], "close-spawn") == 0) {
        check_pending_close(strcmp(argv[1], "close-dos") == 0);
        return 0;
    }
    if (strcmp(argv[1], "dos") == 0)
        backend = dos_backend;
    else if (strcmp(argv[1], "relay") == 0)
        backend = relay_backend;
    else if (strcmp(argv[1], "dos-relay") == 0)
        backend = dos_relay_backend;
    else
        backend = spawn_backend;
    require(getcwd(cwd, sizeof(cwd)) != NULL, "get parent cwd");
    if (strlen(argv[0]) >= 2 && argv[0][1] == ':')
        require(snprintf(exe, sizeof(exe), "%s", argv[0]) < (int)sizeof(exe), "absolute executable path");
    else
        require(snprintf(exe, sizeof(exe), "%s/%s", cwd, argv[0]) < (int)sizeof(exe), "joined executable path");
    require(setenv("PROCESS_PROBE_MARK", "inherited", 1) == 0, "set environment sentinel");
    if (strcmp(argv[1], "contracts") == 0) {
        check_inheritance_and_arguments(exe);
        check_merged_stream(exe);
        return 0;
    }
    memset(&observer, 0, sizeof(observer));
    parent_snapshot(&observer.initial);
    require(DosCreateEventSem(NULL, &observer.stop, 0, FALSE) == NO_ERROR, "create observer event");
    observer_id = _beginthread(observe_parent, NULL, 128 * 1024, &observer);
    require(observer_id > 0, "start parent observer");
    printf("parent mode=%s pid=%ld cwd=%s\n", argv[1], (long)getpid(), cwd);
    fflush(stdout);
    check_streams(backend, exe, cwd, 0);
    check_streams(backend, exe, cwd, 1);
    if (backend == dos_backend || backend == spawn_backend)
        check_reaping(backend, exe);
    else if (backend == dos_relay_backend)
        check_helper_control(exe);
    require(getcwd(exe, sizeof(exe)) && strcmp(exe, cwd) == 0, "parent cwd after all probes");
    parent_snapshot(&final);
    require(DosPostEventSem(observer.stop) == NO_ERROR, "stop parent observer");
    observer_tid = (TID)observer_id;
    rc = DosWaitThread(&observer_tid, DCWW_WAIT);
    require(rc == NO_ERROR || rc == ERROR_INVALID_THREADID, "join parent observer");
    require(DosCloseEventSem(observer.stop) == NO_ERROR, "close observer event");
    printf("parent observer samples=%u changes=%u\n", observer.samples, observer.changes);
    if (observer.changes) {
        int fd;
        printf("parent cwd initial=%s during=%s final=%s\n",
               observer.initial.cwd, observer.first_change.cwd, final.cwd);
        for (fd = 0; fd < 3; fd++)
            printf("handle=%d initial=%lu/%lu/%lu during=%lu/%lu/%lu final=%lu/%lu/%lu\n", fd,
                   (unsigned long)observer.initial.handle_rc[fd],
                   (unsigned long)observer.initial.handle_type[fd],
                   (unsigned long)observer.initial.handle_device[fd],
                   (unsigned long)observer.first_change.handle_rc[fd],
                   (unsigned long)observer.first_change.handle_type[fd],
                   (unsigned long)observer.first_change.handle_device[fd],
                   (unsigned long)final.handle_rc[fd], (unsigned long)final.handle_type[fd],
                   (unsigned long)final.handle_device[fd]);
    }
    require(observer.samples > 0 && observer.changes == 0 &&
            memcmp(&final, &observer.initial, sizeof(final)) == 0, "parent DOS cwd and standard handle types");
    return 0;
}
