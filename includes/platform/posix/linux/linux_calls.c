// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_calls.c: the calls of posix_kernel.h on Linux, each through the instruction of the system call. A call that
// fails keeps the number of its error for kernel_error_last, in the storage of its thread
#if defined(__linux__)

#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "linux_kernel.h"
#include "linux_runtime.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// 1 where the build runs under the memory sanitizer, else 0
#if defined(__has_feature)
#if __has_feature(memory_sanitizer)
#define LINUX_MEMORY_SANITIZED 1
#endif
#endif
#ifndef LINUX_MEMORY_SANITIZED
#define LINUX_MEMORY_SANITIZED 0
#endif
#if LINUX_MEMORY_SANITIZED
#include <sanitizer/msan_interface.h>
#endif
// 1 where the build runs under the thread sanitizer, else 0
#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define LINUX_THREAD_SANITIZED 1
#endif
#endif
#ifndef LINUX_THREAD_SANITIZED
#define LINUX_THREAD_SANITIZED 0
#endif
#if LINUX_THREAD_SANITIZED
#include <sanitizer/tsan_interface.h>

// The one mark that each write to a descriptor releases and each read from a descriptor takes. The thread sanitizer's
// own model of a socket does the same
static char s_passage;
#endif

// the number of the error of the last call of this thread that failed
static _Thread_local int t_error;

int kernel_error_last(void)
{
    return t_error;
}

void kernel_error_set(int number)
{
    t_error = number;
}

long linux_answered(long answer)
{
    if (linux_failed(answer))
    {
        // Explicit cast takes the number of the error, from 1 to 4095, as an int
        t_error = (int)-answer;
        return -1L;
    }
    return answer;
}

int linux_answered_int(long answer)
{
    // Explicit cast narrows an answer of -1 or of a descriptor or a code that the kernel bounds below 2^31
    return (int)linux_answered(answer);
}

void linux_written(long answer, const void *at, embed_word bytes)
{
#if LINUX_MEMORY_SANITIZED
    if (!linux_failed(answer) && (at != EMBED_NULL))
    {
        __msan_unpoison(at, bytes);
    }
#else
    (void)answer;
    (void)at;
    (void)bytes;
#endif
}

void linux_passed(void)
{
#if LINUX_THREAD_SANITIZED
    __tsan_release(&s_passage);
#endif
}

void linux_taken(long answer)
{
#if LINUX_THREAD_SANITIZED
    if (!linux_failed(answer))
    {
        __tsan_acquire(&s_passage);
    }
#else
    (void)answer;
#endif
}

// ---- descriptors and their files ----

int kernel_openat(int folder, const char *path, int flags, kernel_mode mode)
{
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered_int(linux_call4(LINUX_CALL_OPENAT, (long)folder, (long)path, (long)flags, (long)mode));
}

int kernel_open(const char *path, int flags, kernel_mode mode)
{
    return kernel_openat(KERNEL_AT_FDCWD, path, flags, mode);
}

int kernel_close(int descriptor)
{
    return linux_answered_int(linux_call1(LINUX_CALL_CLOSE, (long)descriptor));
}

kernel_ssize kernel_read(int descriptor, void *bytes, embed_word count)
{
    // Explicit casts carry the words of the call as the words of the instruction
    const long answer = linux_call3(LINUX_CALL_READ, (long)descriptor, (long)bytes, (long)count);
    // Explicit cast takes the count of the bytes read, which linux_written reads only where the answer is no error
    linux_written(answer, bytes, (embed_word)answer);
    linux_taken(answer);
    return linux_answered(answer);
}

kernel_ssize kernel_write(int descriptor, const void *bytes, embed_word count)
{
    linux_passed();
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered(linux_call3(LINUX_CALL_WRITE, (long)descriptor, (long)bytes, (long)count));
}

