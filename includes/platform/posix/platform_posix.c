// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_posix.c: the platform on the POSIX systems, through the calls of the kernel (posix_kernel.h). The pages come
// from mmap, a thread from the kernel layer, the clock from the monotonic clock, and the streams from write. The
// address wait, the id and the level of a thread are the system's own (linux/platform_linux.c,
// macos/platform_macos.c)
#include "platform_posix.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)
#include "posix_kernel.h"
#if defined(__linux__)
#include "linux/linux_runtime.h"
#endif

// the bytes of the stack of a thread that the platform starts
#define PLATFORM_THREAD_STACK_BYTES (8ULL << 20u)

void *platform_pages_mapped(unsigned long long bytes)
{
    void *const at = kernel_mmap(EMBED_NULL, (embed_word)bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                 KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    return (at == KERNEL_MAP_FAILED) ? EMBED_NULL : at;
}

void platform_pages_released(void *at, unsigned long long bytes)
{
    (void)kernel_munmap(at, (embed_word)bytes);
}

unsigned long long platform_page_bytes(void)
{
    // The kernel sets the page size, and it is not the same on all machines. If the system does not answer, the
    // value is 65536, the largest page of aarch64. A page that is too large keeps a release inside its span. A page
    // that is too small lets madvise clear the bytes after the span.
    const embed_word page = kernel_page_bytes();
    return (page > 0u) ? (unsigned long long)page : 65536ULL;
}

void *platform_pages_reserved(unsigned long long bytes)
{
    // the reserve maps the addresses with no access, and a commit of a span inside it opens that span
    void *const at =
        kernel_mmap(EMBED_NULL, (embed_word)bytes, KERNEL_PROT_NONE, KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    return (at == KERNEL_MAP_FAILED) ? EMBED_NULL : at;
}

int platform_pages_committed(void *at, unsigned long long bytes)
{
    return kernel_mprotect(at, (embed_word)bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE) == 0;
}

void platform_pages_decommitted(void *at, unsigned long long bytes)
{
    // a new map with no access over the span drops its pages, and the span stays reserved as the reserve left it
    (void)kernel_mmap(at, (embed_word)bytes, KERNEL_PROT_NONE,
                      KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS | KERNEL_MAP_FIXED, -1, 0);
}

// the threads that platform_thread_started keeps the records of. The mover is the single thread that the platform
// starts
#define PLATFORM_THREADS_MAX 4u
static PlatformThread s_threads[PLATFORM_THREADS_MAX];
static embed_atomic_u32 s_threads_given = EMBED_ATOMIC_INIT(0u);

int platform_thread_let_go(PlatformThread *thread)
{
    KernelThread *started = EMBED_NULL;
    return kernel_thread_started(&started, thread->run, thread->context, PLATFORM_THREAD_STACK_BYTES, 1) == 0;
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

int platform_worker_started(PlatformWorker *worker, void (*run)(void *context), void *context)
{
    worker->run = run;
    worker->context = context;
    worker->running = 0;
    KernelThread *started = EMBED_NULL;
    if (kernel_thread_started(&started, run, context, PLATFORM_THREAD_STACK_BYTES, 0) != 0)
    {
        return 0;
    }
    EMBED_STATIC_ASSERT(EMBED_SIZEOF(started) <= PLATFORM_WORKER_HANDLE_BYTES,
                        "a thread of the kernel layer fits the handle of a worker");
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
    KernelThread *started = EMBED_NULL;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &started, .src = worker->handle, .bytes = EMBED_SIZEOF(started));
    kernel_thread_joined(started);
    worker->running = 0;
}

void platform_thread_yield(void)
{
    (void)kernel_yield();
}

void platform_paused(unsigned long long milliseconds)
{
    if (milliseconds == 0ULL)
    {
        (void)kernel_yield();
        return;
    }
    // the seconds and the nanoseconds of the pause, each in the range of its field
    KernelTime pause;
    pause.tv_sec = (kernel_time)(milliseconds / 1000ULL);
    pause.tv_nsec = (long)((milliseconds % 1000ULL) * 1000000ULL);
    // the sleep of the kernel layer goes on past each signal with the rest of the pause
    (void)kernel_nanosleep(&pause);
}

void platform_stack_put(VerbaLinea *line)
{
    void *frames[PLATFORM_STACK_FRAMES];
    const unsigned int count = kernel_frames_read(frames, PLATFORM_STACK_FRAMES);
    // each frame is a return address in the image that holds it, from the frame of the caller
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        embed_u64 start = 0ULL;
        // Explicit casts read each frame and the start of its image as the addresses that they are
        const embed_address address = (embed_address)frames[at];
        const embed_address base =
            (kernel_module_path(frames[at], EMBED_NULL, 0u, &start) != 0u) ? (embed_address)start : 0u;
        mmgr_line_put(line, " +0x");
        mmgr_line_hex(line, (embed_u64)(address - base), 1u);
    }
}

unsigned int platform_processors(void)
{
    return kernel_processors();
}

// the processors past which the call reads no sibling of a core: the masks hold sixty-four processors
#define PLATFORM_CORE_PROCESSORS 64u

// the most hex digits of one word of a mask that the mask keeps
#define PLATFORM_CORE_WORD_DIGITS 16u

_Alignas(8) static const char s_platform_hex_digits[] = "0123456789abcdef";

unsigned int platform_processor_cores(unsigned long long *cores, unsigned int capacity)
{
    unsigned int count = 0u;
    for (unsigned int processor = 0u; (processor < PLATFORM_CORE_PROCESSORS) && (count < capacity); processor += 1u)
    {
        char path[128];
        {
            VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put(&buffer_line, "/sys/devices/system/cpu/cpu");
            mmgr_line_decimal(&buffer_line, processor, 1u);
            mmgr_line_put(&buffer_line, "/topology/thread_siblings");
            (void)mmgr_line_finish(&buffer_line);
        }
        PlatformFile *const siblings = platform_file_open(path, "r");
        if (siblings == EMBED_NULL)
        {
            continue;
        }
        char line[256];
        const int read = platform_file_text_read(line, EMBED_SIZEOF(line), siblings) != EMBED_NULL;
        platform_file_close(siblings);
        // the mask is hex words split by commas, the highest processors first. A shift drops those past sixty-four
        unsigned long long affinity = 0ULL;
        const char *walk = read ? line : "";
        while (walk[0] != '\0')
        {
            // a comma or the newline carries no part of the mask
            walk += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = walk, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                               .other = s_platform_hex_digits);
            const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = walk,
                                                 .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = s_platform_hex_digits);
            // the last sixteen digits of a word are all that the mask keeps
            const unsigned int kept =
                (digits < PLATFORM_CORE_WORD_DIGITS) ? (unsigned int)digits : PLATFORM_CORE_WORD_DIGITS;
            // the copy ends the digits, so that the conversion reads no byte after them
            char piece[PLATFORM_CORE_WORD_DIGITS + 1u];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece, .src = walk + (digits - kept), .bytes = kept);
            piece[kept] = '\0';
            const unsigned long long word = (kept != 0u) ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = piece,
                                                                      .end = EMBED_NULL, .base = 16u)
                                                         : 0ULL;
            affinity = ((4u * digits) >= 64u) ? word : ((affinity << (4u * digits)) | word);
            walk += digits;
        }
        int known = affinity == 0ULL;
        for (unsigned int at = 0u; !known && (at < count); at += 1u)
        {
            known = cores[at] == affinity;
        }
        if (!known)
        {
            cores[count] = affinity;
            count += 1u;
        }
    }
    return count;
}

