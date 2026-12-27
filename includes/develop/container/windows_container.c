// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_container.c: the command line's calls on Windows. This process is the head of a job object, which ends
// every process in it when it closes. The calls list the job's members and the system's processes, and end every
// member. They also give this process's id, program and folder
#include "../../base/container/container.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../program/command_line/command_line_calls.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>

#include <windows.h>

#include <shellapi.h>
#include <tlhelp32.h>

#include "../../platform/windows/platform_windows.h"

// the job that this process heads, open as long as the process lives. When the process ends, the job closes, and that
// ends every member. It is EMBED_NULL where the process made no job
static HANDLE s_job;

int container_init(void)
{
    if (s_job != EMBED_NULL)
    {
        return 1;
    }
    const HANDLE job = CreateJobObjectW(EMBED_NULL, EMBED_NULL);
    if (job == EMBED_NULL)
    {
        return 0;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    memor.set(&(MemoriaCfg){.dst = &limits, .val = 0, .bytes = EMBED_SIZEOF(limits)});
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_BREAKAWAY_OK;
    const BOOL set = SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, EMBED_SIZEOF(limits));
    if (!set || !AssignProcessToJobObject(job, GetCurrentProcess()))
    {
        CloseHandle(job);
        return 0;
    }
    s_job = job;
    return 1;
}

unsigned int platform_container_members(const IdsCtx *args)
{
    if (s_job == EMBED_NULL)
    {
        return 0u;
    }
    // capacity for 4096 ids after the list's two counts
    static ULONG_PTR s_list[4096u + 2u];
    JOBOBJECT_BASIC_PROCESS_ID_LIST *const list = (JOBOBJECT_BASIC_PROCESS_ID_LIST *)s_list;
    if (!QueryInformationJobObject(s_job, JobObjectBasicProcessIdList, list, EMBED_SIZEOF(s_list), EMBED_NULL))
    {
        return 0u;
    }
    // a process id of Windows is a DWORD, which the platform's id widens
    const DWORD own = (DWORD)platform_process_id();
    unsigned int count = 0u;
    for (DWORD at = 0u; (at < list->NumberOfProcessIdsInList) && (count < args->capacity_u32); at += 1u)
    {
        // a process id fits the 32 bits the system gives it
        const unsigned int id = (unsigned int)list->ProcessIdList[at];
        if (id != own)
        {
            args->ids[count] = id;
            count += 1u;
        }
    }
    return count;
}

unsigned int platform_processes_list(const CapacityProcessesCtx *args)
{
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0u);
    if (snapshot == INVALID_HANDLE_VALUE)
    {
        return 0u;
    }
    PROCESSENTRY32W entry;
    memor.set(&(MemoriaCfg){.dst = &entry, .val = 0, .bytes = EMBED_SIZEOF(entry)});
    entry.dwSize = EMBED_SIZEOF(entry);
    unsigned int count = 0u;
    BOOL more = Process32FirstW(snapshot, &entry);
    while (more && (count < args->capacity_u32))
    {
        args->processes[count].id = entry.th32ProcessID;
        args->processes[count].parent = entry.th32ParentProcessID;
        count += 1u;
        more = Process32NextW(snapshot, &entry);
    }
    CloseHandle(snapshot);
    return count;
}

void container_members_end(void)
{
    static unsigned int s_ids[4096];
    const unsigned int count = EMBED_CALL(ids_internal.container_members, IdsCtx, .ids = s_ids, .capacity_u32 = 4096u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, s_ids[at]);
        if (process != EMBED_NULL)
        {
            TerminateProcess(process, 1u);
            CloseHandle(process);
        }
    }
}

// the program's own path, which the system gives as UTF-16, written as UTF-8 (platform_windows.h)
int platform_program_own(const PathCapacityCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    const DWORD length = GetModuleFileNameW(EMBED_NULL, wide, PLATFORM_WIDE_PATH);
    // Explicit cast takes the capacity, far below 2^32, as the count of the conversion
    return (length != 0u) && (length < PLATFORM_WIDE_PATH) &&
           platform_narrow(wide, args->path_out, (unsigned int)args->capacity_bytes);
}

int errors_terminal(void)
{
    return GetFileType(GetStdHandle(STD_ERROR_HANDLE)) == FILE_TYPE_CHAR;
}

int output_terminal(void)
{
    return GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) == FILE_TYPE_CHAR;
}

