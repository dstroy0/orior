// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_windows.c: the platform on Windows. The pages come from VirtualAlloc, a thread from CreateThread, an address
// wait from WaitOnAddress, the clock from the performance counter, and the streams from WriteFile
#include "../platform_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>

#include "platform_windows.h"

// the library of the address wait, which the linker takes from this object, and so no build names it
#if defined(_MSC_VER)
#pragma comment(lib, "synchronization.lib")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "shell32.lib")
#endif

int platform_wide(const char *text, wchar_t *wide, unsigned int capacity)
{
    // a capacity past what an int counts reads as the most that it counts
    const int room = (capacity < 0x7FFFFFFFu) ? (int)capacity : 0x7FFFFFFF;
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, room) != 0;
}

int platform_narrow(const wchar_t *wide, char *text, unsigned int capacity)
{
    // a capacity past what an int counts reads as the most that it counts
    const int room = (capacity < 0x7FFFFFFFu) ? (int)capacity : 0x7FFFFFFF;
    // A conversion that finds no room can write a part of the text first. The call thus measures the text with its
    // terminator, and writes it only where it fits
    const int needed = WideCharToMultiByte(CP_UTF8, 0u, wide, -1, EMBED_NULL, 0, EMBED_NULL, EMBED_NULL);
    return (needed > 0) && (needed <= room) &&
           (WideCharToMultiByte(CP_UTF8, 0u, wide, -1, text, room, EMBED_NULL, EMBED_NULL) != 0);
}

void *platform_pages_mapped(unsigned long long bytes)
{
    return VirtualAlloc(EMBED_NULL, (SIZE_T)bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
}

void platform_pages_released(void *at, unsigned long long bytes)
{
    // a release of a whole allocation names no size
    (void)bytes;
    (void)VirtualFree(at, 0u, MEM_RELEASE);
}

unsigned long long platform_page_bytes(void)
{
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    // Explicit cast widens the page size that the system gives
    return (unsigned long long)system.dwPageSize;
}

void *platform_pages_reserved(unsigned long long bytes)
{
    return VirtualAlloc(EMBED_NULL, (SIZE_T)bytes, MEM_RESERVE, PAGE_NOACCESS);
}

int platform_pages_committed(void *at, unsigned long long bytes)
{
    return VirtualAlloc(at, (SIZE_T)bytes, MEM_COMMIT, PAGE_READWRITE) != EMBED_NULL;
}

void platform_pages_decommitted(void *at, unsigned long long bytes)
{
    (void)VirtualFree(at, (SIZE_T)bytes, MEM_DECOMMIT);
}

void platform_pages_trimmed(void *at, unsigned long long bytes)
{
    // An unlock of pages that no lock holds takes them out of the working set. The call then fails with
    // ERROR_NOT_LOCKED, and the trim needs no more
    (void)VirtualUnlock(at, (SIZE_T)bytes);
}

// the threads that platform_thread_started keeps the records of. The mover is the single thread that the platform
// starts
#define PLATFORM_THREADS_MAX 4u
static PlatformThread s_threads[PLATFORM_THREADS_MAX];
static embed_atomic_u32 s_threads_given = EMBED_ATOMIC_INIT(0u);

static DWORD WINAPI platform_thread_entered(LPVOID supplied)
{
    // Explicit cast takes the pointer that the starter gave as the thread that it holds
    const PlatformThread *const thread = (const PlatformThread *)supplied;
    thread->run(thread->context);
    return 0u;
}

int platform_thread_let_go(PlatformThread *thread)
{
    const HANDLE started = CreateThread(EMBED_NULL, 0u, platform_thread_entered, thread, 0u, EMBED_NULL);
    if (started == EMBED_NULL)
    {
        return 0;
    }
    (void)CloseHandle(started);
    return 1;
}

int platform_thread_started(void (*run)(void *context), void *context)
{
    const embed_u32 place =
        EMBED_CALL(embed_atomic_u32_table.fetch_add, EmbedAtomicU32FetchAddCfg, .word = &s_threads_given, .value = 1u);
    if (place >= PLATFORM_THREADS_MAX)
    {
        return 0;
    }
    s_threads[place] = (PlatformThread){run, context};
    return platform_thread_let_go(&s_threads[place]);
}

embed_word platform_thread_id(void)
{
    return (embed_word)GetCurrentThreadId();
}

// the entry of a worker's thread: its call run on its context
static DWORD WINAPI platform_worker_entered(LPVOID supplied)
{
    // Explicit cast takes the pointer that the starter gave as the worker that it holds
    const PlatformWorker *const worker = (const PlatformWorker *)supplied;
    worker->run(worker->context);
    return 0u;
}

int platform_worker_started(PlatformWorker *worker, void (*run)(void *context), void *context)
{
    worker->run = run;
    worker->context = context;
    worker->running = 0;
    const HANDLE started = CreateThread(EMBED_NULL, 0u, platform_worker_entered, worker, 0u, EMBED_NULL);
    if (started == EMBED_NULL)
    {
        return 0;
    }
    _Static_assert(EMBED_SIZEOF(HANDLE) <= PLATFORM_WORKER_HANDLE_BYTES, "a HANDLE fits the handle of a worker");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = worker->handle, .src = &started, .bytes = EMBED_SIZEOF(started));
    worker->running = 1;
    return 1;
}

void platform_worker_joined(PlatformWorker *worker)
{
    if (worker->running == 0)
    {
        return;
    }
    HANDLE started = EMBED_NULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &started, .src = worker->handle, .bytes = EMBED_SIZEOF(started));
    (void)WaitForSingleObject(started, INFINITE);
    (void)CloseHandle(started);
    worker->running = 0;
}

void platform_thread_yield(void)
{
    (void)SwitchToThread();
}

void platform_thread_priority(unsigned int level)
{
    // the levels of the platform in their order, each as the priority of a thread of Windows
    static const int s_levels[4] = {THREAD_PRIORITY_NORMAL, THREAD_PRIORITY_ABOVE_NORMAL, THREAD_PRIORITY_BELOW_NORMAL,
                                    THREAD_PRIORITY_IDLE};
    (void)SetThreadPriority(GetCurrentThread(), s_levels[(level < 4u) ? level : PLATFORM_PRIORITY_WORK]);
}