int embed_word_wait(const EmbedWordWaitCfg *args)
{
    embed_atomic_word *const word = args->word;
    const embed_atomic_word_value old_value = args->old_value;
    const embed_word nanoseconds = args->nanoseconds;
    if (nanoseconds == 0u)
    {
        return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = word) != old_value;
    }
    platform_word_slept(word, old_value, nanoseconds);
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = word) != old_value;
}

void embed_word_wake(const EmbedWordWakeCfg *args)
{
    platform_word_woken(args->word);
}

embed_word embed_clock_ns(void)
{
    KernelTime clock_time;
    (void)kernel_clock_gettime(KERNEL_CLOCK_MONOTONIC, &clock_time);
    // the monotonic clock gives no negative field, and so both casts keep the value
    const embed_u64 clock_ns = ((embed_u64)clock_time.tv_sec * 1000000000ULL) + (embed_u64)clock_time.tv_nsec;
    // Explicit cast takes the nanoseconds modulo the word, as the contract of the clock says
    return (embed_word)clock_ns;
}

void platform_terminal_write(int errors, const char *text, unsigned long long length)
{
    unsigned long long put = 0ULL;
    while (put < length)
    {
        const kernel_ssize wrote = kernel_write(errors ? 2 : 1, text + put, (embed_word)(length - put));
        if (wrote <= 0)
        {
            return;
        }
        // a write that put bytes answers a positive count
        put += (unsigned long long)wrote;
    }
}

