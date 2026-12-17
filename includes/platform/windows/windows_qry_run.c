// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_qry_run.c: the run on Windows. The shared memory is a named section, reserved whole, that gets memory as
// the run uses it. The .qry is a file handle, the one clock the performance counter, and the pause a wait on a timer
// of high resolution
#include "../../file_defs/qry/writer/qry_writer_internal.h"
#include "../platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

#include <stddef.h>

#include "platform_windows.h"

// the most wide characters of a path. That is the longest name of a file of a run under the top, with the name of a
// stream after it
#define QRY_WIDE_MAX_LEN (QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u)

// the section's name, `Local\qry-` and the hash of the .qry's path in hex
static void qry_shared_named(const char *path, char *name)
{
    static const char s_prefix[] = "Local\\qry-";
    static const char s_digits[] = "0123456789abcdef";
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (const char *at = path; *at != '\0'; at += 1)
    {
        // Windows reads a path the same with either separator, and whatever the case of its
        // characters. Each written form of one path thus names one map. Explicit casts read the byte as its code point
        const unsigned char folded =
            (*at == '\\') ? (unsigned char)'/' : EMBED_CALL(ascii.lower, AsciiCfg, .byte = (uint8_t)*at);
        hash = (hash ^ folded) * 0x100000001b3ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = s_prefix, .bytes = sizeof(s_prefix) - 1u);
    for (unsigned int digit = 0u; digit < 16u; digit += 1u)
    {
        name[sizeof(s_prefix) - 1u + digit] = s_digits[(hash >> (60u - (4u * digit))) & 0xfULL];
    }
    name[sizeof(s_prefix) - 1u + 16u] = '\0';
}

static HANDLE s_section = NULL;

QryShared *qry_writer_shared_made(const char *path, unsigned long long bytes)
{
    char name[32];
    qry_shared_named(path, name);
    // the region made whole, zeros, its bytes the system's to manage from here
    s_section = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, (DWORD)(bytes >> 32u),
                                   (DWORD)(bytes & 0xffffffffULL), name);
    if ((s_section == NULL) || (GetLastError() == ERROR_ALREADY_EXISTS))
    {
        return NULL;
    }
    return (QryShared *)MapViewOfFile(s_section, FILE_MAP_ALL_ACCESS, 0u, 0u, 0u);
}

void qry_writer_shared_released(QryShared *shared)
{
    UnmapViewOfFile(shared);
    CloseHandle(s_section);
}

long long qry_writer_file_made(const char *path)
{
    wchar_t wide[QRY_WIDE_MAX_LEN];
    const HANDLE file =
        platform_wide(path, wide, QRY_WIDE_MAX_LEN)
            ? CreateFileW(wide, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)
            : INVALID_HANDLE_VALUE;
    return (file == INVALID_HANDLE_VALUE) ? -1 : (long long)(intptr_t)file;
}

int qry_writer_file_put(long long file, const unsigned char *bytes, unsigned long long size)
{
    unsigned long long done = 0ULL;
    while (done < size)
    {
        // a write is at max QRY_WRITER_PIECE_BYTES, at max a gibibyte, which a DWORD counts
        const DWORD piece = (DWORD)(((size - done) < QRY_WRITER_PIECE_BYTES) ? (size - done) : QRY_WRITER_PIECE_BYTES);
        DWORD wrote = 0u;
        if (!WriteFile((HANDLE)(intptr_t)file, bytes + done, piece, &wrote, NULL) || (wrote == 0u))
        {
            return 0;
        }
        done += wrote;
    }
    return 1;
}

int qry_writer_file_durable(long long file)
{
    return FlushFileBuffers((HANDLE)(intptr_t)file) != 0;
}

int qry_writer_file_closed(long long file)
{
    const int flushed = qry_writer_file_durable(file);
    return (CloseHandle((HANDLE)(intptr_t)file) != 0) && flushed;
}

