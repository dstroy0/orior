// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_daemon_main.c: the daemon's arguments and main
// the internal header comes first, since it sets the macros of the system before any header
#include "tessera_daemon_internal.h"

#include "../../../../../includes/platform/platform.h"
#include "../../engine_note.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#include <sddl.h>
// the service, the token of a pipe's client and the security of the pipe are advapi32's
#pragma comment(lib, "advapi32.lib")
#endif

// the daemon itself, run by hand, or by the service's main on Windows
static int daemon_run(int count, char **arguments);

_Alignas(8) static const char s_daemon_lock_file[] = "daemon.lock";
_Alignas(8) static const
    char s_daemon_usage[] = "  tessera daemon: [--service] --idle <microseconds|never> --state <folder>\n";
_Alignas(8) static const char s_daemon_no_state[] = "  tessera daemon: no state directory could be made\n";
_Alignas(8) static const char s_daemon_gpu_unmeasured[] = "  tessera daemon: this GPU could not be measured, and is not "
                                                          "gated: ";
_Alignas(8) static const
    char s_daemon_long_socket[] = "  tessera daemon: the socket path is longer than a Unix socket allows: ";
_Alignas(8) static const char s_daemon_unbound[] = "  tessera daemon: this socket could not be bound: ";
_Alignas(8) static const char s_daemon_answered[] = "  tessera daemon: another daemon already answers at this socket: ";
_Alignas(8) static const char s_daemon_no_cores[] =
    "  tessera daemon: the host's cores could not be read, and no processor could be given to jobs\n";
#if defined(_WIN32)
_Alignas(8) static const char s_daemon_no_pipe[] = "  tessera daemon: the next pipe instance could not be made\n";
_Alignas(8) static const char s_daemon_not_reverted[] =
    "  tessera daemon: it could not stop acting as a peer's user, and ends rather than act as that user\n";
_Alignas(8) static const char s_daemon_no_security[] = "  tessera daemon: the security of its pipe could not be made\n";
// The security of the pipe. SYSTEM and the pipe's owner, the daemon's own user, have every right. Every user that
// signed in reads and writes, with no right to create an instance of the pipe (FILE_CREATE_PIPE_INSTANCE). A process
// of another user then creates no pipe of the same name beside the daemon's. No right comes down from above it
_Alignas(8) static const char s_daemon_pipe_security[] = "D:P(A;;GA;;;SY)(A;;GA;;;OW)(A;;0x0012019b;;;AU)";
// the name of the service, which the service manager knows the daemon by
_Alignas(8) static char s_daemon_service_name[] = TESSERA_SERVICE_NAME;
#endif

// the bytes that name a user before the seal: a tag of the kind of name, then the name. The tag keeps a uid and a SID
// apart, and the most is the tag and the longest SID of Windows, 68 bytes
#define DAEMON_OWNER_TAG 4u
#define DAEMON_OWNER_NAME_BYTES (DAEMON_OWNER_TAG + 68u)

// The owner of a peer: the seal of the user that the system names for the peer's process. The daemon reads the user
// from the kernel as the peer connects, never from a frame. A peer then reaches no job and no tracked peak of
// another user. 1, or 0 where the seal fails
static int daemon_peer_owner(EngineSignum *owner, const char tag[DAEMON_OWNER_TAG], const unsigned char *name,
                             unsigned int bytes)
{
    _Alignas(8) unsigned char named[DAEMON_OWNER_NAME_BYTES];
    if (bytes > (DAEMON_OWNER_NAME_BYTES - DAEMON_OWNER_TAG))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = named, .src = tag, .bytes = DAEMON_OWNER_TAG);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = named + DAEMON_OWNER_TAG, .src = name, .bytes = bytes);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = sizeof(error), .val = 0);
    const ObsignatioSealRequest seal = {named, DAEMON_OWNER_TAG + bytes, owner->bytes, &error};
    return obsignatio_seal(&seal) == 0L;
}

#if defined(_WIN32)
// Where the daemon runs as a service: its handle with the service manager, its status, and the words that the service
// runs it with. The handle is NULL where the daemon runs by hand
static SERVICE_STATUS_HANDLE s_daemon_service;
static SERVICE_STATUS s_daemon_status;
static int s_daemon_count;
static char **s_daemon_arguments;