int platform_terminal_is(int errors)
{
    return (kernel_isatty(errors ? 2 : 1) != 0) ? 1 : 0;
}

int platform_environment_set(const char *name, const char *value)
{
    return kernel_setenv(name, value) == 0;
}

unsigned long long platform_locale(char *out, unsigned long long capacity)
{
    static const char *const s_names[3] = {"LC_ALL", "LC_MESSAGES", "LANG"};
    unsigned long long length = 0ULL;
    for (unsigned int at = 0u; (at < 3u) && (length == 0ULL); at += 1u)
    {
        length = platform_environment(s_names[at], out, capacity);
    }
    // the C and POSIX locales name no language
    if ((length == 0ULL) ||
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = out, .other = "C", .cap = (embed_word)capacity) ||
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = out, .other = "POSIX", .cap = (embed_word)capacity))
    {
        if (capacity != 0ULL)
        {
            out[0] = '\0';
        }
        return 0ULL;
    }
    // the tag ends before the encoding or the modifier, as in en_US.UTF-8 or de_DE@euro
    const embed_word kept =
        EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = out, .other = ".@", .cap = (embed_word)length);
    out[kept] = '\0';
    const char *const underscore = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = out, .cap = kept, .byte = '_');
    if (underscore != EMBED_NULL)
    {
        out[underscore - out] = '-';
    }
    return (unsigned long long)kept;
}

unsigned long long platform_environment(const char *name, char *out, unsigned long long capacity)
{
    const char *const value = kernel_getenv(name);
    if ((value == EMBED_NULL) || (capacity == 0ULL))
    {
        if (capacity != 0ULL)
        {
            out[0] = '\0';
        }
        return 0ULL;
    }
    const unsigned long long length =
        (unsigned long long)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = value, .cap = (embed_word)capacity);
    if (length >= capacity)
    {
        out[0] = '\0';
        return 0ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = value, .bytes = (embed_word)length + 1u);
    return length;
}

int platform_file_modified(const char *path, unsigned long long *microseconds)
{
    KernelFacts status;
    const int read = kernel_stat(path, &status) == 0;
    // the time of a file of this tree comes after 1970, and its seconds and nanoseconds are not negative
    *microseconds = read ? (((unsigned long long)status.st_mtim.tv_sec * 1000000ULL) +
                            ((unsigned long long)status.st_mtim.tv_nsec / 1000ULL))
                         : 0ULL;
    return read;
}

int platform_file_size(const char *path, unsigned long long *bytes)
{
    KernelFacts status;
    const int read = kernel_stat(path, &status) == 0;
    // a file size is never negative
    *bytes = read ? (unsigned long long)status.st_size : 0ULL;
    return read;
}