kernel_ssize kernel_pread(int descriptor, void *bytes, embed_word count, kernel_offset at)
{
    // Explicit casts carry the words of the call as the words of the instruction
    const long answer = linux_call4(LINUX_CALL_PREAD64, (long)descriptor, (long)bytes, (long)count, (long)at);
    // Explicit cast takes the count of the bytes read, which linux_written reads only where the answer is no error
    linux_written(answer, bytes, (embed_word)answer);
    linux_taken(answer);
    return linux_answered(answer);
}

kernel_ssize kernel_pwrite(int descriptor, const void *bytes, embed_word count, kernel_offset at)
{
    linux_passed();
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered(linux_call4(LINUX_CALL_PWRITE64, (long)descriptor, (long)bytes, (long)count, (long)at));
}

kernel_offset kernel_lseek(int descriptor, kernel_offset offset, int whence)
{
    return (kernel_offset)linux_answered(linux_call3(LINUX_CALL_LSEEK, (long)descriptor, (long)offset, (long)whence));
}

int kernel_fcntl(int descriptor, int command, long argument)
{
    return linux_answered_int(linux_call3(LINUX_CALL_FCNTL, (long)descriptor, (long)command, argument));
}

int kernel_ioctl(int descriptor, unsigned long request, void *argument)
{
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered_int(linux_call3(LINUX_CALL_IOCTL, (long)descriptor, (long)request, (long)argument));
}

int kernel_dup(int descriptor)
{
    return kernel_fcntl(descriptor, KERNEL_F_DUPFD, 0L);
}

int kernel_dup2(int descriptor, int target)
{
    // a descriptor given to itself is there where it is open, as dup2 answers for it
    if (descriptor == target)
    {
        return (kernel_fcntl(descriptor, KERNEL_F_GETFD, 0L) < 0) ? -1 : target;
    }
    return linux_answered_int(linux_call3(LINUX_CALL_DUP3, (long)descriptor, (long)target, 0L));
}

int kernel_pipe2(int ends[2], int flags)
{
    // Explicit cast carries the address of the two ends as a word of the instruction
    const long answer = linux_call2(LINUX_CALL_PIPE2, (long)ends, (long)flags);
    linux_written(answer, ends, 2u * EMBED_SIZEOF(ends[0]));
    return linux_answered_int(answer);
}

int kernel_ftruncate(int descriptor, kernel_offset length)
{
    return linux_answered_int(linux_call2(LINUX_CALL_FTRUNCATE, (long)descriptor, (long)length));
}

int kernel_flock(int descriptor, int operation)
{
    return linux_answered_int(linux_call2(LINUX_CALL_FLOCK, (long)descriptor, (long)operation));
}

int kernel_fadvise(int descriptor, kernel_offset at, kernel_offset length, int advice)
{
    // Explicit casts carry the words of the call as the words of the instruction
    return linux_answered_int(
        linux_call4(LINUX_CALL_FADVISE64, (long)descriptor, (long)at, (long)length, (long)advice));
}

// the facts of a file as statx lays them, for the fields that the platform reads
typedef struct
{
    embed_u32 filled;
    embed_u32 block_bytes;
    embed_u64 attributes;
    embed_u32 links;
    embed_u32 user;
    embed_u32 group;
    embed_u16 mode;
    embed_u16 spare;
    embed_u64 node;
    embed_u64 size;
    embed_u64 blocks;
    embed_u64 attributes_mask;
    embed_i64 accessed_seconds;
    embed_u32 accessed_nanoseconds;
    embed_i32 accessed_spare;
    embed_i64 born_seconds;
    embed_u32 born_nanoseconds;
    embed_i32 born_spare;
    embed_i64 changed_seconds;
    embed_u32 changed_nanoseconds;
    embed_i32 changed_spare;
    embed_i64 modified_seconds;
    embed_u32 modified_nanoseconds;
    embed_i32 modified_spare;
    embed_u32 rdev_major;
    embed_u32 rdev_minor;
    embed_u32 dev_major;
    embed_u32 dev_minor;
    embed_u64 rest[14];
} LinuxFacts;
EMBED_STATIC_ASSERT(EMBED_SIZEOF(LinuxFacts) == 256u, "LinuxFacts must be the 256 bytes of struct statx");