// a standard handle as the spawn entries take one, 0 where the system has none open
EMBED_INLINE unsigned long long windows_standard_handle(DWORD which)
{
    const HANDLE handle = GetStdHandle(which);
    if ((handle == INVALID_HANDLE_VALUE) || (handle == EMBED_NULL))
    {
        return 0ULL;
    }
    // a handle is a pointer-sized value the pipe handle word stores whole
    return (unsigned long long)(embed_word)handle;
}

unsigned long long standard_input(void)
{
    return windows_standard_handle(STD_INPUT_HANDLE);
}

// the machine's name, which the system gives as UTF-16, put after `out` as UTF-8 (platform_windows.h)
int platform_machine_name(VerbaLinea *out)
{
    wchar_t wide[MAX_COMPUTERNAME_LENGTH + 1u];
    // each UTF-16 unit is at max three bytes of UTF-8
    char own[(3u * MAX_COMPUTERNAME_LENGTH) + 1u];
    DWORD size = MAX_COMPUTERNAME_LENGTH + 1u;
    if (!GetComputerNameW(wide, &size) || (size == 0u) || !platform_narrow(wide, own, EMBED_SIZEOF(own)))
    {
        return 0;
    }
    mmgr_line_put(out, own);
    return mmgr_line_ok(out);
}

unsigned long long standard_output(void)
{
    return windows_standard_handle(STD_OUTPUT_HANDLE);
}

unsigned int command_line_arguments(const CapacityCountCtx *args)
{
    static char s_text[1u << 16u];
    int wide_count = 0;
    LPWSTR *const pixel_width = CommandLineToArgvW(GetCommandLineW(), &wide_count);
    if (pixel_width == EMBED_NULL)
    {
        return 0u;
    }
    unsigned int reserved = 0u;
    int used = 0;
    for (int at = 1; (at < wide_count) && (reserved < args->capacity_u32); at += 1)
    {
        const int size = WideCharToMultiByte(CP_UTF8, 0, pixel_width[at], -1, s_text + used,
                                             (int)EMBED_SIZEOF(s_text) - used, EMBED_NULL, EMBED_NULL);
        if (size <= 0)
        {
            break;
        }
        args->words_read[reserved] = s_text + used;
        reserved += 1u;
        used += size;
    }
    LocalFree(pixel_width);
    return reserved;
}

void console_let_go(void)
{
    DWORD list[2] = {0u, 0u};
    if (GetConsoleProcessList(list, 2u) == 1u)
    {
        FreeConsole();
    }
}

// the process's folder, which the system gives as UTF-16, written as UTF-8 (platform_windows.h)
int platform_folder_current(const PathCapacityCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    const DWORD length = GetCurrentDirectoryW(PLATFORM_WIDE_PATH, wide);
    // Explicit cast takes the capacity, far below 2^32, as the count of the conversion
    return (length != 0u) && (length < PLATFORM_WIDE_PATH) &&
           platform_narrow(wide, args->path_out, (unsigned int)args->capacity_bytes);
}

int platform_file_runnable(const PathFileCtx *args)
{
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->path);
}

int platform_file_runs(const PathFileCtx *args)
{
    (void)args;
    return 0;
}

int platform_is_link(const PathFileCtx *args)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    if (!platform_wide(args->path, wide, PLATFORM_WIDE_PATH))
    {
        return 0;
    }
    const DWORD attributes = GetFileAttributesW(wide);
    return (attributes != INVALID_FILE_ATTRIBUTES) && ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0u);
}