int platform_file_read(const char *path, void *out, unsigned long long capacity, unsigned long long *bytes)
{
    *bytes = 0ULL;
    const int file = kernel_open(path, KERNEL_O_RDONLY, 0u);
    if (file < 0)
    {
        return 0;
    }
    KernelFacts status;
    // a file size is never negative
    int ok = (kernel_fstat(file, &status) == 0) && ((unsigned long long)status.st_size <= capacity);
    // The read runs to the end of the file, since a file of /proc gives a size of 0 and holds its text all the same. A
    // byte past `capacity` leaves the file unread. Explicit cast reads the destination as its bytes
    char *const into = (char *)out;
    while (ok)
    {
        char past;
        char *const at = (*bytes < capacity) ? (into + *bytes) : &past;
        const embed_word wanted = (*bytes < capacity) ? (embed_word)(capacity - *bytes) : 1u;
        const kernel_ssize got = kernel_read(file, at, wanted);
        if (got == 0)
        {
            break;
        }
        ok = (got > 0) && (*bytes < capacity);
        // a read that took bytes answers a positive count
        *bytes += ok ? (unsigned long long)got : 0ULL;
    }
    (void)kernel_close(file);
    return ok;
}

int platform_file_read_at(const char *path, unsigned long long from, void *out, unsigned long long count,
                          unsigned long long *got)
{
    *got = 0ULL;
    const int file = kernel_open(path, KERNEL_O_RDONLY, 0u);
    if (file < 0)
    {
        return 0;
    }
    // Explicit cast reads the destination as its bytes
    unsigned char *const into = (unsigned char *)out;
    int read_state = 1;
    while (read_state && (*got < count))
    {
        // a read's count and its place are what the system's types represent
        const kernel_ssize read_now =
            kernel_pread(file, into + *got, (embed_word)(count - *got), (kernel_offset)(from + *got));
        read_state = read_now > 0;
        // a count read is not negative where reading goes on
        *got += read_state ? (unsigned long long)read_now : 0ULL;
    }
    (void)kernel_close(file);
    return 1;
}

int platform_file_read_uncached(const char *path, unsigned long long from, void *out, unsigned long long count,
                                unsigned long long *got)
{
    *got = 0ULL;
    // A file system with no direct read refuses the flag. The read then goes through the cache, and the advice gives
    // the file's pages back to the system
    int file = kernel_open(path, KERNEL_O_RDONLY | KERNEL_O_DIRECT, 0u);
    if (file < 0)
    {
        file = kernel_open(path, KERNEL_O_RDONLY, 0u);
        if (file >= 0)
        {
            (void)kernel_fadvise(file, 0, 0, KERNEL_FADV_DONTNEED);
        }
    }
    if (file < 0)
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
        // a read's count and its place are what the system's types represent
        const kernel_ssize read_now = kernel_pread(file, pages, (embed_word)block, (kernel_offset)at);
        read_state = (read_now >= 0);
        // a count read is not negative where reading goes on
        const unsigned long long read = read_state ? (unsigned long long)read_now : 0ULL;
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
    (void)kernel_close(file);
    return read_state;
}

long long platform_file_made(const char *path)
{
    return (long long)kernel_open(path, KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_TRUNC | KERNEL_O_CLOEXEC, 0640);
}

_Static_assert((PLATFORM_FILE_PIECE_BYTES != 0ULL) && (PLATFORM_FILE_PIECE_BYTES <= (1ULL << 30u)),
               "PLATFORM_FILE_PIECE_BYTES must be a write call's bytes, at max a gibibyte");

int platform_file_put(long long file, const unsigned char *bytes, unsigned long long size)
{
    unsigned long long done = 0ULL;
    while (done < size)
    {
        // a write is at max PLATFORM_FILE_PIECE_BYTES, at max a gibibyte, which an embed_word counts
        const unsigned long long piece =
            ((size - done) < PLATFORM_FILE_PIECE_BYTES) ? (size - done) : PLATFORM_FILE_PIECE_BYTES;
        const kernel_ssize wrote = kernel_write((int)file, bytes + done, (embed_word)piece);
        if ((wrote < 0) && (kernel_error_last() == KERNEL_EINTR))
        {
            continue;
        }
        if (wrote <= 0)
        {
            return 0;
        }
        done += (unsigned long long)wrote;
    }
    return 1;
}

