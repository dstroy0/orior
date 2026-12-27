// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_runtime.h: the state of the start of a static program of Linux, and the thread storage of its threads
#ifndef LINUX_RUNTIME_H
#define LINUX_RUNTIME_H

#if defined(__linux__)

#include "embed_types.h"

// the bytes of the block of a thread that the storage of each thread holds beside its own
#define LINUX_THREAD_BLOCK_BYTES 64u

// What the entry read from the stack of the start and from the headers of the image
typedef struct
{
    int count;                   // The count of the words of the command line.
    char **words;                // The words, EMBED_NULL after the last [BORROWS].
    char **environment;          // The environment, each "name=value", EMBED_NULL after the last [BORROWS].
    const void *segments;        // The headers of the program of the image [BORROWS].
    unsigned long segment_count; // Their count.
    unsigned long page_bytes;    // The bytes of a page.
    unsigned long hardware_caps; // The bits of the features of the processor that the kernel gave.
    const unsigned long *vector; // The vector of the kernel, a kind and a value in each entry [BORROWS].
    const unsigned char *random; // The 16 random bytes that the kernel gave [BORROWS].
    const void *vdso;            // The image of the kernel in the process, or EMBED_NULL [BORROWS].
    const void *template_bytes;  // The template of thread storage [BORROWS].
    embed_word template_file;    // Its bytes in the image, which each storage copies.
    embed_word template_memory;  // The bytes of each storage, zero past those of the image.
    embed_word template_align;   // The alignment of each storage, 16 at the fewest.
} LinuxStart;

// the start of this program, which the entry fills before any other code runs
const LinuxStart *linux_start(void);

// The start `start` taken in place of the one that the entry reads. A program with an entry of its own calls it first
void linux_start_set(const LinuxStart *start);

// the bytes of a block of thread storage, the block of the thread in it
embed_word linux_storage_bytes(void);

// The storage of a thread laid in `area` of linux_storage_bytes bytes. The pointer of the thread for it, which a new
// thread takes through the setting of its storage at its start
void *linux_storage_laid(void *area);

// the pointer of the thread that calls, set
void linux_thread_pointer_set(void *pointer);

// The answer of the kernel as POSIX gives it: the answer where it is no error, else -1. The thread keeps the number of
// the error, which kernel_error_last reads. The second narrows an answer of a descriptor or a code to int
long linux_answered(long answer);
int linux_answered_int(long answer);

// The `bytes` at `at` that a call through the instruction wrote, where its raw `answer` is no error, made known to the
// memory sanitizer as written. The kernel writes past the C library, and so the sanitizer sees no write of its own. In
// a build without the memory sanitizer the call does nothing
void linux_written(long answer, const void *at, embed_word bytes);

// The kernel orders a write to a descriptor before the read that returns its bytes. The thread sanitizer sees neither
// call, because each goes past the C library. Thus a write calls linux_passed before it goes, and a read calls
// linux_taken with its raw `answer` after it returns. A read that fails takes nothing. In a build without the thread
// sanitizer the two calls do nothing
void linux_passed(void);
void linux_taken(long answer);

// The process stage and program_main, which the platform runs: the code of the process
int linux_program_run(int count, char **words);
// The destructors of the image, from its .fini_array, the last first, once in the life of the process. The two ends
// that exit gives call it. They are the return of program_main and platform_process_exited. kernel_exit, which a child
// after fork and an abort take, does not
void linux_destructors_ran(void);

#endif

#endif
