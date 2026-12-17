// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_qry_run.c: the run on POSIX. The shared memory is a named object, and the system gives its pages as the run
// touches them. The .qry is a file descriptor, the one clock is the monotonic clock, and the pause is a sleep
#include "../../file_defs/qry/writer/qry_writer_internal.h"
#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)
#include "posix_kernel.h"

// the object's name, `/qry-` and the hash of the .qry's path in hex
static void qry_shared_named(const char *path, char *name)
{
    static const char s_prefix[] = "/qry-";
    static const char s_digits[] = "0123456789abcdef";
    unsigned long long hash = 0xcbf29ce484222325ULL;
    for (const char *at = path; *at != '\0'; at += 1)
    {
        hash = (hash ^ (unsigned char)*at) * 0x100000001b3ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = s_prefix, .bytes = sizeof(s_prefix) - 1u);
    for (unsigned int digit = 0u; digit < 16u; digit += 1u)
    {
        name[sizeof(s_prefix) - 1u + digit] = s_digits[(hash >> (60u - (4u * digit))) & 0xfULL];
    }
    name[sizeof(s_prefix) - 1u + 16u] = '\0';
}

static char s_name[32];
static unsigned long long s_bytes;

QryShared *qry_writer_shared_made(const char *path, unsigned long long bytes)
{
    qry_shared_named(path, s_name);
    const int memory = kernel_shm_open(s_name, KERNEL_O_CREAT | KERNEL_O_EXCL | KERNEL_O_RDWR, 0600);
    // the code sizes the region whole, and its bytes are what the system allocates
    if ((memory < 0) || (kernel_ftruncate(memory, (kernel_offset)bytes) != 0))
    {
        return NULL;
    }
    void *const view =
        kernel_mmap(NULL, (size_t)bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE, KERNEL_MAP_SHARED, memory, 0);
    kernel_close(memory);
    s_bytes = bytes;
    return (view == KERNEL_MAP_FAILED) ? NULL : (QryShared *)view;
}

void qry_writer_shared_released(QryShared *shared)
{
    kernel_munmap(shared, (size_t)s_bytes);
    kernel_shm_unlink(s_name);
}

long long qry_writer_file_made(const char *path)
{
    return (long long)kernel_open(path, KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_TRUNC | KERNEL_O_CLOEXEC, 0640);
}

