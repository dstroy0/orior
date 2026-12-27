// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_gcc_gcov.c: the runtime of gcov's counters for a coverage build of Linux that GCC compiles, with no C library.
// It is the counterpart of linux_gcov.c, which holds the runtime of clang's counters.
//
// GCC's manual gives the way for a program with no C library. Each object compiles with
// -fprofile-info-section=gcov_info. GCC then gives the object no constructor and no destructor of its counters. The
// object puts a pointer to its gcov information in the section gcov_info.
//
// The name of that section is a C identifier. GNU ld thus gives the bounds __start_gcov_info and __stop_gcov_info
// itself, and keeps the section under --gc-sections. At the end that exit gives, the destructor of this file streams
// the information of each object. The call is __gcov_info_to_gcda of libgcov. Then the merge-stream of gcov-tool adds
// each stream to the .gcda of its objects.
//
// Each process writes its own stream into the folder that ORIOR_GCOV_STREAMS names. Two streams in one file do not
// add: merge-stream takes the second record of an object in place of the first. The file of a process is thus new. A
// name that another process already holds takes the next number.
//
// The object of libgcov for a program with no C library is _gcov_info_to_gcda.o. It reaches four names. MMgr's string
// shim defines strlen, which each program of Linux links (platform.sh), and this file defines the rest. A second
// strlen beside the shim's would stop the link.
//
// The information of each object names __gcov_merge_add for its counters of the arcs. The path of
// _gcov_info_to_gcda.o tests that name for null and never calls it, as merge-stream does the merge. The definition here
// keeps the linker from libgcov's _gcov_merge_add.o. That object reaches the file driver of libgcov, and the C library
// through it.
//
// The call __gcov_filename_to_gcfn calls strlen. The calls mmap and abort sit on the path of the top-N counters alone,
// which --coverage does not emit.
//
// Only a coverage build of Linux under GCC links this file (platform.sh), and its functions carry no counters
#if defined(__linux__) && defined(__GNUC__) && !defined(__clang__)

#include <gcov.h>

#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"

// the bounds of the pointers to the gcov information of each object, which the linker gives
extern const struct gcov_info *const __start_gcov_info[];
extern const struct gcov_info *const __stop_gcov_info[];

// The bytes that __gcov_info_to_gcda may ask for. It asks only for the top-N counters, which --coverage does not emit
#define LINUX_GCC_GCOV_HEAP_BYTES 65536u
// the numbers after the pid that a stream's name tries before the writeout gives up
#define LINUX_GCC_GCOV_NAME_TRIES 1000u
// the bytes of a stream's file name past its folder: "/", a pid, "-", a number and ".gcfn"
#define LINUX_GCC_GCOV_NAME_BYTES 48u

// The state of the runtime: the stream that the writeout writes, and the room that the allocate call hands out. One
// thread writes the stream, the one that runs the destructors
typedef struct
{
    char path[KERNEL_PATH_BYTES];
    int descriptor;
    int failed;
    embed_word heap_used;
    _Alignas(16) unsigned char heap[LINUX_GCC_GCOV_HEAP_BYTES];
} LinuxGccGcovCtx;

static LinuxGccGcovCtx s_gcc_gcov = {.descriptor = -1};

#define LINUX_GCC_GCOV_UNCOUNTED __attribute__((no_profile_instrument_function))

// `text` and then the stream's path written to the error stream, then a line end
LINUX_GCC_GCOV_UNCOUNTED static void linux_gcc_gcov_said(const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = KERNEL_PATH_BYTES);
    const embed_word path_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_gcc_gcov.path, .cap = EMBED_SIZEOF(s_gcc_gcov.path));
    (void)kernel_write(2, "coverage: ", 10u);
    (void)kernel_write(2, text, length);
    (void)kernel_write(2, s_gcc_gcov.path, path_length);
    (void)kernel_write(2, "\n", 1u);
}

// `value` written in decimal at `at` of the path. The place after the last digit, or 0 where the path has no room
LINUX_GCC_GCOV_UNCOUNTED static embed_word linux_gcc_gcov_decimal(embed_word at, unsigned long value)
{
    char digits[24];
    embed_word count = 0u;
    do
    {
        // Explicit cast takes the low digit of the value, which is below ten
        digits[count] = (char)('0' + (value % 10u));
        count += 1u;
        value /= 10u;
    } while (value != 0u);
    if ((at + count) >= EMBED_SIZEOF(s_gcc_gcov.path))
    {
        return 0u;
    }
    for (embed_word step = 0u; step < count; step += 1u)
    {
        s_gcc_gcov.path[at + step] = digits[count - 1u - step];
    }
    return at + count;
}