void daemon_service_status_set(DWORD state)
{
    if (s_daemon_service == NULL)
    {
        return;
    }
    s_daemon_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    s_daemon_status.dwCurrentState = state;
    s_daemon_status.dwControlsAccepted =
        (state == SERVICE_RUNNING) ? (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_PRESHUTDOWN) : 0u;
    // a stop that jobs hold moves its count on with each beat, and the manager waits two beats for the next
    s_daemon_status.dwCheckPoint = (state == SERVICE_STOP_PENDING) ? (s_daemon_status.dwCheckPoint + 1u) : 0u;
    s_daemon_status.dwWaitHint =
        (state == SERVICE_STOP_PENDING) ? (DWORD)((2ULL * TESSERA_DAEMON_STOP_BEAT) / 1000ULL) : 0u;
    (void)SetServiceStatus(s_daemon_service, &s_daemon_status);
}

// A control of the service manager. A stop, and the stop before the system shuts down, ask the daemon to stop. It ends
// once its jobs end, and its own thread tells the manager so
static DWORD WINAPI daemon_service_heard(DWORD control, DWORD type, LPVOID data, LPVOID context)
{
    (void)type;
    (void)data;
    (void)context;
    if ((control == SERVICE_CONTROL_STOP) || (control == SERVICE_CONTROL_PRESHUTDOWN))
    {
        daemon_stop_asked();
        return NO_ERROR;
    }
    return (control == SERVICE_CONTROL_INTERROGATE) ? NO_ERROR : ERROR_CALL_NOT_IMPLEMENTED;
}

// The service's main, which the service manager calls on a thread of its own. The daemon runs with the words of its
// service. A daemon that returns failed, and the manager hears its code
static void WINAPI daemon_service_main(DWORD count, LPSTR *words)
{
    (void)count;
    (void)words;
    s_daemon_service = RegisterServiceCtrlHandlerExA(s_daemon_service_name, daemon_service_heard, NULL);
    if (s_daemon_service == NULL)
    {
        return;
    }
    s_daemon_status.dwWin32ExitCode = NO_ERROR;
    daemon_service_status_set(SERVICE_START_PENDING);
    const int code = daemon_run(s_daemon_count, s_daemon_arguments);
    s_daemon_status.dwWin32ExitCode = ERROR_SERVICE_SPECIFIC_ERROR;
    // Explicit cast carries the daemon's exit code, a small positive number, to the manager's word
    s_daemon_status.dwServiceSpecificExitCode = (DWORD)code;
    daemon_service_status_set(SERVICE_STOPPED);
}

// The user of the pipe's client. The daemon acts as the client only long enough to read the user of its token, and
// stops at once. A daemon that cannot return to its own user ends, since it would else act for the next peer with
// that user's rights. 1, or 0 where the user does not read
static int daemon_pipe_owner(HANDLE pipe, EngineSignum *owner)
{
    if (!ImpersonateNamedPipeClient(pipe))
    {
        return 0;
    }
    HANDLE token = NULL;
    const int opened = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) != 0;
    if (!RevertToSelf())
    {
        platform_terminal_write(1, s_daemon_not_reverted,
                                (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg,
                                                               .src = s_daemon_not_reverted,
                                                               .cap = PLATFORM_TEXT_TO_TERMINATOR));
        platform_process_ended(1);
    }
    // the user of the token: TOKEN_USER, then its SID, at most the longest SID
    _Alignas(8) unsigned char user[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    DWORD length = 0u;
    const int read = opened && GetTokenInformation(token, TokenUser, user, (DWORD)sizeof(user), &length);
    if (opened)
    {
        CloseHandle(token);
    }
    const PSID sid = read ? ((const TOKEN_USER *)user)->User.Sid : NULL;
    return read && IsValidSid(sid) &&
           daemon_peer_owner(owner, "sid", (const unsigned char *)sid, (unsigned int)GetLengthSid(sid));
}
#endif