void platform_paused(unsigned long long milliseconds)
{
    // a pause past what a DWORD counts sleeps the most that it counts below INFINITE
    Sleep((milliseconds < 0xFFFFFFFEULL) ? (DWORD)milliseconds : (DWORD)0xFFFFFFFEULL);
}

void platform_stack_put(VerbaLinea *line)
{
    void *frames[PLATFORM_STACK_FRAMES];
    const USHORT count = RtlCaptureStackBackTrace(1u, PLATFORM_STACK_FRAMES, frames, EMBED_NULL);
    // Explicit casts read the image's start and each frame as the addresses that they are
    const embed_address base = (embed_address)GetModuleHandleW(EMBED_NULL);
    for (USHORT at = 0u; at < count; at += 1u)
    {
        const embed_address address = (embed_address)frames[at];
        mmgr_line_put(line, " +0x");
        mmgr_line_hex(line, (embed_u64)((address >= base) ? (address - base) : address), 1u);
    }
}

unsigned int platform_processors(void)
{
    const DWORD count = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    return (count != 0u) ? (unsigned int)count : 1u;
}

unsigned int platform_processor_cores(unsigned long long *cores, unsigned int capacity)
{
    unsigned int count = 0u;
    DWORD length = 0u;
    GetLogicalProcessorInformationEx(RelationProcessorCore, EMBED_NULL, &length);
    unsigned char *const bytes =
        (length != 0u)
            ? (unsigned char *)platform_cell_taken(length, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    // the call walks the buffer as the records that filled it, each its own Size long
    if ((bytes == EMBED_NULL) || !GetLogicalProcessorInformationEx(
                                     RelationProcessorCore, (SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *)bytes, &length))
    {
        platform_cell_released(bytes, platform_place_g_program_owner);
        return 0u;
    }
    for (DWORD at = 0u; (at < length) && (count < capacity);)
    {
        // each record starts where the last one's Size ends
        const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *const core =
            (const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *)(bytes + at);
        if (core->Size == 0u)
        {
            break;
        }
        if ((core->Relationship == RelationProcessorCore) && (core->Processor.GroupMask[0].Group == 0u))
        {
            // a group's affinity is the machine word, which an unsigned long long represents whole
            cores[count] = (unsigned long long)core->Processor.GroupMask[0].Mask;
            count += 1u;
        }
        at += core->Size;
    }
    platform_cell_released(bytes, platform_place_g_program_owner);
    return count;
}

int embed_word_wait(const EmbedWordWaitCfg *args)
{
    embed_atomic_word *const word = args->word;
    const embed_atomic_word_value old_value = args->old_value;
    const embed_word nanoseconds = args->nanoseconds;
    embed_atomic_word_value compare_value = old_value;
    if (nanoseconds == 0u)
    {
        return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = word) != old_value;
    }
    // WaitOnAddress takes whole milliseconds. The limit rounds up, and a limit past what a DWORD counts waits that long
    const embed_u64 milliseconds =
        ((embed_u64)nanoseconds / 1000000ULL) + (((embed_u64)nanoseconds % 1000000ULL) != 0u);
    const DWORD waited = (nanoseconds == EMBED_WAIT_INFINITE) ? INFINITE
                         : (milliseconds < 0xfffffffeULL)     ? (DWORD)milliseconds
                                                              : (DWORD)0xfffffffeULL;
    (void)WaitOnAddress(&word->value, &compare_value, EMBED_SIZEOF(compare_value), waited);
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = word) != old_value;
}

void embed_word_wake(const EmbedWordWakeCfg *args)
{
    // WakeByAddressAll takes the address of the word as a plain pointer. The address goes through embed_address, and so
    // no cast removes the qualifier of the atomic value
    WakeByAddressAll((void *)(embed_address)&args->word->value);
}

embed_word embed_clock_ns(void)
{
    LARGE_INTEGER frequency;
    LARGE_INTEGER counter_ticks;
    (void)QueryPerformanceFrequency(&frequency);
    (void)QueryPerformanceCounter(&counter_ticks);
    // The seconds of the ticks and their rest scale apart, and so the product stays within 64 bits. Explicit casts take
    // the counts as unsigned, and Windows gives both counts as positive values
    const embed_u64 clock_ns =
        ((embed_u64)(counter_ticks.QuadPart / frequency.QuadPart) * 1000000000ULL) +
        (((embed_u64)(counter_ticks.QuadPart % frequency.QuadPart) * 1000000000ULL) / (embed_u64)frequency.QuadPart);
    // Explicit cast takes the nanoseconds modulo the word, as the contract of the clock says
    return (embed_word)clock_ns;
}