int raised_run(const RaisedRunCtx *args)
{
    // the program, then each word after it in quotes. No path of Windows holds a quote
    static char s_parameters_text[(RAISED_WORDS * (PATH_MAX_LEN + 3u)) + 1u];
    VerbaLinea line = {s_parameters_text, EMBED_SIZEOF(s_parameters_text), 0ULL};
    unsigned int count = 1u;
    while ((args->words[0] != EMBED_NULL) && (count < RAISED_WORDS) && (args->words[count] != EMBED_NULL))
    {
        mmgr_line_put(&line, (count == 1u) ? "\"" : " \"");
        mmgr_line_put(&line, args->words[count]);
        mmgr_line_ch(&line, '"');
        count += 1u;
    }
    if ((args->words[0] == EMBED_NULL) || (args->words[count] != EMBED_NULL) || (mmgr_line_finish(&line) == 0ULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("elevate.command-too-long"));
        return 0;
    }
    static wchar_t s_program[PATH_MAX_LEN];
    static wchar_t s_parameters[(RAISED_WORDS * (PATH_MAX_LEN + 3u)) + 1u];
    MultiByteToWideChar(CP_UTF8, 0u, args->words[0], -1, s_program,
                        (int)(EMBED_SIZEOF(s_program) / EMBED_SIZEOF(s_program[0])));
    MultiByteToWideChar(CP_UTF8, 0u, s_parameters_text, -1, s_parameters,
                        (int)(EMBED_SIZEOF(s_parameters) / EMBED_SIZEOF(s_parameters[0])));
    SHELLEXECUTEINFOW info;
    memor.set(&(MemoriaCfg){.dst = &info, .val = 0, .bytes = EMBED_SIZEOF(info)});
    info.cbSize = EMBED_SIZEOF(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NO_CONSOLE;
    info.lpVerb = L"runas";
    info.lpFile = s_program;
    info.lpParameters = s_parameters;
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info))
    {
        const DWORD error = GetLastError();
        if (error == ERROR_CANCELLED)
        {
            mmgr_line_put(args->err_msg, command_line_message("elevate.cancelled"));
        }
        else
        {
            const unsigned long long code = error;
            command_line_message_put(&(MessageCfg){.id = "elevate.prompt-failed",
                                                   .out = args->err_msg,
                                                   .number_names = (const char *const[]){"code"},
                                                   .numbers = &code,
                                                   .number_count = 1u});
        }
        return 0;
    }
    DWORD code = 1u;
    WaitForSingleObject(info.hProcess, INFINITE);
    GetExitCodeProcess(info.hProcess, &code);
    CloseHandle(info.hProcess);
    *args->code = (long long)code;
    return 1;
}

int raised_held(void)
{
    HANDLE token = EMBED_NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        return 0;
    }
    TOKEN_ELEVATION elevation = {0};
    DWORD length = 0u;
    const int raised =
        GetTokenInformation(token, TokenElevation, &elevation, (DWORD)EMBED_SIZEOF(elevation), &length) &&
        (elevation.TokenIsElevated != 0u);
    CloseHandle(token);
    return raised;
}

int command_line_raised_platform(const ErrMsgFromCtx *args)
{
    char program[PATH_MAX_LEN];
    if (!EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                    .capacity_bytes = EMBED_SIZEOF(program)))
    {
        mmgr_line_put(args->err_msg, command_line_message("elevate.program-unknown"));
        return 0;
    }
    const char *const words[5] = {program, "write-raised", args->from_text, args->to, EMBED_NULL};
    long long code = 1LL;
    if (!raised_run(&(RaisedRunCtx){.words = words, .code = &code, .err_msg = args->err_msg}))
    {
        return 0;
    }
    if (code != 0LL)
    {
        // the exit code of a program that failed is above 0 here
        const unsigned long long exit_code = (unsigned long long)code;
        command_line_message_put(&(MessageCfg){.id = "elevate.write-failed",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = &args->to,
                                               .count = 1u,
                                               .number_names = (const char *const[]){"code"},
                                               .numbers = &exit_code,
                                               .number_count = 1u});
        return 0;
    }
    return 1;
}

// the system's sockets started once
static int sockets_start(void)
{
    static int s_started;
    if (!s_started)
    {
        WSADATA data;
        s_started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }
    return s_started;
}

int platform_socket_connect(const ErrMsgCtx *args)
{
    args->sock_out->handle = 0ULL;
    char service[16];
    VerbaLinea service_line = {service, EMBED_SIZEOF(service), 0ULL};
    mmgr_line_decimal(&service_line, args->port, 0u);
    mmgr_line_finish(&service_line);
    ADDRINFOA hints;
    memor.set(&(MemoriaCfg){.dst = &hints, .val = 0, .bytes = EMBED_SIZEOF(hints)});
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    ADDRINFOA *found = EMBED_NULL;
    if (!sockets_start() || (getaddrinfo(args->host, service, &hints, &found) != 0))
    {
        const char *const where[2] = {args->host, service};
        command_line_message_put(&(MessageCfg){.id = "connect.name-not-found",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"host", "port"},
                                               .values = where,
                                               .count = 2u});
        return 0;
    }
    SOCKET made = INVALID_SOCKET;
    for (ADDRINFOA *at = found; (at != EMBED_NULL) && (made == INVALID_SOCKET); at = at->ai_next)
    {
        made = socket(at->ai_family, at->ai_socktype, at->ai_protocol);
        if ((made != INVALID_SOCKET) && (connect(made, at->ai_addr, (int)at->ai_addrlen) != 0))
        {
            closesocket(made);
            made = INVALID_SOCKET;
        }
    }
    freeaddrinfo(found);
    if (made == INVALID_SOCKET)
    {
        const char *const where[2] = {args->host, service};
        command_line_message_put(&(MessageCfg){.id = "connect.refused",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"host", "port"},
                                               .values = where,
                                               .count = 2u});
        return 0;
    }
    const BOOL no_delay = TRUE;
    setsockopt(made, IPPROTO_TCP, TCP_NODELAY, (const char *)&no_delay, EMBED_SIZEOF(no_delay));
    // a socket is a pointer's width, which an unsigned long long stores; one past it so that 0 is for none
    args->sock_out->handle = (unsigned long long)made + 1ULL;
    return 1;
}

