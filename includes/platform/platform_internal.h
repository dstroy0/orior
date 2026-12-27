// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_internal.h: the calls that platform_pool.c and the two systems of this folder share. The files
// platform_windows.c and platform_posix.c each define every call below on their own system. The file platform_pool.c
// reads them through this header alone. Each system also defines the host hooks that embedded_types leaves to the
// program: embed_word_wait, embed_word_wake and embed_clock_ns
#ifndef PLATFORM_INTERNAL_H
#define PLATFORM_INTERNAL_H
#include "platform_pool.h"

#include "embed_turnstile.h"

EMBED_BEGIN_DECLS

// `bytes` of pages from the system, readable and writable, or EMBED_NULL where the system gives none
void *platform_pages_mapped(unsigned long long bytes);

// the pages at `at` given back to the system, all `bytes` of them
void platform_pages_released(void *at, unsigned long long bytes);

// the bytes in one page of the system's memory, as the system reports them. A page is 4096 bytes on most machines
// and 16384 bytes on a Raspberry Pi 5
unsigned long long platform_page_bytes(void);

// The most bytes that one step of platform_file_read_uncached reads, and the bound of the pages that it maps. A read
// past the system's cache starts and ends on a sector. A count of 4096 bytes is a whole count of sectors on each disk
#define PLATFORM_UNCACHED_BLOCK (64ULL << 20u)
#define PLATFORM_UNCACHED_ALIGN 4096ULL

// `bytes` of addresses reserved, with no page of them readable or writable until a commit, or EMBED_NULL where the
// system gives none
void *platform_pages_reserved(unsigned long long bytes);

// the `bytes` of reserved pages at `at` made readable and writable, each byte 0: 1, or 0 where the system refuses
int platform_pages_committed(void *at, unsigned long long bytes);

// The `bytes` of committed pages at `at` given back to the system, with their addresses kept reserved. No byte of them
// is readable or writable until a commit
void platform_pages_decommitted(void *at, unsigned long long bytes);

// The bytes of the `bytes` pages at `at` given up, while the pages stay mapped. The system takes them back at once or
// as it needs memory, and a later read finds 0 or the old bytes
//
// PLATFORM_PAGES_TRIM is 1 where the system has a trim in place of this call. A trim takes the pages out of the working
// set and keeps their bytes. Thus it is safe on pages that another thread writes
#if defined(_WIN32)
#define PLATFORM_PAGES_TRIM 1
void platform_pages_trimmed(void *at, unsigned long long bytes);
#else
#define PLATFORM_PAGES_TRIM 0
void platform_pages_discarded(void *at, unsigned long long bytes);
#endif

// what a thread of the system runs: its call and the context of the call
typedef struct
{
    void (*run)(void *context); // The call that the thread runs.
    void *context;              // What the call reads [BORROWS].
} PlatformThread;

// A thread of the system started on thread->run(thread->context) and let go to end on its own. The caller keeps the
// record for the life of the thread. 1 where it started, 0 where the system refused it
int platform_thread_let_go(PlatformThread *thread);

// a thread of the system started on run(context) and let go, its record one of a few that the platform keeps. 1 where
// it started, 0 where the system refused it or no record is free
int platform_thread_started(void (*run)(void *context), void *context);

// the id that the system gives the thread that calls
embed_word platform_thread_id(void);

// the processor given up by the thread that calls, for the next thread that waits for it
void platform_thread_yield(void);

// The thread that calls put at `level`, one of PLATFORM_PRIORITY_WORK and the rest. On Linux and macOS a thread of the
// run level keeps the level that it started at. A rise takes a right that the program does not ask for
void platform_thread_priority(unsigned int level);

// the place that MMgr knows the thread that calls by, given back for the next thread. A thread's entry calls this as
// its work returns, and so the places in use stay within the live threads
void platform_thread_place_released(void);

// A file of the system, on the handle that platform_file.c holds. A type of 0 reads the file. A type of 1 writes a
// file made new in place of any file there. A type of 2 writes after the end of the file, which the call makes where
// none is there. PLATFORM_STREAM_UPDATE added to a type opens the file the same way, and the handle reads it and
// writes it too. The answer is the handle, and 0 where the system refused
#define PLATFORM_STREAM_UPDATE 3

unsigned long long platform_stream_opened(const char *path, int type);

// the input stream of the process, on the handle that platform_file.c holds, and 0 where the process has none
unsigned long long platform_stream_input(void);

// `count` bytes of `bytes` written to the file: the count that went, `count` where every byte went
unsigned long long platform_stream_put(unsigned long long handle, const void *bytes, unsigned long long count);

// at max `capacity` bytes of the file into `out`: the count read, and 0 at the end of the file or where the read failed
unsigned long long platform_stream_got(unsigned long long handle, void *out, unsigned long long capacity);

// The place of the file moved to `offset`. A `whence` of 0 counts from the start, 1 from the place now and 2 from the
// end. The answer is the place after the move, and -1 where the system refused
long long platform_stream_placed(unsigned long long handle, long long offset, int whence);

// the file of the handle closed: 1, or 0 where the system refused
int platform_stream_shut(unsigned long long handle);

// The return addresses of the calls that led to the caller onto `line`, at max PLATFORM_STACK_FRAMES of them. On
// Windows each is an offset from the start of the program's image, which a symbolizer reads with the program's PDB
#define PLATFORM_STACK_FRAMES 12u
void platform_stack_put(VerbaLinea *line);

// the bytes that separate the folders of a path on this system, with a terminator. Then the byte that ends the name
// of a drive, 0 on a system with no drives
const char *platform_separators(void);
char platform_drive_mark(void);

// the folder at `path` made with the permission bits `mode` of POSIX, which Windows does not read. The return is 1
// where the folder is there after the call, made now or before
int platform_folder_made_as(const char *path, unsigned int mode);

// the bytes of the longest command line that Windows starts a program with, its terminator among them
#define PLATFORM_COMMAND_LINE_BYTES 32768u

// The process ended at once with `code` as its exit code. Nothing of the platform closes first.
// platform_process_ended closes the platform, then calls this
PLATFORM_NORETURN void platform_process_exited(int code);

// The words of the command line of the process outside the pool, each terminated, and their count in `*count`.
// The array ends with EMBED_NULL. A system whose entry gives the words answers EMBED_NULL
char **platform_arguments_read(int *count);

EMBED_END_DECLS

#endif