void platform_terminal_write(int errors, const char *text, unsigned long long length)
{
    const HANDLE output = GetStdHandle(errors ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    unsigned long long put = 0ULL;
    while (put < length)
    {
        // a piece is a gibibyte at max, which a DWORD counts
        const DWORD piece = (DWORD)(((length - put) < (1ULL << 30u)) ? (length - put) : (1ULL << 30u));
        DWORD wrote = 0u;
        if (!WriteFile(output, text + put, piece, &wrote, EMBED_NULL) || (wrote == 0u))
        {
            return;
        }
        put += wrote;
    }
}

int platform_terminal_is(int errors)
{
    // a console answers its mode, and a pipe or a file answers none
    DWORD mode = 0u;
    return (GetConsoleMode(GetStdHandle(errors ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE), &mode) != 0) ? 1 : 0;
}

// the UTF-16 units of a name or a value of the environment, its terminator among them, as Windows bounds them
#define PLATFORM_WIDE_ENVIRONMENT 32768u

unsigned long long platform_locale(char *out, unsigned long long capacity)
{
    if (capacity == 0ULL)
    {
        return 0ULL;
    }
    out[0] = '\0';
    wchar_t wide[LOCALE_NAME_MAX_LENGTH];
    // a capacity past what an int counts reads as the most that it counts
    const unsigned int room = (capacity < 0x7FFFFFFFULL) ? (unsigned int)capacity : 0x7FFFFFFFu;
    if ((GetUserDefaultLocaleName(wide, LOCALE_NAME_MAX_LENGTH) == 0) || !platform_narrow(wide, out, room))
    {
        out[0] = '\0';
        return 0ULL;
    }
    return (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = out, .cap = (embed_word)capacity);
}

int platform_environment_set(const char *name, const char *value)
{
    wchar_t wide_name[PLATFORM_WIDE_ENVIRONMENT];
    wchar_t wide_value[PLATFORM_WIDE_ENVIRONMENT];
    return platform_wide(name, wide_name, PLATFORM_WIDE_ENVIRONMENT) &&
           platform_wide(value, wide_value, PLATFORM_WIDE_ENVIRONMENT) &&
           (SetEnvironmentVariableW(wide_name, wide_value) != 0);
}

unsigned long long platform_environment(const char *name, char *out, unsigned long long capacity)
{
    if (capacity != 0ULL)
    {
        out[0] = '\0';
    }
    wchar_t wide_name[PLATFORM_WIDE_ENVIRONMENT];
    wchar_t wide_value[PLATFORM_WIDE_ENVIRONMENT];
    // the system answers the length where the value fits, and the room it needs where it does not
    const DWORD length = platform_wide(name, wide_name, PLATFORM_WIDE_ENVIRONMENT)
                             ? GetEnvironmentVariableW(wide_name, wide_value, PLATFORM_WIDE_ENVIRONMENT)
                             : 0u;
    // a capacity past what an unsigned int counts reads as the most that it counts
    const unsigned int room = (unsigned int)((capacity < 0xFFFFFFFFULL) ? capacity : 0xFFFFFFFFULL);
    if ((length == 0u) || (length >= PLATFORM_WIDE_ENVIRONMENT) || !platform_narrow(wide_value, out, room))
    {
        if (capacity != 0ULL)
        {
            out[0] = '\0';
        }
        return 0ULL;
    }
    return (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = out, .cap = (embed_word)capacity);
}

int platform_file_modified(const char *path, unsigned long long *microseconds)
{
    *microseconds = 0ULL;
    wchar_t wide[PLATFORM_WIDE_PATH];
    WIN32_FILE_ATTRIBUTE_DATA found;
    if (!platform_wide(path, wide, PLATFORM_WIDE_PATH) || !GetFileAttributesExW(wide, GetFileExInfoStandard, &found))
    {
        return 0;
    }
    // The time counts steps of 100 nanoseconds from 1601. 11644473600 seconds come before 1970, and a file of this
    // tree comes after 1970
    const unsigned long long steps =
        ((unsigned long long)found.ftLastWriteTime.dwHighDateTime << 32u) | found.ftLastWriteTime.dwLowDateTime;
    *microseconds = (steps / 10ULL) - 11644473600000000ULL;
    return 1;
}

int platform_file_size(const char *path, unsigned long long *bytes)
{
    *bytes = 0ULL;
    wchar_t wide[PLATFORM_WIDE_PATH];
    WIN32_FILE_ATTRIBUTE_DATA found;
    if (!platform_wide(path, wide, PLATFORM_WIDE_PATH) || !GetFileAttributesExW(wide, GetFileExInfoStandard, &found))
    {
        return 0;
    }
    *bytes = ((unsigned long long)found.nFileSizeHigh << 32u) | (unsigned long long)found.nFileSizeLow;
    return 1;
}

// the file at the UTF-8 `path` opened to read, shared with every other opener, or INVALID_HANDLE_VALUE
static HANDLE platform_file_opened(const char *path)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    return platform_wide(path, wide, PLATFORM_WIDE_PATH)
               ? CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, EMBED_NULL,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, EMBED_NULL)
               : INVALID_HANDLE_VALUE;
}

int platform_file_read(const char *path, void *out, unsigned long long capacity, unsigned long long *bytes)
{
    *bytes = 0ULL;
    const HANDLE file = platform_file_opened(path);
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    LARGE_INTEGER size;
    // a file size is never negative
    int ok = (GetFileSizeEx(file, &size) != 0) && ((unsigned long long)size.QuadPart <= capacity);
    const unsigned long long whole = ok ? (unsigned long long)size.QuadPart : 0ULL;
    // Explicit cast reads the destination as its bytes
    char *const into = (char *)out;
    while (ok && (*bytes < whole))
    {
        // a piece is a gibibyte at max, which a DWORD counts
        const DWORD piece = (DWORD)(((whole - *bytes) < (1ULL << 30u)) ? (whole - *bytes) : (1ULL << 30u));
        DWORD got = 0u;
        ok = (ReadFile(file, into + *bytes, piece, &got, EMBED_NULL) != 0) && (got != 0u);
        *bytes += got;
    }
    (void)CloseHandle(file);
    return ok;
}

int platform_file_read_at(const char *path, unsigned long long from, void *out, unsigned long long count,
                          unsigned long long *got)
{
    *got = 0ULL;
    const HANDLE file = platform_file_opened(path);
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    // Explicit cast reads the destination as its bytes
    unsigned char *const into = (unsigned char *)out;
    int read_state = 1;
    while (read_state && (*got < count))
    {
        OVERLAPPED at;
        memor.set(&(MemoriaCfg){.dst = &at, .val = 0, .bytes = EMBED_SIZEOF(at)});
        // the offset's low and high words, each what a DWORD stores
        at.Offset = (DWORD)((from + *got) & 0xffffffffULL);
        at.OffsetHigh = (DWORD)((from + *got) >> 32u);
        // one read takes at max a gibibyte, which a DWORD counts
        const DWORD piece = (DWORD)(((count - *got) < (1ULL << 30u)) ? (count - *got) : (1ULL << 30u));
        DWORD read = 0u;
        const BOOL done = ReadFile(file, into + *got, piece, &read, &at);
        // a read past the file's end is the file's end
        read_state = (done || (GetLastError() == ERROR_HANDLE_EOF)) && (read != 0u);
        *got += read;
    }
    (void)CloseHandle(file);
    return 1;
}