// The devices of the system opened at their index in the ledger: the host's processors at index 0, then every GPU that
// NVML lists. The call notes a GPU whose memory does not measure and leaves it out. 0 where the host's cores do not
// read
static int daemon_devices_open(void)
{
    TesseraDaemonDevice *const host = &g_daemon.devices[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = host, .bytes = sizeof(*host), .val = 0);
    host->luid_known = 1;
    host->measure = tessera_measure_open(host->device, 0ULL);
    if (host->measure == NULL)
    {
        return 0;
    }
    g_daemon.device_count = 1u;
    unsigned char listed[TESSERA_LEDGER_DEVICES - 1u][TESSERA_DEVICE_BYTES];
    const unsigned int gpus = tessera_measure_devices(listed, TESSERA_LEDGER_DEVICES - 1u);
    for (unsigned int at = 0u; at < gpus; at += 1u)
    {
        TesseraDaemonDevice *const gpu = &g_daemon.devices[g_daemon.device_count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = gpu, .bytes = sizeof(*gpu), .val = 0);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = gpu->device, .src = listed[at], .bytes = TESSERA_DEVICE_BYTES);
        gpu->measure = tessera_measure_open(gpu->device, 0ULL);
        if (gpu->measure == NULL)
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, s_daemon_gpu_unmeasured);
            tessera_bytes_hex(&engine_note.line, gpu->device, TESSERA_DEVICE_BYTES);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
            continue;
        }
        g_daemon.device_count += 1u;
    }
    return 1;
}

#if !defined(_WIN32)
// SIGTERM from the service manager, or SIGINT from the terminal: the daemon stops once its jobs end
static void daemon_stop_heard(int number)
{
    (void)number;
    daemon_stop_asked();
}
#endif

int program_main(int count, char **arguments)
{
#if defined(_WIN32)
    // `--service` first: the service manager started the daemon, and runs it through its own dispatcher
    if ((count > 1) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = arguments[1], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = "--service", .ci = EMBED_FALSE))
    {
        s_daemon_count = count - 1;
        s_daemon_arguments = arguments + 1;
        SERVICE_TABLE_ENTRYA services[2] = {{s_daemon_service_name, daemon_service_main}, {NULL, NULL}};
        return StartServiceCtrlDispatcherA(services) ? 0 : 1;
    }
#endif
    return daemon_run(count, arguments);
}