// A replace fails with `ERROR_SHARING_VIOLATION` while another process holds the file in its place open without
// `FILE_SHARE_DELETE`. Such a hold is short: a reader opens the file, reads it and closes it. The replace tries again
// every QRY_PLACED_PAUSE_MS for QRY_PLACED_TRIES tries at max, and fails after them
#define QRY_PLACED_TRIES 50u
#define QRY_PLACED_PAUSE_MS 10u

int qry_writer_file_placed(const char *beside, const char *placed)
{
    wchar_t wide_beside[QRY_WIDE_MAX_LEN];
    wchar_t wide_placed[QRY_WIDE_MAX_LEN];
    const int named =
        platform_wide(beside, wide_beside, QRY_WIDE_MAX_LEN) && platform_wide(placed, wide_placed, QRY_WIDE_MAX_LEN);
    for (unsigned int tried = 0u; named && (tried < QRY_PLACED_TRIES); tried += 1u)
    {
        if (MoveFileExW(wide_beside, wide_placed, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0)
        {
            return 1;
        }
        const DWORD why = GetLastError();
        if ((why != ERROR_SHARING_VIOLATION) && (why != ERROR_ACCESS_DENIED))
        {
            break;
        }
        platform_paused(QRY_PLACED_PAUSE_MS);
    }
    if (named)
    {
        DeleteFileW(wide_beside);
    }
    return 0;
}

int qry_writer_stream_put(const char *qry, const char *name, unsigned int name_length, const unsigned char *bytes,
                          unsigned long long size)
{
    char path[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = qry, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((length >= QRY_WRITER_TOP_MAX_LEN) || (name_length > QRY_NAME_MAX_LEN))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = qry, .bytes = length);
    path[length] = ':';
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path + length + 1u, .src = name, .bytes = name_length);
    path[length + 1u + name_length] = '\0';
    wchar_t wide[QRY_WIDE_MAX_LEN];
    const HANDLE file = platform_wide(path, wide, QRY_WIDE_MAX_LEN)
                            ? CreateFileW(wide, GENERIC_WRITE, 0u, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)
                            : INVALID_HANDLE_VALUE;
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    unsigned long long done = 0ULL;
    int whole = 1;
    while (whole && (done < size))
    {
        // a write is at max QRY_WRITER_PIECE_BYTES, at max a gibibyte, which a DWORD counts
        const DWORD piece = (DWORD)(((size - done) < QRY_WRITER_PIECE_BYTES) ? (size - done) : QRY_WRITER_PIECE_BYTES);
        DWORD put = 0u;
        whole = WriteFile(file, bytes + done, piece, &put, NULL) && (put == piece);
        done += put;
    }
    whole = FlushFileBuffers(file) && whole;
    // A stream that did not take all its bytes goes. The error of the system stays for platform_error_last
    const DWORD error = whole ? ERROR_SUCCESS : GetLastError();
    CloseHandle(file);
    if (!whole)
    {
        DeleteFileW(wide);
        SetLastError(error);
    }
    return whole;
}

unsigned long long qry_writer_input_read(unsigned char *bytes, unsigned long long room)
{
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    unsigned long long size = 0ULL;
    for (;;)
    {
        // a read is at max a gibibyte, which a DWORD counts
        const unsigned long long left = room - size;
        const DWORD piece = (DWORD)((left < (1ULL << 30u)) ? left : (1ULL << 30u));
        DWORD got = 0u;
        if (!ReadFile(input, bytes + size, piece, &got, NULL))
        {
            // a pipe whose writer closed it ends a read so
            return (GetLastError() == ERROR_BROKEN_PIPE) ? size : QRY_MEMBER_UNREAD;
        }
        if (got == 0u)
        {
            return size;
        }
        size += got;
        if (size == room)
        {
            return QRY_MEMBER_UNREAD;
        }
    }
}

void qry_writer_raised(void)
{
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
}

// The timer that the writer waits on between its turns. A timer of high resolution ends at its time. A sleep ends at
// the next step of the system timer, 15.6 ms apart, and each member that waits for the writer waits that long. The
// writer keeps its timer until the process ends
static _Thread_local HANDLE t_pause_timer;

