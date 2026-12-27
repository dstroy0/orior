// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_tessera_serve.c: the system's side of the tessera daemon on Windows. It holds the daemon's named pipe, its
// instances and their security, and the reads and the writes of each peer. It also holds the user of a peer's token
// and the service manager
#include "../../compute/engine/engine_tessera_serve/engine_tessera_serve_calls.h"
#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if (defined(_WIN32))
#define NOMINMAX
#include <windows.h>

#include <sddl.h>
// the service, the token of a pipe's client and the security of the pipe are advapi32's
#pragma comment(lib, "advapi32.lib")

_Alignas(8) static const char s_serve_not_reverted[] =
    "  tessera daemon: it could not stop acting as a peer's user, and ends rather than act as that user\n";
// The security of the pipe. SYSTEM and the pipe's owner, the daemon's own user, have every right. Every user that
// signed in reads and writes, with no right to create an instance of the pipe (FILE_CREATE_PIPE_INSTANCE). A process
// of another user then creates no pipe of the same name beside the daemon's. No right comes down from above it
_Alignas(8) static const char s_serve_pipe_security[] = "D:P(A;;GA;;;SY)(A;;GA;;;OW)(A;;0x0012019b;;;AU)";
// the name of the service, which the service manager knows the daemon by
static char *s_serve_service_name;

// the read of a peer's thread in flight: its overlapped record, and whether a read waits in it
typedef struct
{
    OVERLAPPED overlapped;
    int pending;
} TesseraServeReading;

// the handle that a word holds
static HANDLE tessera_serve_handle(unsigned long long word)
{
    // Explicit cast takes the word back as the handle that it widened from
    return (HANDLE)(embed_address)word;
}

// the word that holds a handle
static unsigned long long tessera_serve_word(HANDLE handle)
{
    // Explicit cast keeps the handle as the word that the caller holds
    return (unsigned long long)(embed_address)handle;
}

// a pipe instance at the daemon's endpoint, the first where `first` is 1. INVALID_HANDLE_VALUE where the system made
// none
static HANDLE tessera_serve_instance(const TesseraServe *serve, int first)
{
    SECURITY_ATTRIBUTES security = {EMBED_SIZEOF(SECURITY_ATTRIBUTES), serve->security, FALSE};
    return CreateNamedPipeA(serve->endpoint,
                            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0u),
                            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                            PIPE_UNLIMITED_INSTANCES, serve->frame_bytes, serve->frame_bytes, 0u, &security);
}

void tessera_serve_handed(TesseraServe *serve)
{
    serve->handed = 0;
}

TesseraServeOpen tessera_serve_opened(TesseraServe *serve, const char *endpoint, const char *lock_path)
{
    (void)lock_path;
    serve->endpoint = endpoint;
    // the descriptor lives as long as the process, and every instance of the pipe takes it
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorA(s_serve_pipe_security, SDDL_REVISION_1, &serve->security,
                                                              EMBED_NULL))
    {
        return TESSERA_SERVE_UNSECURED;
    }
    const HANDLE listening = tessera_serve_instance(serve, 1);
    if (listening == INVALID_HANDLE_VALUE)
    {
        return TESSERA_SERVE_UNPIPED;
    }
    serve->listening = tessera_serve_word(listening);
    return TESSERA_SERVE_OPENED;
}

TesseraAccept tessera_serve_accepted(TesseraServe *serve, TesseraPeerLink *link, unsigned long long *pid)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = link, .bytes = EMBED_SIZEOF(*link), .val = 0);
    *pid = 0ULL;
    // the call makes again the instance that the last peer took, before the wait
    if (tessera_serve_handle(serve->listening) == INVALID_HANDLE_VALUE)
    {
        const HANDLE made = tessera_serve_instance(serve, 0);
        if (made == INVALID_HANDLE_VALUE)
        {
            return TESSERA_ACCEPT_FAILED;
        }
        serve->listening = tessera_serve_word(made);
    }
    const HANDLE listening = tessera_serve_handle(serve->listening);
    OVERLAPPED connecting;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &connecting, .bytes = EMBED_SIZEOF(connecting), .val = 0);
    connecting.hEvent = CreateEventA(EMBED_NULL, TRUE, FALSE, EMBED_NULL);
    DWORD moved = 0u;
    const int connected =
        (connecting.hEvent != EMBED_NULL) &&
        (ConnectNamedPipe(listening, &connecting) || (GetLastError() == ERROR_PIPE_CONNECTED) ||
         ((GetLastError() == ERROR_IO_PENDING) && GetOverlappedResult(listening, &connecting, &moved, TRUE)));
    if (connecting.hEvent != EMBED_NULL)
    {
        CloseHandle(connecting.hEvent);
    }
    // The user of the peer comes later, from the peer's thread. Windows lets the daemon act as a pipe's client only
    // after it reads data from the pipe (tessera_peer_user)
    ULONG named_pid = 0u;
    const int named = connected && GetNamedPipeClientProcessId(listening, &named_pid);
    const HANDLE wake = named ? CreateEventA(EMBED_NULL, FALSE, FALSE, EMBED_NULL) : EMBED_NULL;
    // the instance goes to the peer, or away, and the next call makes the next
    serve->listening = tessera_serve_word(INVALID_HANDLE_VALUE);
    if (wake == EMBED_NULL)
    {
        DisconnectNamedPipe(listening);
        CloseHandle(listening);
        return TESSERA_ACCEPT_DROPPED;
    }
    link->stream = tessera_serve_word(listening);
    link->wake_read = tessera_serve_word(wake);
    link->wake_write = link->wake_read;
    *pid = (unsigned long long)named_pid;
    return TESSERA_ACCEPT_PEER;
}