int platform_socket_write(const BytesSizeCtx *args)
{
    const SOCKET handle_at = (SOCKET)(args->sock->handle - 1ULL);
    unsigned long long put = 0ULL;
    while (put < args->size)
    {
        // a piece is at max a gibibyte, which an int counts
        const int piece = (int)(((args->size - put) < (1ULL << 30u)) ? (args->size - put) : (1ULL << 30u));
        const int sent = send(handle_at, (const char *)args->bytes + put, piece, 0);
        if (sent <= 0)
        {
            return 0;
        }
        put += (unsigned long long)sent;
    }
    return 1;
}

int platform_socket_read(const SizeBytesCtx *args)
{
    const SOCKET handle_at = (SOCKET)(args->sock->handle - 1ULL);
    unsigned long long got = 0ULL;
    while (got < args->size)
    {
        const int piece = (int)(((args->size - got) < (1ULL << 30u)) ? (args->size - got) : (1ULL << 30u));
        const int read = recv(handle_at, (char *)args->bytes_out + got, piece, 0);
        if (read <= 0)
        {
            return 0;
        }
        got += (unsigned long long)read;
    }
    return 1;
}

long long platform_socket_some(const CapacityCtx *args)
{
    // a piece is at max a gibibyte, which an int counts
    const int piece = (int)((args->capacity < (1ULL << 30u)) ? args->capacity : (1ULL << 30u));
    const int read = recv((SOCKET)(args->sock->handle - 1ULL), (char *)args->bytes_out, piece, 0);
    if (read > 0)
    {
        return read;
    }
    if (read == 0)
    {
        return SOCKET_CLOSED;
    }
    return (WSAGetLastError() == WSAETIMEDOUT) ? SOCKET_WAITED : SOCKET_FAILED;
}

void command_line_socket_wait(const SockCtx *args)
{
    const DWORD wait = args->milliseconds;
    setsockopt((SOCKET)(args->sock->handle - 1ULL), SOL_SOCKET, SO_RCVTIMEO, (const char *)&wait, EMBED_SIZEOF(wait));
}

void command_line_socket_write_wait(const SockCtx *args)
{
    const DWORD wait = args->milliseconds;
    setsockopt((SOCKET)(args->sock->handle - 1ULL), SOL_SOCKET, SO_SNDTIMEO, (const char *)&wait, EMBED_SIZEOF(wait));
}

void command_line_socket_end(const SockCtx *args)
{
    if (args->sock->handle != 0ULL)
    {
        shutdown((SOCKET)(args->sock->handle - 1ULL), SD_BOTH);
    }
}

void platform_socket_close(const ErrMsgCtx *args)
{
    if (args->sock_out->handle != 0ULL)
    {
        closesocket((SOCKET)(args->sock_out->handle - 1ULL));
    }
    args->sock_out->handle = 0ULL;
}

int command_line_port_free(const ErrMsgPortCtx *args)
{
    unsigned int *port = args->port_pointer;
    SOCKET made = sockets_start() ? socket(AF_INET, SOCK_STREAM, IPPROTO_TCP) : INVALID_SOCKET;
    struct sockaddr_in address;
    memor.set(&(MemoriaCfg){.dst = &address, .val = 0, .bytes = EMBED_SIZEOF(address)});
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int size = (int)EMBED_SIZEOF(address);
    const int bound = (made != INVALID_SOCKET) && (bind(made, (const struct sockaddr *)&address, size) == 0) &&
                      (getsockname(made, (struct sockaddr *)&address, &size) == 0);
    if (made != INVALID_SOCKET)
    {
        closesocket(made);
    }
    if (!bound)
    {
        mmgr_line_put(args->err_msg, command_line_message("connect.no-port-bound"));
        return 0;
    }
    *port = ntohs(address.sin_port);
    return 1;
}

#endif