// The stream of this process opened, new, in the folder of ORIOR_GCOV_STREAMS: <pid>-<number>.gcfn, the first number
// that no other file holds. 1, or 0 where the environment names no folder or no name opens
LINUX_GCC_GCOV_UNCOUNTED static int linux_gcc_gcov_opened(void)
{
    const char *const folder = kernel_getenv("ORIOR_GCOV_STREAMS");
    if ((folder == EMBED_NULL) || (folder[0] == '\0'))
    {
        return 0;
    }
    const embed_word folder_length = EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_gcc_gcov.path, .src = folder,
                                                .cap = EMBED_SIZEOF(s_gcc_gcov.path) - LINUX_GCC_GCOV_NAME_BYTES);
    (void)kernel_mkdir(s_gcc_gcov.path, 0755u);
    s_gcc_gcov.path[folder_length] = '/';
    // Explicit cast takes the pid, which the kernel gives as a positive number
    const embed_word after_pid = linux_gcc_gcov_decimal(folder_length + 1u, (unsigned long)kernel_getpid());
    if (after_pid == 0u)
    {
        return 0;
    }
    s_gcc_gcov.path[after_pid] = '-';
    for (unsigned int number = 0u; number < LINUX_GCC_GCOV_NAME_TRIES; number += 1u)
    {
        embed_word end = linux_gcc_gcov_decimal(after_pid + 1u, number);
        if ((end == 0u) || ((end + 6u) > EMBED_SIZEOF(s_gcc_gcov.path)))
        {
            return 0;
        }
        const char suffix[] = ".gcfn";
        for (embed_word step = 0u; step < EMBED_SIZEOF(suffix); step += 1u)
        {
            s_gcc_gcov.path[end + step] = suffix[step];
        }
        s_gcc_gcov.descriptor =
            kernel_open(s_gcc_gcov.path, KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_EXCL | KERNEL_O_CLOEXEC, 0644u);
        if (s_gcc_gcov.descriptor >= 0)
        {
            return 1;
        }
    }
    return 0;
}

// The dump call of __gcov_info_to_gcda: `count` bytes written to the stream whole. A failed write marks the stream
LINUX_GCC_GCOV_UNCOUNTED static void linux_gcc_gcov_dumped(const void *bytes, unsigned int count, void *arg)
{
    (void)arg;
    // Explicit cast reads the bytes to write as bytes
    const unsigned char *from = (const unsigned char *)bytes;
    embed_word left = count;
    while ((left > 0u) && !s_gcc_gcov.failed)
    {
        const kernel_ssize wrote = kernel_write(s_gcc_gcov.descriptor, from, left);
        if (wrote <= 0)
        {
            s_gcc_gcov.failed = 1;
            return;
        }
        // Explicit cast takes the count of a write that wrote bytes
        from += (embed_word)wrote;
        left -= (embed_word)wrote;
    }
}

// The file name call of __gcov_info_to_gcda: the name of the object's .gcda put on the stream as merge-stream reads it
LINUX_GCC_GCOV_UNCOUNTED static void linux_gcc_gcov_named(const char *name, void *arg)
{
    __gcov_filename_to_gcfn(name, linux_gcc_gcov_dumped, arg);
}

// The allocate call of __gcov_info_to_gcda: `length` bytes of the room, aligned to 16, or EMBED_NULL past the room
LINUX_GCC_GCOV_UNCOUNTED static void *linux_gcc_gcov_allocated(unsigned int length, void *arg)
{
    (void)arg;
    const embed_word rounded = (((embed_word)length) + 15u) & ~(embed_word)15u;
    if (rounded > (LINUX_GCC_GCOV_HEAP_BYTES - s_gcc_gcov.heap_used))
    {
        return EMBED_NULL;
    }
    void *const given = &s_gcc_gcov.heap[s_gcc_gcov.heap_used];
    s_gcc_gcov.heap_used += rounded;
    return given;
}

// The information of each object streamed, the first in the section first, at the end that exit gives. The destructors
// run from the last in the image to the first (linux_runtime.c). This one thus runs after those of the objects ahead
// of it in the link. A program that a signal ends writes no stream, as with the destructor of libgcov
LINUX_GCC_GCOV_UNCOUNTED __attribute__((destructor)) static void linux_gcc_gcov_written(void)
{
    const struct gcov_info *const *info = __start_gcov_info;
    const struct gcov_info *const *const end = __stop_gcov_info;
    if (info == end)
    {
        return;
    }
    if (!linux_gcc_gcov_opened())
    {
        linux_gcc_gcov_said("ORIOR_GCOV_STREAMS names no folder that a stream opens in, and no counts are written: ");
        return;
    }
    for (; info != end; info += 1)
    {
        __gcov_info_to_gcda(*info, linux_gcc_gcov_named, linux_gcc_gcov_dumped, linux_gcc_gcov_allocated, EMBED_NULL);
    }
    (void)kernel_close(s_gcc_gcov.descriptor);
    s_gcc_gcov.descriptor = -1;
    if (s_gcc_gcov.failed)
    {
        linux_gcc_gcov_said("a write of the stream failed, and merge-stream reads it short: ");
    }
}

// The merge of the counters of the arcs, which the information of each object names. The path of __gcov_info_to_gcda
// never calls it, as merge-stream does the merge
LINUX_GCC_GCOV_UNCOUNTED void __gcov_merge_add(embed_i64 *counters, unsigned int count)
{
    (void)counters;
    (void)count;
}

// mmap, as the top-N counters of libgcov call it. Its failure sends libgcov to the allocate call
LINUX_GCC_GCOV_UNCOUNTED void *mmap(void *address, embed_word bytes, int protection, int flags, int descriptor,
                                    kernel_offset offset)
{
    (void)address;
    (void)bytes;
    (void)protection;
    (void)flags;
    (void)descriptor;
    (void)offset;
    // Explicit cast gives MAP_FAILED, the answer of a failed map
    return (void *)-1;
}

// abort, as an assert of the top-N counters of libgcov calls it. The status is that of SIGABRT's end
LINUX_GCC_GCOV_UNCOUNTED __attribute__((noreturn)) void abort(void)
{
    linux_gcc_gcov_said("libgcov aborted the writeout of: ");
    kernel_exit(134);
}

#endif