int qry_writer_file_put(long long file, const unsigned char *bytes, unsigned long long size)
{
    unsigned long long done = 0ULL;
    while (done < size)
    {
        // a write is at max QRY_WRITER_PIECE_BYTES, at max a gibibyte, which a size_t counts
        const unsigned long long piece =
            ((size - done) < QRY_WRITER_PIECE_BYTES) ? (size - done) : QRY_WRITER_PIECE_BYTES;
        const kernel_ssize wrote = kernel_write((int)file, bytes + done, (size_t)piece);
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

int qry_writer_file_durable(long long file)
{
    return kernel_fsync((int)file) == 0;
}

int qry_writer_file_closed(long long file)
{
    const int flushed = qry_writer_file_durable(file);
    return (kernel_close((int)file) == 0) && flushed;
}

// the folder `path` is in made sure of on the disk; a rename into it therefore is once the call returns
static void qry_writer_folder_synced(const char *path)
{
    char folder[QRY_WRITER_TOP_MAX_LEN + QRY_NAME_MAX_LEN + 2u];
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    const char *const cut =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    if ((cut == NULL) || (length >= sizeof(folder)))
    {
        return;
    }
    // the cut is inside the path; its place is therefore not negative and below its length
    const size_t folder_len = (cut == path) ? 1u : (size_t)(cut - path);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder, .src = path, .bytes = folder_len);
    folder[folder_len] = '\0';
    const int opened = kernel_open(folder, KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
    if (opened >= 0)
    {
        (void)kernel_fsync(opened);
        (void)kernel_close(opened);
    }
}

int qry_writer_file_placed(const char *beside, const char *placed)
{
    if (platform_file_relocated(beside, placed) == PLATFORM_MOVE_DONE)
    {
        qry_writer_folder_synced(placed);
        return 1;
    }
    kernel_unlink(beside);
    return 0;
}

// A raise of a process takes a privilege that the writer does not ask for. The writer keeps the level that it started
// at
void qry_writer_raised(void)
{
    // the code raises nothing. The writer runs at the level that it started at
}

// the sleep of the kernel layer ends at its time, and the writer sleeps 1 ms between its turns
void qry_writer_paused(void)
{
    platform_paused(1ULL);
}

// A process no signal reaches ended. One the writer may not signal, or one ended and not yet waited on by its
// parent, runs as far as the writer can tell
int qry_writer_process_ended(unsigned long long process)
{
    // a member's process number is a kernel_pid it stored widened
    return (kernel_kill((kernel_pid)process, 0) != 0) && (kernel_error_last() == KERNEL_ESRCH);
}

QryShared *qry_member_shared(const char *path)
{
    char name[32];
    qry_shared_named(path, name);
    const int memory = kernel_shm_open(name, KERNEL_O_RDWR, 0600);
    if (memory < 0)
    {
        return NULL;
    }
    // the writer sizes the object after it names it. One not yet sized, or whose whole the writer has not written yet,
    // is no run yet
    KernelFacts st;
    if ((kernel_fstat(memory, &st) != 0) || ((unsigned long long)st.st_size < sizeof(QryShared)))
    {
        kernel_close(memory);
        return NULL;
    }
    // the region's bytes a size_t counts
    void *const view =
        kernel_mmap(NULL, (size_t)st.st_size, KERNEL_PROT_READ | KERNEL_PROT_WRITE, KERNEL_MAP_SHARED, memory, 0);
    kernel_close(memory);
    if (view == KERNEL_MAP_FAILED)
    {
        return NULL;
    }
    QryShared *const shared = (QryShared *)view;
    if (EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &shared->whole) != (unsigned long long)st.st_size)
    {
        kernel_munmap(view, (size_t)st.st_size);
        return NULL;
    }
    return shared;
}

int qry_writer_stream_put(const char *qry, const char *name, unsigned int name_length, const unsigned char *bytes,
                          unsigned long long size)
{
    // POSIX gives a file no named streams. The stream is a file beside the .qry, and its name is `<qry>:<name>`, the
    // path of the stream on Windows. A colon is a legal byte of a POSIX file name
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
    const long long file = qry_writer_file_made(path);
    if (file < 0LL)
    {
        return 0;
    }
    int whole = qry_writer_file_put(file, bytes, size);
    whole = qry_writer_file_closed(file) && whole;
    // A stream that did not take all its bytes goes. The error of the system stays for platform_error_last
    if (!whole)
    {
        const int error = kernel_error_last();
        (void)kernel_unlink(path);
        kernel_error_set(error);
    }
    return whole;
}

void qry_member_unshared(QryShared *run)
{
    // the region's bytes, which its head records, a size_t counts
    kernel_munmap(run, (size_t)EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, &run->whole));
}

unsigned long long qry_writer_input_read(unsigned char *bytes, unsigned long long room)
{
    unsigned long long size = 0ULL;
    for (;;)
    {
        // the rest of the room, which a size_t counts as it is in memory
        const kernel_ssize got = kernel_read(0, bytes + size, (size_t)(room - size));
        if (got < 0)
        {
            return QRY_MEMBER_UNREAD;
        }
        if (got == 0)
        {
            return size;
        }
        size += (unsigned long long)got;
        if (size == room)
        {
            return QRY_MEMBER_UNREAD;
        }
    }
}

const unsigned char *qry_member_file_mapped(const char *path, unsigned long long *size)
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
        return NULL;
    }
    // a file's size is not negative
    *size = (unsigned long long)st.st_size;
    if (*size == 0ULL)
    {
        kernel_close(file);
        return s_none;
    }
    // a file mapped whole is in memory, whose bytes a size_t counts
    const void *const view = kernel_mmap(NULL, (size_t)*size, KERNEL_PROT_READ, KERNEL_MAP_PRIVATE, file, 0);
    kernel_close(file);
    return (view == KERNEL_MAP_FAILED) ? NULL : (const unsigned char *)view;
}

void qry_member_file_unmapped(const unsigned char *bytes, unsigned long long size)
{
    if ((bytes != NULL) && (size != 0ULL))
    {
        // the map took the bytes whole, and a size_t counts their size. The call munmap writes nothing through the
        // address that it takes, which passes through an integer to reach its parameter
        kernel_munmap((void *)(uintptr_t)bytes, (size_t)size);
    }
}

int qry_member_program(char *path, size_t room)
{
    const kernel_ssize length = kernel_readlink("/proc/self/exe", path, room);
    if ((length <= 0) || ((size_t)length >= room))
    {
        return 0;
    }
    // a length that readlink gives is the count that it read, below the room that it got
    path[(size_t)length] = '\0';
    return 1;
}
#endif