// the facts of the file at `path` in `folder`, with `flags` of statx, into `facts`: 0, or -1
static int linux_facts_read(int folder, const char *path, int flags, KernelFacts *facts)
{
    LinuxFacts read;
    // the mask of the basic facts of statx
    const long answer = linux_call5(LINUX_CALL_STATX, (long)folder, (long)path, (long)flags, 0x7FFL, (long)&read);
    linux_written(answer, &read, EMBED_SIZEOF(read));
    if (linux_answered(answer) < 0L)
    {
        return -1;
    }
    facts->st_mode = read.mode;
    facts->st_uid = read.user;
    facts->st_size = (embed_i64)read.size;
    facts->st_dev = ((embed_u64)read.dev_major << 32u) | read.dev_minor;
    facts->st_ino = read.node;
    facts->st_atim.tv_sec = read.accessed_seconds;
    facts->st_atim.tv_nsec = (long)read.accessed_nanoseconds;
    facts->st_mtim.tv_sec = read.modified_seconds;
    facts->st_mtim.tv_nsec = (long)read.modified_nanoseconds;
    return 0;
}

int kernel_fstat(int descriptor, KernelFacts *facts)
{
    return linux_facts_read(descriptor, "", KERNEL_AT_EMPTY_PATH, facts);
}

int kernel_stat(const char *path, KernelFacts *facts)
{
    return linux_facts_read(KERNEL_AT_FDCWD, path, 0, facts);
}

int kernel_lstat(const char *path, KernelFacts *facts)
{
    return linux_facts_read(KERNEL_AT_FDCWD, path, KERNEL_AT_SYMLINK_NOFOLLOW, facts);
}

// the request of the attributes of a terminal, which a descriptor of no terminal refuses
#define LINUX_TCGETS 0x5401UL

int kernel_isatty(int descriptor)
{
    unsigned char attributes[64];
    return kernel_ioctl(descriptor, LINUX_TCGETS, attributes) == 0;
}

// ---- paths ----

int kernel_mkdir(const char *path, kernel_mode mode)
{
    return linux_answered_int(linux_call3(LINUX_CALL_MKDIRAT, (long)KERNEL_AT_FDCWD, (long)path, (long)mode));
}

int kernel_unlink(const char *path)
{
    return linux_answered_int(linux_call3(LINUX_CALL_UNLINKAT, (long)KERNEL_AT_FDCWD, (long)path, 0L));
}

int kernel_fsync(int descriptor)
{
    return linux_answered_int(linux_call1(LINUX_CALL_FSYNC, (long)descriptor));
}

// The path of the file of /dev/shm that holds the shared memory `name`, into `path` of KERNEL_PATH_BYTES. 1, or 0 with
// the error. A name is a slash, then 1 to 255 characters with no slash, and not . or .. (shm_open(3)). Any other name
// is EINVAL: a slash after the first, or a dot name, would make a path outside /dev/shm
#define LINUX_SHARED_NAME_MAX 255u
static int linux_shared_path(const char *name, char *path)
{
    const char *const rest = &name[1];
    const embed_word length =
        (name[0] == '/') ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = rest, .cap = LINUX_SHARED_NAME_MAX + 1u) : 0u;
    if (length > LINUX_SHARED_NAME_MAX)
    {
        kernel_error_set(KERNEL_ENAMETOOLONG);
        return 0;
    }
    // the length comes first: with no slash first, or an empty name, the call reads no byte of `rest`
    if ((length == 0u) || EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = rest, .other = ".", .cap = 2u) ||
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = rest, .other = "..", .cap = 3u) ||
        (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = rest, .other = "/", .cap = length) != length))
    {
        kernel_error_set(KERNEL_EINVAL);
        return 0;
    }
    VerbaLinea path_line = mmgr_line_over(path, KERNEL_PATH_BYTES);
    mmgr_line_put(&path_line, "/dev/shm");
    mmgr_line_put(&path_line, name);
    if (mmgr_line_finish(&path_line) == 0u)
    {
        kernel_error_set(KERNEL_ENAMETOOLONG);
        return 0;
    }
    return 1;
}