void qry_writer_paused(void)
{
    if (t_pause_timer == NULL)
    {
        t_pause_timer =
            CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_MODIFY_STATE | SYNCHRONIZE);
    }
    // the wait is 1 ms in units of 100 ns, negative for a time from now
    LARGE_INTEGER due;
    due.QuadPart = -10000LL;
    if ((t_pause_timer == NULL) || !SetWaitableTimerEx(t_pause_timer, &due, 0, NULL, NULL, NULL, 0u) ||
        (WaitForSingleObject(t_pause_timer, INFINITE) != WAIT_OBJECT_0))
    {
        platform_paused(1ULL);
    }
}

// A process that the system names no longer, or whose handle has its signal, ended. A process that the writer cannot
// open runs, as far as the writer can tell
int qry_writer_process_ended(unsigned long long process)
{
    // a member's process number is the DWORD GetCurrentProcessId gave it, widened
    const HANDLE opened = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)process);
    if (opened == NULL)
    {
        return GetLastError() == ERROR_INVALID_PARAMETER;
    }
    const int ended = WaitForSingleObject(opened, 0u) == WAIT_OBJECT_0;
    CloseHandle(opened);
    return ended;
}

QryShared *qry_member_shared(const char *path)
{
    char name[32];
    qry_shared_named(path, name);
    const HANDLE section = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
    if (section == NULL)
    {
        return NULL;
    }
    // the view maps the section for as long as the map stays
    QryShared *const shared = (QryShared *)MapViewOfFile(section, FILE_MAP_ALL_ACCESS, 0u, 0u, 0u);
    CloseHandle(section);
    // a region whose whole the writer has not written yet is no run yet
    if ((shared != NULL) && (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->whole) == 0ULL))
    {
        UnmapViewOfFile(shared);
        return NULL;
    }
    return shared;
}

void qry_member_unshared(QryShared *run)
{
    UnmapViewOfFile(run);
}

const unsigned char *qry_member_file_mapped(const char *path, unsigned long long *size)
{
    static const unsigned char s_none[1] = {0u};
    wchar_t wide[QRY_WIDE_MAX_LEN];
    const HANDLE file = platform_wide(path, wide, QRY_WIDE_MAX_LEN)
                            ? CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                                          FILE_ATTRIBUTE_NORMAL, NULL)
                            : INVALID_HANDLE_VALUE;
    LARGE_INTEGER length;
    if ((file == INVALID_HANDLE_VALUE) || !GetFileSizeEx(file, &length))
    {
        if (file != INVALID_HANDLE_VALUE)
        {
            CloseHandle(file);
        }
        return NULL;
    }
    // a file's length is not negative
    *size = (unsigned long long)length.QuadPart;
    if (*size == 0ULL)
    {
        CloseHandle(file);
        return s_none;
    }
    const HANDLE section = CreateFileMappingA(file, NULL, PAGE_READONLY, 0u, 0u, NULL);
    CloseHandle(file);
    if (section == NULL)
    {
        return NULL;
    }
    const unsigned char *const view = (const unsigned char *)MapViewOfFile(section, FILE_MAP_READ, 0u, 0u, 0u);
    CloseHandle(section);
    return view;
}

void qry_member_file_unmapped(const unsigned char *bytes, unsigned long long size)
{
    if ((bytes != NULL) && (size != 0ULL))
    {
        UnmapViewOfFile(bytes);
    }
}

int qry_member_program(char *path, size_t room)
{
    wchar_t wide[QRY_WIDE_MAX_LEN];
    const DWORD length = GetModuleFileNameW(NULL, wide, QRY_WIDE_MAX_LEN);
    // the room of a path is far below what an int counts
    // the room of a path is far below what an unsigned int counts
    return (length != 0u) && (length < QRY_WIDE_MAX_LEN) && platform_narrow(wide, path, (unsigned int)room);
}
#endif
