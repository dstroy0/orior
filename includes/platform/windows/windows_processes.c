// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_processes.c: the processes of the machine as Windows lists them, in one snapshot. Also the command line of
// each, from the process where it lets the call read it. Also the memory of a process, its start and the name of its
// program
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/system_calls.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

#include <psapi.h>
#include <tlhelp32.h>

typedef LONG(NTAPI *QueryProcess)(HANDLE process, ULONG type, PVOID info, ULONG length, PULONG returned);

// what the call asks NtQueryInformationProcess for: the line that a process started with, and the max bytes of the
// read. Last, the access that the call opens a process with to read the line
#define PROCESS_COMMAND_LINE 60u
#define PROCESS_COMMAND_MAX (1u << 20u)
#define PROCESS_QUERY_LIMITED 0x1000u

// the text that holds the name, under its lock
static char s_name[MAX_PATH * 4u];

typedef struct
{
#if (defined(_WIN32))
    const wchar_t *text;
    int count;
    char *out;
    int capacity;
    QueryProcess query;
    DWORD pid;
#endif
} WindowsProcessesCtx;
// `count` UTF-16 units written as UTF-8 into `out`, sized for `capacity`, each unit that starts no whole character as
// U+FFFD
EMBED_INLINE void processes_utf8(const WindowsProcessesCtx *args)
{
    const int written = (args->count > 0) ? WideCharToMultiByte(CP_UTF8, 0u, args->text, args->count, args->out,
                                                                args->capacity - 1, EMBED_NULL, EMBED_NULL)
                                          : 0;
    args->out[(written > 0) ? written : 0] = '\0';
}

// the line that process `pid` started with. It is a counted string: its length in bytes first, the address of its
// text after, and the text after that in the same capacity. The call reads it into a cell of the bytes that the
// system reports. The return is the line as UTF-8 in a cell of its own, or EMBED_NULL where the call cannot read it.
// The caller gives the cell back with g_platform_guard->buf_release
EMBED_INLINE char *processes_command_get(const WindowsProcessesCtx *args)
{
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED, FALSE, args->pid);
    if ((process == EMBED_NULL) || (args->query == EMBED_NULL))
    {
        if (process != EMBED_NULL)
        {
            CloseHandle(process);
        }
        return EMBED_NULL;
    }
    char *command = EMBED_NULL;
    ULONG needed = 0u;
    (void)args->query(process, PROCESS_COMMAND_LINE, EMBED_NULL, 0u, &needed);
    const ULONG capacity = needed;
    // the capacity taken on a cell's boundary, aligned for the string's header
    unsigned char *const base = ((capacity > 2u * EMBED_SIZEOF(void *)) && (capacity < PROCESS_COMMAND_MAX))
                                    ? g_platform_guard->temporary_buf_alloc(capacity, g_platform_owner)
                                    : EMBED_NULL;
    if ((base != EMBED_NULL) && (args->query(process, PROCESS_COMMAND_LINE, base, capacity, &needed) >= 0))
    {
        unsigned short bytes = 0u;
        const wchar_t *start = EMBED_NULL;
        memor.cpy(&(MemoriaCfg){.dst = &bytes, .src = base, .bytes = EMBED_SIZEOF(bytes)});
        memor.cpy(
            &(MemoriaCfg){.dst = (void *)&start, .src = base + EMBED_SIZEOF(void *), .bytes = EMBED_SIZEOF(start)});
        const embed_word length = (embed_word)bytes / 2u;
        const unsigned char *const end = base + capacity;
        // the text read lies within the capacity, where the system wrote it. Each of its units is three bytes of UTF-8
        // at max, below the reach of an int, as the capacity is
        if ((start != EMBED_NULL) && ((const unsigned char *)start >= base) &&
            ((const unsigned char *)(start + length) <= end))
        {
            command = g_platform_guard->temporary_buf_alloc((3ULL * length) + 1ULL, g_platform_owner);
        }
        if (command != EMBED_NULL)
        {
            EMBED_CALL(processes_utf8, WindowsProcessesCtx, .text = start, .count = (int)length, .out = command,
                       .capacity = (int)((3u * length) + 1u));
        }
    }
    g_platform_guard->buf_release(base, g_platform_owner);
    CloseHandle(process);
    return command;
}