int platform_file_read_uncached(const char *path, unsigned long long from, void *out, unsigned long long count,
                                unsigned long long *got)
{
    *got = 0ULL;
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE file =
        platform_wide(path, wide, PLATFORM_WIDE_PATH)
            ? CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, EMBED_NULL,
                          OPEN_EXISTING, FILE_FLAG_NO_BUFFERING | FILE_FLAG_SEQUENTIAL_SCAN, EMBED_NULL)
            : INVALID_HANDLE_VALUE;
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    // The steps start on the sector at or before `from`, and each step reads a whole count of sectors into the pages
    const unsigned long long last = from + count;
    const unsigned long long start = from & ~(PLATFORM_UNCACHED_ALIGN - 1ULL);
    const unsigned long long span =
        ((last - start) + PLATFORM_UNCACHED_ALIGN - 1ULL) & ~(PLATFORM_UNCACHED_ALIGN - 1ULL);
    const unsigned long long block =
        (span < PLATFORM_UNCACHED_BLOCK) ? ((span != 0ULL) ? span : PLATFORM_UNCACHED_ALIGN) : PLATFORM_UNCACHED_BLOCK;
    // Explicit cast reads the pages and the destination as their bytes
    unsigned char *const pages = (unsigned char *)platform_pages_mapped(block);
    unsigned char *const into = (unsigned char *)out;
    int read_state = (pages != EMBED_NULL);
    int ended = 0;
    for (unsigned long long at = start; read_state && (ended == 0) && (at < last); at += block)
    {
        OVERLAPPED place;
        memor.set(&(MemoriaCfg){.dst = &place, .val = 0, .bytes = EMBED_SIZEOF(place)});
        // the offset's low and high words, each what a DWORD stores
        place.Offset = (DWORD)(at & 0xffffffffULL);
        place.OffsetHigh = (DWORD)(at >> 32u);
        DWORD read = 0u;
        // Explicit cast narrows the block, PLATFORM_UNCACHED_BLOCK at max, to the DWORD that the call takes
        const BOOL done = ReadFile(file, pages, (DWORD)block, &read, &place);
        // a read past the file's end is the file's end
        read_state = done || (GetLastError() == ERROR_HANDLE_EOF);
        ended = (read < block);
        const unsigned long long first = (at > from) ? at : from;
        const unsigned long long end = ((at + read) < last) ? (at + read) : last;
        if (read_state && (end > first))
        {
            // Explicit cast narrows the piece, PLATFORM_UNCACHED_BLOCK at max, to the size of a copy
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = into + (first - from), .src = pages + (first - at),
                       .bytes = (embed_word)(end - first));
            *got += end - first;
        }
    }
    if (pages != EMBED_NULL)
    {
        platform_pages_released(pages, block);
    }
    (void)CloseHandle(file);
    return read_state;
}

long long platform_file_made(const char *path)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE file = platform_wide(path, wide, PLATFORM_WIDE_PATH)
                            ? CreateFileW(wide, GENERIC_WRITE, FILE_SHARE_READ, EMBED_NULL, CREATE_ALWAYS,
                                          FILE_ATTRIBUTE_NORMAL, EMBED_NULL)
                            : INVALID_HANDLE_VALUE;
    return (file == INVALID_HANDLE_VALUE) ? -1 : (long long)(intptr_t)file;
}

_Static_assert((PLATFORM_FILE_PIECE_BYTES != 0ULL) && (PLATFORM_FILE_PIECE_BYTES <= (1ULL << 30u)),
               "PLATFORM_FILE_PIECE_BYTES must be a write call's bytes, at max a gibibyte");

int platform_file_put(long long file, const unsigned char *bytes, unsigned long long size)
{
    unsigned long long done = 0ULL;
    while (done < size)
    {
        // a write is at max PLATFORM_FILE_PIECE_BYTES, at max a gibibyte, which a DWORD counts
        const DWORD piece =
            (DWORD)(((size - done) < PLATFORM_FILE_PIECE_BYTES) ? (size - done) : PLATFORM_FILE_PIECE_BYTES);
        DWORD wrote = 0u;
        if (!WriteFile((HANDLE)(intptr_t)file, bytes + done, piece, &wrote, EMBED_NULL) || (wrote == 0u))
        {
            return 0;
        }
        done += wrote;
    }
    return 1;
}

int platform_file_durable(long long file)
{
    return FlushFileBuffers((HANDLE)(intptr_t)file) != 0;
}

int platform_file_closed(long long file)
{
    const int flushed = platform_file_durable(file);
    return (CloseHandle((HANDLE)(intptr_t)file) != 0) && flushed;
}

// A rename fails with `ERROR_SHARING_VIOLATION` or `ERROR_ACCESS_DENIED` while another handle has one of the two files
// open without `FILE_SHARE_DELETE`. Such a handle is short: a reader opens the file, reads it and closes it. The rename
// tries again every PLATFORM_PLACED_PAUSE_MS for PLATFORM_PLACED_TRIES tries at max, and fails after them
#define PLATFORM_PLACED_TRIES 50u
#define PLATFORM_PLACED_PAUSE_MS 10u

int platform_wide_moved(const wchar_t *from, const wchar_t *to, unsigned long flags)
{
    DWORD why = ERROR_SUCCESS;
    for (unsigned int tried = 0u; tried < PLATFORM_PLACED_TRIES; tried += 1u)
    {
        if (MoveFileExW(from, to, flags) != 0)
        {
            return 1;
        }
        why = GetLastError();
        // a folder or a read-only file at `to` refuses each try, and thus the first refusal is the answer
        const DWORD there = GetFileAttributesW(to);
        const int refuses = (there != INVALID_FILE_ATTRIBUTES) &&
                            ((there & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_READONLY)) != 0u);
        if (refuses || ((why != ERROR_SHARING_VIOLATION) && (why != ERROR_ACCESS_DENIED)))
        {
            break;
        }
        platform_paused(PLATFORM_PLACED_PAUSE_MS);
    }
    SetLastError(why);
    return 0;
}