// The daemon's arguments, then its state: the folder, the ledger and the history. 1 where each reads, or 0 with the
// code that the daemon ends with in *code
static int daemon_state_opened(int count, char **arguments, int *code)
{
    unsigned long long idle = 0ULL;
    if (!daemon_arguments(count, arguments, &idle, g_daemon.root))
    {
        {
            const char *const error_text = s_daemon_usage;
            platform_terminal_write(1, error_text,
                                    (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
        *code = 2;
        return 0;
    }
    if (!platform_folders_made(g_daemon.root, TESSERA_DAEMON_FOLDER_MODE) ||
        !tessera_path_endpoint(g_daemon.endpoint, ENGINE_PATH_CAPACITY))
    {
        {
            const char *const error_text = s_daemon_no_state;
            platform_terminal_write(1, error_text,
                                    (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
        *code = daemon_error();
        return 0;
    }
    // the daemon reads its history before the endpoint exists: no client reaches a daemon that then errors on it
    if (!tessera_ledger_open(&g_daemon.ledger))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera daemon: the ledger could not be opened");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        *code = daemon_error();
        return 0;
    }
    g_daemon.ledger.next_identity = daemon_wall();
    if (!daemon_history_load() || !tessera_ledger_idle(&g_daemon.ledger, daemon_now(), idle))
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "  tessera daemon: the history in ");
            mmgr_line_put(&engine_note.line, g_daemon.root);
            mmgr_line_put(&engine_note.line, " could not be read");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        *code = daemon_error();
        return 0;
    }
    return 1;
}

#if defined(_WIN32)
// The security of the pipe, then its first instance at the endpoint. 1 with the instance in the handle that
// the caller gives, or 0
static int daemon_pipe_made(SECURITY_ATTRIBUTES *security, HANDLE *listening)
{
    // the descriptor lives as long as the process, and every instance of the pipe takes it
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorA(s_daemon_pipe_security, SDDL_REVISION_1,
                                                              &security->lpSecurityDescriptor, NULL))
    {
        {
            const char *const error_text = s_daemon_no_security;
            platform_terminal_write(1, error_text,
                                    (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
        return 0;
    }
    *listening =
        CreateNamedPipeA(g_daemon.endpoint, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                         PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                         PIPE_UNLIMITED_INSTANCES, TESSERA_FRAME_BYTES, TESSERA_FRAME_BYTES, 0u, security);
    return *listening != INVALID_HANDLE_VALUE;
}

// The daemon's connections: each client's pipe goes to a peer of its own, and a new instance waits for the next. It
// returns 1 once the system makes no new instance
static int daemon_pipes_served(HANDLE listening, SECURITY_ATTRIBUTES *security)
{
    for (;;)
    {
        OVERLAPPED connecting;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &connecting, .bytes = sizeof(connecting), .val = 0);
        connecting.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
        DWORD moved = 0u;
        const int connected =
            (connecting.hEvent != NULL) &&
            (ConnectNamedPipe(listening, &connecting) || (GetLastError() == ERROR_PIPE_CONNECTED) ||
             ((GetLastError() == ERROR_IO_PENDING) && GetOverlappedResult(listening, &connecting, &moved, TRUE)));
        if (connecting.hEvent != NULL)
        {
            CloseHandle(connecting.hEvent);
        }
        ULONG pid = 0u;
        // once the system asks the daemon to stop, it takes no new connection, and the client errs
        TesseraPeer *const peer =
            (connected && !daemon_stopping())
                ? (TesseraPeer *)platform_cell_cleared(1u, sizeof(TesseraPeer), platform_place_g_program_owner, 0)
                : NULL;
        const int named = (peer != NULL) && GetNamedPipeClientProcessId(listening, &pid) &&
                          daemon_pipe_owner(listening, &peer->owner);
        if (named)
        {
            peer->pipe = listening;
            peer->wake = CreateEventA(NULL, FALSE, FALSE, NULL);
        }
        if (!named || (peer->wake == NULL) || !daemon_peer_start(peer, pid))
        {
            DisconnectNamedPipe(listening);
            CloseHandle(listening);
            platform_cell_released(peer, platform_place_g_program_owner);
        }
        listening = CreateNamedPipeA(g_daemon.endpoint, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
                                     PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                     PIPE_UNLIMITED_INSTANCES, TESSERA_FRAME_BYTES, TESSERA_FRAME_BYTES, 0u, security);
        if (listening == INVALID_HANDLE_VALUE)
        {
            {
                const char *const error_text = s_daemon_no_pipe;
                platform_terminal_write(1, error_text,
                                        (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR));
            }
            return 1;
        }
    }
}
#else
// A note of the daemon's endpoint: what failed, then the path
static void daemon_endpoint_noted(const char *failed)
{
    EngineNote engine_note;
    engine_note_begun(&engine_note);
    mmgr_line_put(&engine_note.line, failed);
    mmgr_line_put(&engine_note.line, g_daemon.endpoint);
    mmgr_line_ch(&engine_note.line, '\n');
    engine_note_written(&engine_note);
}

// The daemon's lock, then its socket: the one that the service manager handed over, or one that the daemon binds at the
// endpoint. 1 with the socket in the word that the caller gives, or 0 with the code that the daemon ends with in *code.
// Another daemon that holds the lock ends this one with 0
static int daemon_socket_bound(int *listening, int *code)
{
    *code = 1;
    char lock_path[ENGINE_PATH_CAPACITY];
    const int lock = daemon_state_file(s_daemon_lock_file, lock_path)
                         ? kernel_open(lock_path, KERNEL_O_RDWR | KERNEL_O_CREAT, 0600)
                         : -1;
    if ((lock < 0) || (kernel_flock(lock, KERNEL_LOCK_EX | KERNEL_LOCK_NB) != 0))
    {
        *code = 0;
        return 0;
    }
    *listening = g_daemon.listening;
    if (g_daemon.socket_activated)
    {
        return 1;
    }
    KernelAddressLocal address;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &address, .bytes = sizeof(address), .val = 0);
    address.sun_family = KERNEL_AF_UNIX;
    const unsigned long long length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = g_daemon.endpoint, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (length >= sizeof(address.sun_path))
    {
        daemon_endpoint_noted(s_daemon_long_socket);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = address.sun_path, .src = g_daemon.endpoint, .bytes = length + 1u);
    // a daemon that answers at the system's socket, or systemd's socket, may occupy the path
    const int probe = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    const int answered = (probe >= 0) && (kernel_connect(probe, (const void *)&address, sizeof(address)) == 0);
    if (probe >= 0)
    {
        kernel_close(probe);
    }
    if (answered)
    {
        daemon_endpoint_noted(s_daemon_answered);
        return 0;
    }
    kernel_unlink(g_daemon.endpoint);
    *listening = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    KernelFacts endpoint;
    if ((*listening < 0) || (kernel_bind(*listening, (const void *)&address, sizeof(address)) != 0) ||
        (kernel_listen(*listening, KERNEL_SOMAXCONN) != 0) || (kernel_stat(g_daemon.endpoint, &endpoint) != 0))
    {
        daemon_endpoint_noted(s_daemon_unbound);
        return 0;
    }
    g_daemon.endpoint_device = endpoint.st_dev;
    g_daemon.endpoint_inode = endpoint.st_ino;
    g_daemon.listening = *listening;
    return 1;
}

// The daemon's connections: each client's socket goes to a peer of its own, whose owner is the user that the kernel
// names. The loop never ends. The daemon ends from its own thread
static int daemon_sockets_served(int listening)
{
    for (;;)
    {
        const int accepted = kernel_accept(listening, NULL, NULL);
        if (accepted < 0)
        {
            continue;
        }
        // once the system asks the daemon to stop, it takes no new connection, and the client errs
        if (daemon_stopping())
        {
            kernel_close(accepted);
            continue;
        }
        TesseraPeer *const peer =
            (TesseraPeer *)platform_cell_cleared(1u, sizeof(TesseraPeer), platform_place_g_program_owner, 0);
        // the peer's process and its user, as the kernel reports them for the socket
        unsigned int pid = 0u;
        unsigned int user = 0u;
        const int credited =
            (peer != NULL) && platform_socket_peer(accepted, &pid) && platform_socket_peer_user(accepted, &user);
        // the uid in the order of its bytes from the bottom, the same on every host
        unsigned char uid[4];
        for (unsigned int byte = 0u; byte < 4u; byte += 1u)
        {
            uid[byte] = (unsigned char)((user >> (8u * byte)) & 0xFFu);
        }
        const int named =
            credited && daemon_peer_owner(&peer->owner, "uid", uid, 4u) && (kernel_pipe2(peer->wake, 0) == 0);
        if (named)
        {
            peer->socket_descriptor = accepted;
            kernel_fcntl(peer->wake[0], KERNEL_F_SETFL, KERNEL_O_NONBLOCK);
            kernel_fcntl(peer->wake[1], KERNEL_F_SETFL, KERNEL_O_NONBLOCK);
        }
        if (!named || !daemon_peer_start(peer, (unsigned long long)pid))
        {
            kernel_close(accepted);
            platform_cell_released(peer, platform_place_g_program_owner);
        }
    }
}
#endif

static int daemon_run(int count, char **arguments)
{
#if !defined(_WIN32)
    // the service manager hands over the socket that it made once, before any error closes the connections on it
    g_daemon.socket_activated = platform_socket_handed(&g_daemon.listening);
#endif
    int code = 0;
    if (!daemon_state_opened(count, arguments, &code))
    {
        return code;
    }
#if defined(_WIN32)
    SECURITY_ATTRIBUTES security = {sizeof(SECURITY_ATTRIBUTES), NULL, FALSE};
    HANDLE listening = INVALID_HANDLE_VALUE;
    if (!daemon_pipe_made(&security, &listening))
    {
        return 1;
    }
#else
    int listening = -1;
    if (!daemon_socket_bound(&listening, &code))
    {
        return code;
    }
    (void)platform_signal_handled(PLATFORM_SIGNAL_TERMINATE, daemon_stop_heard);
    (void)platform_signal_handled(PLATFORM_SIGNAL_INTERRUPT, daemon_stop_heard);
#endif
    if (!daemon_devices_open())
    {
        {
            const char *const error_text = s_daemon_no_cores;
            platform_terminal_write(1, error_text,
                                    (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = error_text,
                                                                   .cap = PLATFORM_TEXT_TO_TERMINATOR));
        }
        return daemon_error();
    }
    daemon_devices_read();
    g_daemon.living = 1;
    // the daemon's thread lasts as long as the process, and no call joins it
    static PlatformWorker s_daemon_thread;
    if (!platform_worker_started(&s_daemon_thread, daemon_thread_run, NULL))
    {
        return 1;
    }
#if defined(_WIN32)
    daemon_service_status_set(SERVICE_RUNNING);
    return daemon_pipes_served(listening, &security);
#else
    return daemon_sockets_served(listening);
#endif
}