int platform_file_durable(long long file)
{
    return kernel_fsync((int)file) == 0;
}

int platform_file_closed(long long file)
{
    const int flushed = platform_file_durable(file);
    return (kernel_close((int)file) == 0) && flushed;
}

// the folder `path` is in made sure of on the disk; a rename into it therefore is once the call returns
static void platform_folder_synced(const char *path)
{
    char folder[PLATFORM_PATH_BYTES];
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *const cut =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    if ((cut == EMBED_NULL) || (length >= EMBED_SIZEOF(folder)))
    {
        return;
    }
    // the cut is inside the path; its place is therefore not negative and below its length
    const embed_word folder_len = (cut == path) ? 1u : (embed_word)(cut - path);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder, .src = path, .bytes = folder_len);
    folder[folder_len] = '\0';
    const int opened = kernel_open(folder, KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    if (opened >= 0)
    {
        (void)kernel_fsync(opened);
        (void)kernel_close(opened);
    }
}

int platform_file_placed(const char *beside, const char *placed)
{
    if (platform_file_relocated(beside, placed) == PLATFORM_MOVE_DONE)
    {
        platform_folder_synced(placed);
        return 1;
    }
    kernel_unlink(beside);
    return 0;
}

// `count` bytes of `data` written to the file at `path`. Where `fresh` is 1, the call makes the file new in place of
// any file there. Where `fresh` is 0, it writes after the end of the file there. The return is 1 where every byte
// went
static int platform_path_put(const char *path, const void *data, unsigned long long count, int fresh)
{
    // a file made new is the reader's to read and write, and its group's to read
    const int file = kernel_open(
        path, (fresh != 0) ? (KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_TRUNC) : (KERNEL_O_WRONLY | KERNEL_O_APPEND),
        0640);
    if (file < 0)
    {
        return 0;
    }
    // Explicit cast reads the source as its bytes
    const int ok = platform_file_put((long long)file, (const unsigned char *)data, count);
    return (kernel_close(file) == 0) && ok;
}

int platform_file_written(const char *path, const void *data, unsigned long long count)
{
    return platform_path_put(path, data, count, 1);
}

const unsigned char *platform_file_mapped(const char *path, unsigned long long *size)
{
    static const unsigned char s_none[1] = {0u};
    const int file = kernel_open(path, KERNEL_O_RDONLY, 0u);
    KernelFacts st;
    if ((file < 0) || (kernel_fstat(file, &st) != 0))
    {
        if (file >= 0)
        {
            kernel_close(file);
        }
        return EMBED_NULL;
    }
    // a file's size is not negative
    *size = (unsigned long long)st.st_size;
    if (*size == 0ULL)
    {
        kernel_close(file);
        return s_none;
    }
    // a file mapped whole is in memory, whose bytes an embed_word counts
    const void *const view = kernel_mmap(EMBED_NULL, (embed_word)*size, KERNEL_PROT_READ, KERNEL_MAP_PRIVATE, file, 0);
    kernel_close(file);
    return (view == KERNEL_MAP_FAILED) ? EMBED_NULL : (const unsigned char *)view;
}

void platform_file_unmapped(const unsigned char *bytes, unsigned long long size)
{
    if ((bytes != EMBED_NULL) && (size != 0ULL))
    {
        // the map took the bytes whole, and an embed_word counts their size. The call munmap writes nothing through the
        // address that it takes, which passes through an integer to reach its parameter
        kernel_munmap((void *)(embed_address)bytes, (embed_word)size);
    }
}