int platform_file_placed(const char *beside, const char *placed)
{
    wchar_t wide_beside[PLATFORM_WIDE_PATH];
    wchar_t wide_placed[PLATFORM_WIDE_PATH];
    const int named = platform_wide(beside, wide_beside, PLATFORM_WIDE_PATH) &&
                      platform_wide(placed, wide_placed, PLATFORM_WIDE_PATH);
    if (named && platform_wide_moved(wide_beside, wide_placed, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        return 1;
    }
    if (named)
    {
        DeleteFileW(wide_beside);
    }
    return 0;
}

// `count` bytes of `data` written to the file at the UTF-8 `path`. Where `fresh` is 1, the call makes the file new in
// place of any file there. Where `fresh` is 0, it writes after the end of the file there. The return is 1 where every
// byte went. While a write goes after the end, another handle can read the bytes before it
static int platform_path_put(const char *path, const void *data, unsigned long long count, int fresh)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE file =
        platform_wide(path, wide, PLATFORM_WIDE_PATH)
            ? CreateFileW(wide, (fresh != 0) ? GENERIC_WRITE : FILE_APPEND_DATA, (fresh != 0) ? 0u : FILE_SHARE_READ,
                          EMBED_NULL, (fresh != 0) ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, EMBED_NULL)
            : INVALID_HANDLE_VALUE;
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    // Explicit cast reads the source as its bytes
    const int ok = platform_file_put((long long)(intptr_t)file, (const unsigned char *)data, count);
    return (CloseHandle(file) != 0) && ok;
}

int platform_file_written(const char *path, const void *data, unsigned long long count)
{
    return platform_path_put(path, data, count, 1);
}

const unsigned char *platform_file_mapped(const char *path, unsigned long long *size)
{
    static const unsigned char s_none[1] = {0u};
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE file = platform_wide(path, wide, PLATFORM_WIDE_PATH)
                            ? CreateFileW(wide, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, EMBED_NULL,
                                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, EMBED_NULL)
                            : INVALID_HANDLE_VALUE;
    LARGE_INTEGER length;
    if ((file == INVALID_HANDLE_VALUE) || !GetFileSizeEx(file, &length))
    {
        if (file != INVALID_HANDLE_VALUE)
        {
            CloseHandle(file);
        }
        return EMBED_NULL;
    }
    // a file's length is not negative
    *size = (unsigned long long)length.QuadPart;
    if (*size == 0ULL)
    {
        CloseHandle(file);
        return s_none;
    }
    const HANDLE section = CreateFileMappingA(file, EMBED_NULL, PAGE_READONLY, 0u, 0u, EMBED_NULL);
    CloseHandle(file);
    if (section == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const unsigned char *const view = (const unsigned char *)MapViewOfFile(section, FILE_MAP_READ, 0u, 0u, 0u);
    CloseHandle(section);
    return view;
}

void platform_file_unmapped(const unsigned char *bytes, unsigned long long size)
{
    if ((bytes != EMBED_NULL) && (size != 0ULL))
    {
        UnmapViewOfFile(bytes);
    }
}

int platform_file_written_at(const char *path, unsigned long long at, const void *data, unsigned long long count)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE file =
        platform_wide(path, wide, PLATFORM_WIDE_PATH)
            ? CreateFileW(wide, GENERIC_WRITE, 0u, EMBED_NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, EMBED_NULL)
            : INVALID_HANDLE_VALUE;
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    // Explicit cast reads the source as its bytes
    const char *const from = (const char *)data;
    unsigned long long put = 0ULL;
    int ok = 1;
    while (ok && (put < count))
    {
        OVERLAPPED place;
        memor.set(&(MemoriaCfg){.dst = &place, .val = 0, .bytes = EMBED_SIZEOF(place)});
        // the offset's low and high words, each what a DWORD stores
        place.Offset = (DWORD)((at + put) & 0xffffffffULL);
        place.OffsetHigh = (DWORD)((at + put) >> 32u);
        // a piece is a gibibyte at max, which a DWORD counts
        const DWORD piece = (DWORD)(((count - put) < (1ULL << 30u)) ? (count - put) : (1ULL << 30u));
        DWORD wrote = 0u;
        ok = (WriteFile(file, from + put, piece, &wrote, &place) != 0) && (wrote != 0u);
        put += wrote;
    }
    ok = (CloseHandle(file) != 0) && ok;
    return ok;
}

int platform_file_appended(const char *path, const void *data, unsigned long long count)
{
    return platform_path_put(path, data, count, 0);
}

unsigned long long platform_stream_opened(const char *path, int type)
{
    // a type for update opens as its plain type, and the handle reads the file as well
    const int update = type >= PLATFORM_STREAM_UPDATE;
    const int plain = update ? (type - PLATFORM_STREAM_UPDATE) : type;
    const DWORD written = (plain == 0) ? 0u : ((plain == 1) ? GENERIC_WRITE : FILE_APPEND_DATA);
    const DWORD access = ((plain == 0) || update) ? (GENERIC_READ | written) : written;
    const DWORD disposition = (plain == 0) ? OPEN_EXISTING : ((plain == 1) ? CREATE_ALWAYS : OPEN_ALWAYS);
    // The file shares reads and writes with the other handles of it, as fopen shares them. A read then opens a file
    // that another handle holds open to write. A handle that shares no write keeps the refusal it asks for
    wchar_t wide[PLATFORM_WIDE_PATH];
    const HANDLE file = platform_wide(path, wide, PLATFORM_WIDE_PATH)
                            ? CreateFileW(wide, access, FILE_SHARE_READ | FILE_SHARE_WRITE, EMBED_NULL, disposition,
                                          FILE_ATTRIBUTE_NORMAL, EMBED_NULL)
                            : INVALID_HANDLE_VALUE;
    // Explicit cast carries the handle as the integer that platform_file.c holds, and a handle is never 0
    return (file == INVALID_HANDLE_VALUE) ? 0ULL : (unsigned long long)(embed_address)file;
}

unsigned long long platform_stream_put(unsigned long long handle, const void *bytes, unsigned long long count)
{
    // Explicit casts read the integer back as the handle and the source as its bytes
    const HANDLE file = (HANDLE)(embed_address)handle;
    const char *const from = (const char *)bytes;
    unsigned long long put = 0ULL;
    while (put < count)
    {
        // a piece is a gibibyte at max, which a DWORD counts
        const DWORD piece = (DWORD)(((count - put) < (1ULL << 30u)) ? (count - put) : (1ULL << 30u));
        DWORD wrote = 0u;
        if ((WriteFile(file, from + put, piece, &wrote, EMBED_NULL) == 0) || (wrote == 0u))
        {
            return put;
        }
        put += wrote;
    }
    return put;
}