void tessera_serve_refused(TesseraServe *serve)
{
    (void)serve;
}

void tessera_serve_closed(const TesseraServe *serve)
{
    (void)serve;
}

int tessera_peer_user(const TesseraPeerLink *link, char tag[TESSERA_PEER_USER_TAG],
                      unsigned char name[TESSERA_PEER_USER_BYTES], unsigned int *bytes)
{
    *bytes = 0u;
    const HANDLE pipe = tessera_serve_handle(link->stream);
    if (!ImpersonateNamedPipeClient(pipe))
    {
        return 0;
    }
    HANDLE token = EMBED_NULL;
    const int opened = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) != 0;
    if (!RevertToSelf())
    {
        platform_terminal_write(1, s_serve_not_reverted,
                                (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_serve_not_reverted,
                                                               .cap = PLATFORM_TEXT_TO_TERMINATOR));
        platform_process_ended(1);
    }
    // the user of the token: TOKEN_USER, then its SID, at most the longest SID
    _Alignas(8) unsigned char user[EMBED_SIZEOF(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    DWORD length = 0u;
    const int read = opened && GetTokenInformation(token, TokenUser, user, (DWORD)EMBED_SIZEOF(user), &length);
    if (opened)
    {
        CloseHandle(token);
    }
    const PSID sid = read ? ((const TOKEN_USER *)user)->User.Sid : EMBED_NULL;
    if (!read || !IsValidSid(sid) || (GetLengthSid(sid) > TESSERA_PEER_USER_BYTES))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = tag, .src = "sid", .bytes = TESSERA_PEER_USER_TAG);
    // a SID's length is at most the longest SID, which the test above bounds
    *bytes = (unsigned int)GetLengthSid(sid);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = sid, .bytes = *bytes);
    return 1;
}

int tessera_peer_reading_begun(TesseraPeerLink *link)
{
    // The link keeps its read across the calls of the serve until the link ends, and no call holds that life. The
    // read thus goes on the persistent tier
    TesseraServeReading *const reading = (TesseraServeReading *)platform_cell_cleared(
        1u, EMBED_SIZEOF(TesseraServeReading), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (reading == EMBED_NULL)
    {
        return 0;
    }
    reading->overlapped.hEvent = CreateEventA(EMBED_NULL, TRUE, FALSE, EMBED_NULL);
    if (reading->overlapped.hEvent == EMBED_NULL)
    {
        platform_cell_released(reading, platform_place_g_program_owner);
        return 0;
    }
    link->reading = reading;
    return 1;
}

TesseraPeerWait tessera_peer_waited(TesseraPeerLink *link, unsigned char *bytes, unsigned int capacity,
                                    unsigned int *moved)
{
    *moved = 0u;
    TesseraServeReading *const reading = (TesseraServeReading *)link->reading;
    const HANDLE pipe = tessera_serve_handle(link->stream);
    if (!reading->pending)
    {
        ResetEvent(reading->overlapped.hEvent);
        const int started =
            ReadFile(pipe, bytes, capacity, EMBED_NULL, &reading->overlapped) || (GetLastError() == ERROR_IO_PENDING);
        if (!started)
        {
            return TESSERA_PEER_ENDED;
        }
        reading->pending = 1;
    }
    const HANDLE waits[2] = {reading->overlapped.hEvent, tessera_serve_handle(link->wake_read)};
    const DWORD which = WaitForMultipleObjects(2u, waits, FALSE, INFINITE);
    if (which == (WAIT_OBJECT_0 + 1u))
    {
        return TESSERA_PEER_WOKEN;
    }
    DWORD got = 0u;
    if ((which != WAIT_OBJECT_0) || !GetOverlappedResult(pipe, &reading->overlapped, &got, FALSE) || (got == 0u))
    {
        return TESSERA_PEER_ENDED;
    }
    reading->pending = 0;
    // a count of bytes moved is positive and at max what the read asked for
    *moved = (unsigned int)got;
    return TESSERA_PEER_READ;
}

void tessera_peer_reading_ended(TesseraPeerLink *link)
{
    TesseraServeReading *const reading = (TesseraServeReading *)link->reading;
    if (reading == EMBED_NULL)
    {
        return;
    }
    const HANDLE pipe = tessera_serve_handle(link->stream);
    if (reading->pending)
    {
        CancelIoEx(pipe, &reading->overlapped);
        DWORD moved = 0u;
        GetOverlappedResult(pipe, &reading->overlapped, &moved, TRUE);
    }
    CloseHandle(reading->overlapped.hEvent);
    platform_cell_released(reading, platform_place_g_program_owner);
    link->reading = EMBED_NULL;
}

int tessera_peer_written(const TesseraPeerLink *link, const unsigned char *bytes, unsigned int size)
{
    const HANDLE pipe = tessera_serve_handle(link->stream);
    OVERLAPPED writing;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &writing, .bytes = EMBED_SIZEOF(writing), .val = 0);
    writing.hEvent = CreateEventA(EMBED_NULL, TRUE, FALSE, EMBED_NULL);
    if (writing.hEvent == EMBED_NULL)
    {
        return 0;
    }
    DWORD moved = 0u;
    const int started = WriteFile(pipe, bytes, size, EMBED_NULL, &writing) || (GetLastError() == ERROR_IO_PENDING);
    const int done = started && GetOverlappedResult(pipe, &writing, &moved, TRUE) && (moved == size);
    CloseHandle(writing.hEvent);
    return done;
}