int platform_file_written_at(const char *path, unsigned long long at, const void *data, unsigned long long count)
{
    const int file = kernel_open(path, KERNEL_O_WRONLY, 0u);
    if (file < 0)
    {
        return 0;
    }
    // Explicit cast reads the source as its bytes
    const char *const from = (const char *)data;
    unsigned long long put = 0ULL;
    int ok = 1;
    while (ok && (put < count))
    {
        // a write's count and its place are what the system's types represent
        const kernel_ssize wrote =
            kernel_pwrite(file, from + put, (embed_word)(count - put), (kernel_offset)(at + put));
        ok = wrote > 0;
        // a write that put bytes answers a positive count
        put += ok ? (unsigned long long)wrote : 0ULL;
    }
    ok = (kernel_close(file) == 0) && ok;
    return ok;
}

int platform_file_appended(const char *path, const void *data, unsigned long long count)
{
    return platform_path_put(path, data, count, 0);
}

unsigned long long platform_stream_opened(const char *path, int type)
{
    // the flags of fopen for r, w and a, each with a + for update. Then the mode that fopen gives a file it makes,
    // which the umask narrows
    const int update = type >= PLATFORM_STREAM_UPDATE;
    const int plain = update ? (type - PLATFORM_STREAM_UPDATE) : type;
    const int access = update ? KERNEL_O_RDWR : ((plain == 0) ? KERNEL_O_RDONLY : KERNEL_O_WRONLY);
    const int flags = (plain == 0) ? access
                                   : ((plain == 1) ? (access | KERNEL_O_CREAT | KERNEL_O_TRUNC)
                                                   : (access | KERNEL_O_CREAT | KERNEL_O_APPEND));
    const int file = kernel_open(path, flags, 0666);
    // Explicit cast carries the descriptor one up as the handle. A descriptor of 0 is a handle of 1
    return (file < 0) ? 0ULL : (unsigned long long)file + 1ULL;
}

unsigned long long platform_stream_put(unsigned long long handle, const void *bytes, unsigned long long count)
{
    // Explicit casts read the handle back as the descriptor and the source as its bytes
    const int file = (int)(handle - 1ULL);
    const char *const from = (const char *)bytes;
    unsigned long long put = 0ULL;
    while (put < count)
    {
        const kernel_ssize wrote = kernel_write(file, from + put, (embed_word)(count - put));
        if (wrote <= 0)
        {
            return put;
        }
        // a write that put bytes answers a positive count
        put += (unsigned long long)wrote;
    }
    return put;
}

unsigned long long platform_stream_input(void)
{
    // descriptor 0 one up, as platform_stream_opened carries a descriptor
    return 1ULL;
}

unsigned long long platform_stream_got(unsigned long long handle, void *out, unsigned long long capacity)
{
    // Explicit cast reads the handle back as the descriptor
    const kernel_ssize read_count = kernel_read((int)(handle - 1ULL), out, (embed_word)capacity);
    // a read that took bytes answers a positive count
    return (read_count > 0) ? (unsigned long long)read_count : 0ULL;
}

long long platform_stream_placed(unsigned long long handle, long long offset, int whence)
{
    const int from = (whence == 0) ? KERNEL_SEEK_SET : ((whence == 1) ? KERNEL_SEEK_CUR : KERNEL_SEEK_END);
    // Explicit casts read the handle back as the descriptor and carry the place in the system's width
    const kernel_offset placed = kernel_lseek((int)(handle - 1ULL), (kernel_offset)offset, from);
    return (placed < 0) ? -1LL : (long long)placed;
}

int platform_stream_shut(unsigned long long handle)
{
    // Explicit cast reads the handle back as the descriptor
    return kernel_close((int)(handle - 1ULL)) == 0;
}

int platform_file_relocated(const char *from, const char *to)
{
    if (kernel_rename(from, to) == 0)
    {
        return PLATFORM_MOVE_DONE;
    }
    return (kernel_error_last() == KERNEL_EXDEV) ? PLATFORM_MOVE_ACROSS : PLATFORM_MOVE_FAILED;
}

int platform_file_removed(const char *path)
{
    return kernel_unlink(path) == 0;
}

int platform_folder_removed(const char *path)
{
    return kernel_rmdir(path) == 0;
}

// the separators of a path on the POSIX systems, and the one that they write. They have no mark for the name of a
// drive, because they have no drives
static const char s_separators[] = "/";