unsigned long long platform_stream_input(void)
{
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    // Explicit cast carries the handle as the integer that platform_file.c holds
    return ((input == INVALID_HANDLE_VALUE) || (input == EMBED_NULL)) ? 0ULL : (unsigned long long)(embed_address)input;
}

unsigned long long platform_stream_got(unsigned long long handle, void *out, unsigned long long capacity)
{
    // Explicit cast reads the integer back as the handle
    const HANDLE file = (HANDLE)(embed_address)handle;
    // a piece is a gibibyte at max, which a DWORD counts
    const DWORD piece = (DWORD)((capacity < (1ULL << 30u)) ? capacity : (1ULL << 30u));
    DWORD read = 0u;
    return (ReadFile(file, out, piece, &read, EMBED_NULL) != 0) ? (unsigned long long)read : 0ULL;
}

long long platform_stream_placed(unsigned long long handle, long long offset, int whence)
{
    // Explicit cast reads the integer back as the handle
    const HANDLE file = (HANDLE)(embed_address)handle;
    LARGE_INTEGER distance;
    LARGE_INTEGER placed;
    distance.QuadPart = offset;
    const DWORD method = (whence == 0) ? FILE_BEGIN : ((whence == 1) ? FILE_CURRENT : FILE_END);
    return (SetFilePointerEx(file, distance, &placed, method) != 0) ? (long long)placed.QuadPart : -1LL;
}

int platform_stream_shut(unsigned long long handle)
{
    // Explicit cast reads the integer back as the handle
    return CloseHandle((HANDLE)(embed_address)handle) != 0;
}

int platform_file_relocated(const char *from, const char *to)
{
    wchar_t wide_from[PLATFORM_WIDE_PATH];
    wchar_t wide_to[PLATFORM_WIDE_PATH];
    if (!platform_wide(from, wide_from, PLATFORM_WIDE_PATH) || !platform_wide(to, wide_to, PLATFORM_WIDE_PATH))
    {
        return PLATFORM_MOVE_FAILED;
    }
    if (platform_wide_moved(wide_from, wide_to, MOVEFILE_REPLACE_EXISTING))
    {
        return PLATFORM_MOVE_DONE;
    }
    return (GetLastError() == ERROR_NOT_SAME_DEVICE) ? PLATFORM_MOVE_ACROSS : PLATFORM_MOVE_FAILED;
}

int platform_file_removed(const char *path)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    return platform_wide(path, wide, PLATFORM_WIDE_PATH) && (DeleteFileW(wide) != 0);
}

int platform_folder_removed(const char *path)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    return platform_wide(path, wide, PLATFORM_WIDE_PATH) && (RemoveDirectoryW(wide) != 0);
}

// 1 where the UTF-16 `wide` names a folder
static int platform_folder_is_wide(const wchar_t *wide)
{
    const DWORD attributes = GetFileAttributesW(wide);
    return (attributes != INVALID_FILE_ATTRIBUTES) && ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0u);
}

int platform_folder_is(const char *path)
{
    wchar_t wide[PLATFORM_WIDE_PATH];
    return platform_wide(path, wide, PLATFORM_WIDE_PATH) && platform_folder_is_wide(wide);
}

// the separators of a path on Windows, the one that Windows writes, and the mark that ends a drive's name
static const char s_separators[] = "/\\";

const char *platform_separators(void)
{
    return s_separators;
}

static const char s_separator[] = "\\";

const char *platform_separator(void)
{
    return s_separator;
}

static const char s_drive_mark = ':';

char platform_drive_mark(void)
{
    return s_drive_mark;
}

static const char s_list_separator = ';';

char platform_list_separator(void)
{
    return s_list_separator;
}

int platform_folder_made_as(const char *path, unsigned int mode)
{
    // a folder made on Windows takes the rights of the folder above it, and so the mode names nothing here
    (void)mode;
    wchar_t wide[PLATFORM_WIDE_PATH];
    return platform_wide(path, wide, PLATFORM_WIDE_PATH) &&
           ((CreateDirectoryW(wide, EMBED_NULL) != 0) || platform_folder_is_wide(wide));
}

int platform_folder_listed(const char *path, PlatformFolderEntry each, void *context)
{
    char pattern[PLATFORM_PATH_BYTES];
    VerbaLinea line = mmgr_line_over(pattern, EMBED_SIZEOF(pattern));
    mmgr_line_put(&line, path);
    const embed_word length = mmgr_line_finish(&line);
    // the top of a disk ends in a slash, and two slashes at the start of a path name a computer of the network
    const int slashed = (length != 0u) && ((pattern[length - 1u] == '/') || (pattern[length - 1u] == '\\'));
    mmgr_line_put(&line, slashed ? "*" : "\\*");
    (void)mmgr_line_finish(&line);
    wchar_t wide[PLATFORM_WIDE_PATH];
    wchar_t wide_pattern[PLATFORM_WIDE_PATH];
    if (!mmgr_line_ok(&line) || !platform_wide(path, wide, PLATFORM_WIDE_PATH) || !platform_folder_is_wide(wide) ||
        !platform_wide(pattern, wide_pattern, PLATFORM_WIDE_PATH))
    {
        return 0;
    }
    WIN32_FIND_DATAW entry;
    const HANDLE search = FindFirstFileExW(wide_pattern, FindExInfoBasic, &entry, FindExSearchNameMatch, EMBED_NULL,
                                           FIND_FIRST_EX_LARGE_FETCH);
    if (search == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    do
    {
        // a name of a file is at max MAX_PATH units, and each unit is at max three bytes of UTF-8
        char name[(3u * MAX_PATH) + 1u];
        const int named = platform_narrow(entry.cFileName, name, EMBED_SIZEOF(name));
        const int dot = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = ".", .ci = EMBED_FALSE) ||
                        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "..", .ci = EMBED_FALSE);
        if (named && !dot)
        {
            each(context, name, (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0u);
        }
    } while (FindNextFileW(search, &entry) != 0);
    (void)FindClose(search);
    return 1;
}