void tessera_peer_woken(const TesseraPeerLink *link)
{
    SetEvent(tessera_serve_handle(link->wake_write));
}

void tessera_peer_closed(const TesseraPeerLink *link)
{
    const HANDLE pipe = tessera_serve_handle(link->stream);
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
    CloseHandle(tessera_serve_handle(link->wake_read));
}

// Where the daemon runs as a service: its handle with the service manager, its status and the words that the service
// runs it with. Its run and its stop follow. The handle is EMBED_NULL where the daemon runs by hand
static SERVICE_STATUS_HANDLE s_serve_service;
static SERVICE_STATUS s_serve_status;
static int s_serve_count;
static char **s_serve_arguments;
static int (*s_serve_run)(int count, char **arguments);
static void (*s_serve_stop)(void);

void tessera_service_told(TesseraServiceState state, unsigned long long beat_microseconds)
{
    if (s_serve_service == EMBED_NULL)
    {
        return;
    }
    static const DWORD states[4] = {SERVICE_START_PENDING, SERVICE_RUNNING, SERVICE_STOP_PENDING, SERVICE_STOPPED};
    const DWORD named = states[state];
    s_serve_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    s_serve_status.dwCurrentState = named;
    s_serve_status.dwControlsAccepted =
        (named == SERVICE_RUNNING) ? (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_PRESHUTDOWN) : 0u;
    // a stop that jobs hold moves its count on with each beat, and the manager waits two beats for the next
    s_serve_status.dwCheckPoint = (named == SERVICE_STOP_PENDING) ? (s_serve_status.dwCheckPoint + 1u) : 0u;
    s_serve_status.dwWaitHint = (named == SERVICE_STOP_PENDING) ? (DWORD)((2ULL * beat_microseconds) / 1000ULL) : 0u;
    (void)SetServiceStatus(s_serve_service, &s_serve_status);
}

// A control of the service manager. A stop, and the stop before the system shuts down, ask the daemon to stop. It ends
// once its jobs end, and its own thread tells the manager so
static DWORD WINAPI tessera_service_heard(DWORD control, DWORD type, LPVOID data, LPVOID context)
{
    (void)type;
    (void)data;
    (void)context;
    if ((control == SERVICE_CONTROL_STOP) || (control == SERVICE_CONTROL_PRESHUTDOWN))
    {
        s_serve_stop();
        return NO_ERROR;
    }
    return (control == SERVICE_CONTROL_INTERROGATE) ? NO_ERROR : ERROR_CALL_NOT_IMPLEMENTED;
}

// The service's main, which the service manager calls on a thread of its own. The daemon runs with the words of its
// service. A daemon that returns failed, and the manager hears its code
static void WINAPI tessera_service_main(DWORD count, LPSTR *words)
{
    (void)count;
    (void)words;
    s_serve_service = RegisterServiceCtrlHandlerExA(s_serve_service_name, tessera_service_heard, EMBED_NULL);
    if (s_serve_service == EMBED_NULL)
    {
        return;
    }
    s_serve_status.dwWin32ExitCode = NO_ERROR;
    tessera_service_told(TESSERA_SERVICE_STARTING, 0ULL);
    const int code = s_serve_run(s_serve_count, s_serve_arguments);
    s_serve_status.dwWin32ExitCode = ERROR_SERVICE_SPECIFIC_ERROR;
    // Explicit cast carries the daemon's exit code, a small positive number, to the manager's word
    s_serve_status.dwServiceSpecificExitCode = (DWORD)code;
    tessera_service_told(TESSERA_SERVICE_STOPPED, 0ULL);
}

int tessera_service_dispatched(char *name, int count, char **arguments, int (*run)(int count, char **arguments),
                               void (*stop)(void))
{
    s_serve_service_name = name;
    s_serve_count = count;
    s_serve_arguments = arguments;
    s_serve_run = run;
    s_serve_stop = stop;
    SERVICE_TABLE_ENTRYA services[2] = {{s_serve_service_name, tessera_service_main}, {EMBED_NULL, EMBED_NULL}};
    return StartServiceCtrlDispatcherA(services) ? 0 : 1;
}
#endif