const char *platform_separators(void)
{
    return s_separators;
}

static const char s_separator[] = "/";

const char *platform_separator(void)
{
    return s_separator;
}

static const char s_drive_mark = '\0';

char platform_drive_mark(void)
{
    return s_drive_mark;
}

static const char s_list_separator = ':';

char platform_list_separator(void)
{
    return s_list_separator;
}

int platform_folder_is(const char *path)
{
    KernelFacts status;
    return (kernel_stat(path, &status) == 0) && KERNEL_S_ISDIR(status.st_mode);
}

int platform_folder_made_as(const char *path, unsigned int mode)
{
    // Explicit cast carries the permission bits to the mode type of the system
    return (kernel_mkdir(path, (kernel_mode)mode) == 0) || platform_folder_is(path);
}

int platform_folder_listed(const char *path, PlatformFolderEntry each, void *context)
{
    // the entries of the folder and their read, which this call holds, as a list that each entry hears can list another
    KernelFolder held;
    KernelFolder *const folder = &held;
    if (kernel_folder_opened(path, folder) != 0)
    {
        return 0;
    }
    for (const KernelEntry *entry = kernel_folder_next(folder); entry != EMBED_NULL; entry = kernel_folder_next(folder))
    {
        const int dot = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = entry->d_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = ".", .ci = EMBED_FALSE) ||
                        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = entry->d_name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = "..", .ci = EMBED_FALSE);
        if (dot)
        {
            continue;
        }
        // The entry's type comes with the entry on Linux and macOS. A stat runs only where the type is unknown, or
        // where the entry is a link, which can name a folder
        int is_folder = entry->d_type == KERNEL_DT_DIR;
        if ((entry->d_type == KERNEL_DT_UNKNOWN) || (entry->d_type == KERNEL_DT_LNK))
        {
            char full[PLATFORM_PATH_BYTES];
            VerbaLinea line = mmgr_line_over(full, EMBED_SIZEOF(full));
            mmgr_line_put(&line, path);
            mmgr_line_ch(&line, '/');
            mmgr_line_put(&line, entry->d_name);
            (void)mmgr_line_finish(&line);
            KernelFacts status;
            is_folder = mmgr_line_ok(&line) && (kernel_stat(full, &status) == 0) && KERNEL_S_ISDIR(status.st_mode);
        }
        each(context, entry->d_name, is_folder);
    }
    kernel_folder_closed(folder);
    return 1;
}

unsigned long long platform_process_id(void)
{
    // a process id is a positive count
    return (unsigned long long)kernel_getpid();
}

unsigned long long platform_epoch_microseconds(void)
{
    KernelTime now;
    // Explicit casts carry the seconds and the nanoseconds of a time after 1970 to the unsigned count
    return ((kernel_clock_gettime(KERNEL_CLOCK_REALTIME, &now) == 0) && (now.tv_sec > 0))
               ? (((unsigned long long)now.tv_sec * 1000000ULL) + ((unsigned long long)now.tv_nsec / 1000ULL))
               : 0ULL;
}

PlatformSignalHandler platform_signal_handled(int number, PlatformSignalHandler handler)
{
    return kernel_signal(number, handler);
}

char **platform_arguments_read(int *count)
{
    // the entry of the program gives the words on this system
    *count = 0;
    return EMBED_NULL;
}

void platform_process_exited(int code)
{
#if defined(__linux__)
    // the end that exit gives runs the destructors of the image. kernel_exit alone is the end that _exit gives
    linux_destructors_ran();
#endif
    kernel_exit(code);
}

// A POSIX system loads no library into a process of the platform. The loader of a library is the C library's, and no
// program of the platform links it
void *platform_library_opened(const char *name)
{
    (void)name;
    return EMBED_NULL;
}

void *platform_library_symbol(void *library, const char *name)
{
    (void)library;
    (void)name;
    return EMBED_NULL;
}

void platform_library_closed(void *library)
{
    (void)library;
}