unsigned long long platform_process_id(void)
{
    return (unsigned long long)GetCurrentProcessId();
}

// the 100 ns ticks of the system's time from the start of 1601 to the start of 1970
#define PLATFORM_EPOCH_TICKS 116444736000000000ULL

unsigned long long platform_epoch_microseconds(void)
{
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    // Explicit casts carry the two halves of the 100 ns ticks into one word
    const unsigned long long ticks =
        ((unsigned long long)now.dwHighDateTime << 32u) | (unsigned long long)now.dwLowDateTime;
    return (ticks > PLATFORM_EPOCH_TICKS) ? ((ticks - PLATFORM_EPOCH_TICKS) / 10ULL) : 0ULL;
}

// the handler of the interrupt of the console, or EMBED_NULL where the system ends the process on it
static PlatformSignalHandler volatile s_interrupt_handler = EMBED_NULL;

// One event of control of the console heard: an interrupt or a break goes to the handler of the interrupt where the
// platform holds one. TRUE where the handler took it, FALSE where the system takes it
static BOOL WINAPI platform_console_heard(DWORD event)
{
    const PlatformSignalHandler handler = s_interrupt_handler;
    if (((event != CTRL_C_EVENT) && (event != CTRL_BREAK_EVENT)) || (handler == EMBED_NULL))
    {
        return FALSE;
    }
    handler(PLATFORM_SIGNAL_INTERRUPT);
    return TRUE;
}

PlatformSignalHandler platform_signal_handled(int number, PlatformSignalHandler handler)
{
    // the console of Windows gives the interrupt alone of the signals
    if (number != PLATFORM_SIGNAL_INTERRUPT)
    {
        return EMBED_NULL;
    }
    static LONG registered = 0;
    if (InterlockedExchange(&registered, 1) == 0)
    {
        (void)SetConsoleCtrlHandler(platform_console_heard, TRUE);
    }
    // Explicit casts carry the handler through the exchange of a pointer of the system
    return (PlatformSignalHandler)InterlockedExchangePointer((PVOID volatile *)&s_interrupt_handler, (PVOID)handler);
}

// The UTF-16 units of a command line, its terminator among them, as CreateProcess bounds them. A unit is 3 bytes of
// UTF-8 at most, and a word's terminator takes the place of a unit between words. A word takes 2 units at least
#define PLATFORM_COMMAND_LINE_UNITS 32768u
#define PLATFORM_ARGUMENT_BYTES (4u * PLATFORM_COMMAND_LINE_UNITS)
#define PLATFORM_ARGUMENT_WORDS ((PLATFORM_COMMAND_LINE_UNITS / 2u) + 1u)

// The words of the command line, and the array of them that ends with EMBED_NULL. They last as long as the process,
// outside the pool, as the words that the entry of a POSIX system gives. Thus the pool empties for a request with no
// cell out
static char s_argument_text[PLATFORM_ARGUMENT_BYTES];
static char *s_arguments[PLATFORM_ARGUMENT_WORDS + 1u];

char **platform_arguments_read(int *count)
{
    int wide_count = 0;
    LPWSTR *const wide = CommandLineToArgvW(GetCommandLineW(), &wide_count);
    *count = 0;
    if (wide == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // The bounds hold each command line that Windows starts a process with. A word that does not fit ends the read
    unsigned int used = 0u;
    int made = 0;
    for (int at = 0; (at < wide_count) && (made < (int)PLATFORM_ARGUMENT_WORDS); at += 1)
    {
        // Explicit cast narrows the room left, PLATFORM_ARGUMENT_BYTES at most, to the int that the call takes. The
        // bytes of the word as UTF-8 go in with their terminator
        const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide[at], -1, s_argument_text + used,
                                              (int)(PLATFORM_ARGUMENT_BYTES - used), EMBED_NULL, EMBED_NULL);
        if (bytes <= 0)
        {
            break;
        }
        s_arguments[made] = s_argument_text + used;
        // Explicit cast widens the count of the bytes, which the call gives above 0
        used += (unsigned int)bytes;
        made += 1;
    }
    (void)LocalFree(wide);
    s_arguments[made] = EMBED_NULL;
    *count = made;
    return s_arguments;
}

void platform_process_exited(int code)
{
    // Explicit cast carries the exit code to the unsigned code of the system, as the C library carries it
    ExitProcess((UINT)code);
}

void *platform_library_opened(const char *name)
{
    // the call keeps a module handle as a plain pointer, as the other systems keep theirs. The name goes as UTF-16
    wchar_t wide[PLATFORM_WIDE_PATH];
    return platform_wide(name, wide, PLATFORM_WIDE_PATH) ? (void *)LoadLibraryW(wide) : EMBED_NULL;
}

void *platform_library_symbol(void *library, const char *name)
{
    // the address of a symbol is the function or the object that it names. It stays a plain pointer until the caller
    // casts it back
    return (void *)GetProcAddress((HMODULE)library, name);
}

void platform_library_closed(void *library)
{
    (void)FreeLibrary((HMODULE)library);
}

void platform_process_aborted(void)
{
    // the code 3 is the code of an abort on Windows. A process that terminates itself stops the thread that calls
    // there, and the call does not return (TerminateProcess, Microsoft Learn). The compiler does not know it, and the
    // spin after the call is the end that it sees
    (void)TerminateProcess(GetCurrentProcess(), 3u);
    for (;;)
    {
    }
}

int platform_error_last(void)
{
    // Explicit cast takes the code of Windows, which stays below 2^31, as int
    return (int)GetLastError();
}

int platform_calendar_read(PlatformCalendar *calendar)
{
    SYSTEMTIME local;
    GetLocalTime(&local);
    *calendar = (PlatformCalendar){local.wYear, local.wMonth, local.wDay, local.wHour, local.wMinute, local.wSecond};
    return 1;
}