int kernel_shm_open(const char *name, int flags, kernel_mode mode)
{
    char path[KERNEL_PATH_BYTES];
    if (!linux_shared_path(name, path))
    {
        return -1;
    }
    return kernel_open(path, flags | KERNEL_O_NOFOLLOW | KERNEL_O_CLOEXEC, mode);
}

int kernel_shm_unlink(const char *name)
{
    char path[KERNEL_PATH_BYTES];
    if (!linux_shared_path(name, path))
    {
        return -1;
    }
    return kernel_unlink(path);
}

int kernel_rmdir(const char *path)
{
    return linux_answered_int(
        linux_call3(LINUX_CALL_UNLINKAT, (long)KERNEL_AT_FDCWD, (long)path, (long)KERNEL_AT_REMOVEDIR));
}

int kernel_rename(const char *from, const char *to)
{
    return linux_answered_int(
        linux_call5(LINUX_CALL_RENAMEAT2, (long)KERNEL_AT_FDCWD, (long)from, (long)KERNEL_AT_FDCWD, (long)to, 0L));
}

int kernel_link(const char *from, const char *to)
{
    return linux_answered_int(
        linux_call5(LINUX_CALL_LINKAT, (long)KERNEL_AT_FDCWD, (long)from, (long)KERNEL_AT_FDCWD, (long)to, 0L));
}

int kernel_symlink(const char *target, const char *path)
{
    return linux_answered_int(linux_call3(LINUX_CALL_SYMLINKAT, (long)target, (long)KERNEL_AT_FDCWD, (long)path));
}

kernel_ssize kernel_readlink(const char *path, char *bytes, embed_word capacity)
{
    const long answer =
        linux_call4(LINUX_CALL_READLINKAT, (long)KERNEL_AT_FDCWD, (long)path, (long)bytes, (long)capacity);
    // Explicit cast takes the count of the bytes read, which linux_written reads only where the answer is no error
    linux_written(answer, bytes, (embed_word)answer);
    return linux_answered(answer);
}

int kernel_chmod(const char *path, kernel_mode mode)
{
    return linux_answered_int(linux_call4(LINUX_CALL_FCHMODAT, (long)KERNEL_AT_FDCWD, (long)path, (long)mode, 0L));
}

int kernel_utimensat(int folder, const char *path, const KernelTime times[2], int flags)
{
    return linux_answered_int(linux_call4(LINUX_CALL_UTIMENSAT, (long)folder, (long)path, (long)times, (long)flags));
}

char *kernel_getcwd(char *bytes, embed_word capacity)
{
    const long answer = linux_call2(LINUX_CALL_GETCWD, (long)bytes, (long)capacity);
    // Explicit cast takes the length of the path with its terminator, which linux_written reads only where the answer
    // is no error
    linux_written(answer, bytes, (embed_word)answer);
    return (linux_answered(answer) < 0L) ? EMBED_NULL : bytes;
}

int kernel_chdir(const char *path)
{
    return linux_answered_int(linux_call1(LINUX_CALL_CHDIR, (long)path));
}

// ---- folders ----

int kernel_folder_opened(const char *path, KernelFolder *folder)
{
    folder->descriptor = kernel_open(path, KERNEL_O_RDONLY | KERNEL_O_DIRECTORY | KERNEL_O_CLOEXEC, 0u);
    folder->at = 0u;
    folder->held = 0u;
    return (folder->descriptor < 0) ? -1 : 0;
}