void command_line_processes_each(const ContextCtx *args)
{
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    // the function's address taken as the type it has, as GetProcAddress gives every function's
    const QueryProcess query = (ntdll != EMBED_NULL)
                                   ? (QueryProcess)(void (*)(void))GetProcAddress(ntdll, "NtQueryInformationProcess")
                                   : EMBED_NULL;
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0u);
    if (snapshot == INVALID_HANDLE_VALUE)
    {
        return;
    }
    PROCESSENTRY32W entry;
    memor.set(&(MemoriaCfg){.dst = &entry, .val = 0, .bytes = EMBED_SIZEOF(entry)});
    entry.dwSize = EMBED_SIZEOF(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
    {
        int end = 0;
        while ((end < MAX_PATH) && (entry.szExeFile[end] != L'\0'))
        {
            end += 1;
        }
        EMBED_CALL(processes_utf8, WindowsProcessesCtx, .text = entry.szExeFile, .count = end, .out = s_name,
                   .capacity = (int)EMBED_SIZEOF(s_name));
        char *const command =
            EMBED_CALL(processes_command_get, WindowsProcessesCtx, .query = query, .pid = entry.th32ProcessID);
        EMBED_CALL(args->each_callback, EachPidNameCommandCfg, .context = args->context,
                   .pid = (unsigned int)entry.th32ProcessID, .name = s_name,
                   .command = (command != EMBED_NULL) ? command : "");
        g_platform_guard->buf_release(command, g_platform_owner);
    }
    CloseHandle(snapshot);
}

int command_line_process_running(const PidCtx *args)
{
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED, FALSE, (DWORD)args->pid);
    if (process == EMBED_NULL)
    {
        return 0;
    }
    DWORD code = 0u;
    const BOOL read = GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return (read != 0) && (code == STILL_ACTIVE);
}

int command_line_process_memory(const PidCtx *args)
{
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED, FALSE, (DWORD)args->pid);
    if (process == EMBED_NULL)
    {
        return 0;
    }
    PROCESS_MEMORY_COUNTERS_EX2 counters;
    memor.set(&(MemoriaCfg){.dst = &counters, .val = 0, .bytes = EMBED_SIZEOF(counters)});
    counters.cb = EMBED_SIZEOF(counters);
    // the first part of the counters is the structure that the declaration of the call fills, and `cb` says how much
    // more it holds
    const BOOL read = K32GetProcessMemoryInfo(process, (PROCESS_MEMORY_COUNTERS *)&counters, counters.cb);
    FILETIME made;
    FILETIME ended;
    FILETIME kernel;
    FILETIME user;
    const BOOL timed = GetProcessTimes(process, &made, &ended, &kernel, &user);
    CloseHandle(process);
    if (!read || !timed)
    {
        return 0;
    }
    args->memory->working = counters.PrivateWorkingSetSize;
    args->memory->commit = counters.PrivateUsage;
    args->memory->started = ((unsigned long long)made.dwHighDateTime << 32u) | made.dwLowDateTime;
    // the kernel and user times count 100-nanosecond intervals
    const unsigned long long kernel_ticks = ((unsigned long long)kernel.dwHighDateTime << 32u) | kernel.dwLowDateTime;
    const unsigned long long user_ticks = ((unsigned long long)user.dwHighDateTime << 32u) | user.dwLowDateTime;
    args->memory->processor_us = (kernel_ticks + user_ticks) / 10ULL;
    return 1;
}

int command_line_process_by_name(const CapacityPidCtx *args)
{
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED, FALSE, (DWORD)args->pid);
    if (process == EMBED_NULL)
    {
        return 0;
    }
    wchar_t path[MAX_PATH * 4u];
    DWORD length = MAX_PATH * 4u;
    const BOOL read = QueryFullProcessImageNameW(process, 0u, path, &length);
    CloseHandle(process);
    if (!read)
    {
        return 0;
    }
    DWORD start = length;
    while ((start > 0u) && (path[start - 1u] != L'\\') && (path[start - 1u] != L'/'))
    {
        start -= 1u;
    }
    DWORD end = length;
    if ((end - start > 4u) && (path[end - 4u] == L'.') && ((path[end - 3u] | 0x20u) == L'e') &&
        ((path[end - 2u] | 0x20u) == L'x') && ((path[end - 1u] | 0x20u) == L'e'))
    {
        end -= 4u;
    }
    // a name's units are fewer than a path's, which an int counts, and the capacity is far below what an int counts
    EMBED_CALL(processes_utf8, WindowsProcessesCtx, .text = path + start, .count = (int)(end - start),
               .out = args->name_out, .capacity = (int)args->capacity_bytes);
    return 1;
}
#endif