void platform_process_aborted(void)
{
    (void)kernel_kill(kernel_getpid(), KERNEL_SIGABRT);
    kernel_exit(134);
}

int platform_error_last(void)
{
    return kernel_error_last();
}

int platform_calendar_read(PlatformCalendar *calendar)
{
    KernelTime now = {0, 0L};
    unsigned int local[6];
    if ((kernel_clock_gettime(KERNEL_CLOCK_REALTIME, &now) != 0) || (kernel_local_time(now.tv_sec, local) != 0))
    {
        return 0;
    }
    *calendar = (PlatformCalendar){local[0], local[1], local[2], local[3], local[4], local[5]};
    return 1;
}

embed_word platform_module_path(char *path, embed_word room)
{
    // the address of this function names the image that holds it. Explicit cast reads the function as its address
    return (room == 0u)
               ? 0u
               : kernel_module_path((const void *)(embed_address)&platform_module_path, path, room, EMBED_NULL);
}

embed_word platform_program_path(char *path, embed_word room)
{
    return (room == 0u) ? 0u : kernel_program_path(path, room);
}

long platform_program_run(const char *const *arguments, const char *log)
{
    return platform_program_run_in(arguments, EMBED_NULL, log, EMBED_NULL, 0);
}

long platform_program_run_in(const char *const *arguments, const char *folder, const char *output, const char *errors,
                             int append)
{
    if (!platform_programs_open())
    {
        return -1L;
    }
    const int flags =
        KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_CLOEXEC | ((append != 0) ? KERNEL_O_APPEND : KERNEL_O_TRUNC);
    // The files open before the move to the folder, and so their paths count from the folder of this process. A
    // pipe that closes as the program starts tells the parent of an exec that failed, through the error that the child
    // writes to it
    const int output_file = kernel_open(output, flags, 0644u);
    const int errors_file = (errors != EMBED_NULL) ? kernel_open(errors, flags, 0644u) : output_file;
    int exec_failure_pipe[2] = {-1, -1};
    if ((output_file < 0) || (errors_file < 0) || (kernel_pipe2(exec_failure_pipe, KERNEL_O_CLOEXEC) != 0))
    {
        if (output_file >= 0)
        {
            (void)kernel_close(output_file);
        }
        if ((errors_file >= 0) && (errors_file != output_file))
        {
            (void)kernel_close(errors_file);
        }
        return -1L;
    }
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        // the child: its output and its errors to the files, its folder, then the program in its place
        int failed = ((kernel_dup2(output_file, KERNEL_STDOUT) < 0) || (kernel_dup2(errors_file, KERNEL_STDERR) < 0) ||
                      ((folder != EMBED_NULL) && (kernel_chdir(folder) != 0)))
                         ? kernel_error_last()
                         : 0;
        if (failed == 0)
        {
            // the exec takes the arguments as plain pointers, and it reads them alone
            (void)kernel_execvp(arguments[0], (char *const *)(embed_address)arguments);
            failed = kernel_error_last();
        }
        (void)kernel_write(exec_failure_pipe[1], &failed, EMBED_SIZEOF(failed));
        kernel_exit(127);
    }
    (void)kernel_close(exec_failure_pipe[1]);
    (void)kernel_close(output_file);
    if (errors_file != output_file)
    {
        (void)kernel_close(errors_file);
    }
    // the pipe ends empty where the exec took the child, and holds the error where it failed
    int failed = 0;
    const kernel_ssize heard = (child > 0) ? kernel_read(exec_failure_pipe[0], &failed, EMBED_SIZEOF(failed)) : 0;
    (void)kernel_close(exec_failure_pipe[0]);
    if (child < 0)
    {
        return -1L;
    }
    if (heard > 0)
    {
        int ended = 0;
        (void)kernel_waitpid(child, &ended, 0);
        return -1L;
    }
    int status = 1;
    if (kernel_waitpid(child, &status, 0) != child)
    {
        return -1L;
    }
    return KERNEL_WIFEXITED(status) ? (long)KERNEL_WEXITSTATUS(status) : -1L;
}

#endif