// the head of one entry of getdents64, its name after it
typedef struct
{
    embed_u64 node;
    embed_i64 next;
    embed_u16 length;
    unsigned char kind;
} LinuxEntryHead;

const KernelEntry *kernel_folder_next(KernelFolder *folder)
{
    if (folder->at >= folder->held)
    {
        const long answer = linux_call3(LINUX_CALL_GETDENTS64, (long)folder->descriptor, (long)folder->bytes,
                                        (long)EMBED_SIZEOF(folder->bytes));
        // Explicit cast takes the count of the bytes read, which linux_written reads only where the answer is no error
        linux_written(answer, folder->bytes, (embed_word)answer);
        const long read = linux_answered(answer);
        if (read <= 0L)
        {
            return EMBED_NULL;
        }
        folder->at = 0u;
        // Explicit cast takes the count of the bytes read, which the size of the bytes bounds
        folder->held = (embed_word)read;
    }
    // The call copies the head out of the bytes, which hold no type and keep no alignment of their own. Every entry
    // is at least as long as the head, with its name and the name's terminator
    LinuxEntryHead head;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &head, .src = folder->bytes + folder->at, .bytes = EMBED_SIZEOF(head));
    const char *const name = (const char *)(folder->bytes + folder->at + 19u);
    folder->entry.d_type = head.kind;
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = EMBED_SIZEOF(folder->entry.d_name) - 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = folder->entry.d_name, .src = name, .bytes = length);
    folder->entry.d_name[length] = '\0';
    folder->at += head.length;
    return &folder->entry;
}

void kernel_folder_closed(KernelFolder *folder)
{
    if (folder->descriptor >= 0)
    {
        (void)kernel_close(folder->descriptor);
    }
    folder->descriptor = -1;
}

// ---- memory ----

void *kernel_mmap(void *address, embed_word bytes, int protection, int flags, int descriptor, kernel_offset offset)
{
    const long answer = linux_call6(LINUX_CALL_MMAP, (long)address, (long)bytes, (long)protection, (long)flags,
                                    (long)descriptor, (long)offset);
    // Explicit cast takes the answer of the map as the address of the pages
    return (linux_answered(answer) == -1L) ? KERNEL_MAP_FAILED : (void *)answer;
}

int kernel_munmap(void *address, embed_word bytes)
{
    return linux_answered_int(linux_call2(LINUX_CALL_MUNMAP, (long)address, (long)bytes));
}

int kernel_mprotect(void *address, embed_word bytes, int protection)
{
    return linux_answered_int(linux_call3(LINUX_CALL_MPROTECT, (long)address, (long)bytes, (long)protection));
}

int kernel_madvise(void *address, embed_word bytes, int advice)
{
    return linux_answered_int(linux_call3(LINUX_CALL_MADVISE, (long)address, (long)bytes, (long)advice));
}

int kernel_memfd_create(const char *name, unsigned int flags)
{
    return linux_answered_int(linux_call2(LINUX_CALL_MEMFD_CREATE, (long)name, (long)flags));
}

// ---- time ----

int kernel_clock_gettime(int clock, KernelTime *now)
{
    const long answer = linux_call2(LINUX_CALL_CLOCK_GETTIME, (long)clock, (long)now);
    linux_written(answer, now, EMBED_SIZEOF(*now));
    return linux_answered_int(answer);
}

int kernel_nanosleep(const KernelTime *span)
{
    // A span of the monotonic clock, which no change of the calendar moves. A signal that breaks it leaves the time
    // still to go, and the wait goes on for that time
    KernelTime left = *span;
    long answer = -KERNEL_EINTR;
    while (answer == -KERNEL_EINTR)
    {
        const KernelTime asked = left;
        answer = linux_call4(LINUX_CALL_CLOCK_NANOSLEEP, (long)KERNEL_CLOCK_MONOTONIC, 0L, (long)&asked, (long)&left);
    }
    return linux_answered_int(answer);
}

#endif