embed_word platform_module_path(char *path, embed_word room)
{
    HMODULE module = EMBED_NULL;
    // the address of this function names the module that holds it, and the count of its loads stays as it is
    if ((room == 0u) ||
        !GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCSTR)(void *)&platform_module_path, &module))
    {
        return 0u;
    }
    // the path comes as UTF-16 and goes to the caller as UTF-8
    wchar_t wide[PLATFORM_WIDE_PATH];
    const DWORD length = GetModuleFileNameW(module, wide, PLATFORM_WIDE_PATH);
    // Explicit cast takes the room, below 2^31, as the count of the conversion
    if ((length == 0u) || (length >= PLATFORM_WIDE_PATH) || !platform_narrow(wide, path, (unsigned int)room))
    {
        return 0u;
    }
    return cellul.len(&(CatenaFinitaCfg){.src = path, .cap = room});
}

embed_word platform_program_path(char *path, embed_word room)
{
    // the path comes as UTF-16 and goes to the caller as UTF-8
    wchar_t wide[PLATFORM_WIDE_PATH];
    const DWORD length = (room == 0u) ? 0u : GetModuleFileNameW(EMBED_NULL, wide, PLATFORM_WIDE_PATH);
    // Explicit cast takes the room, below 2^31, as the count of the conversion
    if ((length == 0u) || (length >= PLATFORM_WIDE_PATH) || !platform_narrow(wide, path, (unsigned int)room))
    {
        return 0u;
    }
    return cellul.len(&(CatenaFinitaCfg){.src = path, .cap = room});
}

long platform_program_run(const char *const *arguments, const char *log)
{
    return platform_program_run_in(arguments, EMBED_NULL, log, EMBED_NULL, 0);
}

// a file of the output of a program, open for the program to write and to pass on. The call makes or replaces it, or
// writes after its end where `append` is 1
static HANDLE platform_run_file(const char *path, int append)
{
    SECURITY_ATTRIBUTES inherited = {EMBED_SIZEOF(SECURITY_ATTRIBUTES), EMBED_NULL, TRUE};
    wchar_t wide[PLATFORM_WIDE_PATH];
    return platform_wide(path, wide, PLATFORM_WIDE_PATH)
               ? CreateFileW(wide, (append != 0) ? FILE_APPEND_DATA : GENERIC_WRITE, FILE_SHARE_READ, &inherited,
                             (append != 0) ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, EMBED_NULL)
               : INVALID_HANDLE_VALUE;
}

// The work of one run: its command line and its folder as UTF-16. Each run takes a cell of its own, as a start does
// (platform_windows_programs.c), and so two runs on two threads share nothing
typedef struct
{
    wchar_t line[PLATFORM_COMMAND_LINE_BYTES];
    wchar_t folder[PLATFORM_WIDE_PATH];
} PlatformRunCell;

long platform_program_run_in(const char *const *arguments, const char *folder, const char *output, const char *errors,
                             int append)
{
    if (!platform_programs_open())
    {
        return -1L;
    }
    // the command line: each argument in quotes, a space between them. The line has the bound that Windows sets on a
    // command line, and a line past it does not start
    char line[PLATFORM_COMMAND_LINE_BYTES];
    VerbaLinea command = mmgr_line_over(line, EMBED_SIZEOF(line));
    for (unsigned long long at = 0ULL; arguments[at] != EMBED_NULL; at += 1ULL)
    {
        mmgr_line_put(&command, (at == 0ULL) ? "\"" : " \"");
        mmgr_line_put(&command, arguments[at]);
        mmgr_line_ch(&command, '"');
    }
    (void)mmgr_line_finish(&command);
    if (!mmgr_line_ok(&command))
    {
        return -1L;
    }
    // the line and the folder go as UTF-16 (platform_windows.h)
    PlatformRunCell *const cell = (PlatformRunCell *)platform_cell_taken(
        EMBED_SIZEOF(PlatformRunCell), (unsigned int)platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((cell == EMBED_NULL) || !platform_wide(line, cell->line, PLATFORM_COMMAND_LINE_BYTES) ||
        ((folder != EMBED_NULL) && !platform_wide(folder, cell->folder, PLATFORM_WIDE_PATH)))
    {
        if (cell != EMBED_NULL)
        {
            platform_cell_released(cell, (unsigned int)platform_place_g_program_owner);
        }
        return -1L;
    }
    const HANDLE out_file = platform_run_file(output, append);
    const HANDLE error_file = (errors != EMBED_NULL) ? platform_run_file(errors, append) : out_file;
    if ((out_file == INVALID_HANDLE_VALUE) || (error_file == INVALID_HANDLE_VALUE))
    {
        if (out_file != INVALID_HANDLE_VALUE)
        {
            (void)CloseHandle(out_file);
        }
        if ((errors != EMBED_NULL) && (error_file != INVALID_HANDLE_VALUE))
        {
            (void)CloseHandle(error_file);
        }
        platform_cell_released(cell, (unsigned int)platform_place_g_program_owner);
        return -1L;
    }
    STARTUPINFOW startup = {.cb = EMBED_SIZEOF(STARTUPINFOW)};
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = out_file;
    startup.hStdError = error_file;
    PROCESS_INFORMATION process = {EMBED_NULL, EMBED_NULL, 0u, 0u};
    DWORD status = 1u;
    const BOOL started =
        CreateProcessW(EMBED_NULL, cell->line, EMBED_NULL, EMBED_NULL, TRUE, CREATE_NO_WINDOW, EMBED_NULL,
                       (folder != EMBED_NULL) ? cell->folder : EMBED_NULL, &startup, &process);
    if (started)
    {
        (void)WaitForSingleObject(process.hProcess, INFINITE);
        (void)GetExitCodeProcess(process.hProcess, &status);
        (void)CloseHandle(process.hThread);
        (void)CloseHandle(process.hProcess);
    }
    (void)CloseHandle(out_file);
    if (errors != EMBED_NULL)
    {
        (void)CloseHandle(error_file);
    }
    platform_cell_released(cell, (unsigned int)platform_place_g_program_owner);
    // an exit code of the system is a DWORD, and a long holds every code that a program returns
    return started ? (long)status : -1L;
}

#endif
