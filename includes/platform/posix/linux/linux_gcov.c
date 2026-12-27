// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_gcov.c: the runtime of gcov's counters for a coverage build of Linux, with no C library. Clang's --coverage
// gives each object its counters, a constructor that calls llvm_gcov_init, and a writeout that calls the five
// llvm_gcda_* calls. Clang's own runtime of them (compiler-rt, GCDAProfiling.c) needs the C library. These calls take
// its names and its file format, and so the linker takes them from this object first and never pulls that archive.
// The writeout of each object runs from the destructor of this file at the end that exit gives (linux_runtime.c).
//
// The calls follow GCDAProfiling.c of LLVM 19 and 21, which agree on the calls and the format. A .gcda holds a magic, a
// version and a stamp. Each function follows with its tag, its checksums and its arcs. A summary and eight zero bytes
// end it. The writeout adds the counts already in the file to the counts of this process.
//
// A lock of the file serializes the processes that write the same file. Only build.sh compiles this file, in a
// coverage build alone, and with no counters of its own
#if defined(__linux__)

#include "../posix_kernel.h"
#include "embed_types.h"

// the tags of the format, as GCDAProfiling.c names them. The object summary replaced the program summary in gcov 9
#define LINUX_GCOV_DATA_MAGIC 0x67636461u
#define LINUX_GCOV_TAG_FUNCTION 0x01000000u
#define LINUX_GCOV_TAG_COUNTER_ARCS 0x01a10000u
#define LINUX_GCOV_TAG_OBJECT_SUMMARY 0xa1000000u
#define LINUX_GCOV_TAG_PROGRAM_SUMMARY 0xa3000000u
// the answer of a read past the end of a file, or of a read of a new file, as GCDAProfiling.c gives it
#define LINUX_GCOV_NONE 0xffffffffu

// The objects that register a writeout: one for each object of the tree that a coverage program links. The window,
// the largest, registers 727 on 2026-11-30. A writeout past the room says so on the error stream
#define LINUX_GCOV_OBJECTS 2048u
// The bytes of the largest .gcda that a writeout reads and writes. The largest, view.c's, is 23228 bytes on
// 2026-11-30. A file past the room says so on the error stream, and the writeout leaves the file as it was
#define LINUX_GCOV_FILE_BYTES (1u << 20u)

typedef void (*LinuxGcovCall)(void);

// The state of the runtime: the writeouts that the objects registered, and the file that a writeout writes now. One
// thread writes the files, the one that runs the destructors
typedef struct
{
    LinuxGcovCall writeouts[LINUX_GCOV_OBJECTS];
    unsigned int writeout_count;
    unsigned int dropped;
    char path[KERNEL_PATH_BYTES];
    int descriptor;
    int open;
    int fresh;
    unsigned int version;
    embed_word file_bytes;
    embed_word at;
    embed_word end;
    unsigned char bytes[LINUX_GCOV_FILE_BYTES];
} LinuxGcovCtx;

static LinuxGcovCtx s_gcov = {.descriptor = -1};

// `text` written to the error stream whole, then the file's path and a line end
static void linux_gcov_said(const char *text)
{
    embed_word length = 0u;
    while (text[length] != '\0')
    {
        length += 1u;
    }
    embed_word path_length = 0u;
    while (s_gcov.path[path_length] != '\0')
    {
        path_length += 1u;
    }
    (void)kernel_write(2, "coverage: ", 10u);
    (void)kernel_write(2, text, length);
    (void)kernel_write(2, s_gcov.path, path_length);
    (void)kernel_write(2, "\n", 1u);
}

// `count` bytes put at the place of the file's bytes, which grows the file's end past them. 0 where they do not fit
static int linux_gcov_put(const void *bytes, embed_word count)
{
    if (count > (LINUX_GCOV_FILE_BYTES - s_gcov.at))
    {
        return 0;
    }
    // Explicit cast reads the bytes to put as bytes
    const unsigned char *const from = (const unsigned char *)bytes;
    for (embed_word step = 0u; step < count; step += 1u)
    {
        s_gcov.bytes[s_gcov.at + step] = from[step];
    }
    s_gcov.at += count;
    if (s_gcov.at > s_gcov.end)
    {
        s_gcov.end = s_gcov.at;
    }
    return 1;
}

// A word of 32 bits put in the order of the machine, as GCDAProfiling.c writes it
static void linux_gcov_put_32(embed_u32 value)
{
    if (!linux_gcov_put(&value, EMBED_SIZEOF(value)))
    {
        s_gcov.open = 0;
        linux_gcov_said("the file is past its room, and the writeout leaves it as it was: ");
    }
}

// a word of 64 bits put as its low half and then its high half, the order of gcov on every machine
static void linux_gcov_put_64(embed_u64 value)
{
    // Explicit casts take the low and the high half of the count
    linux_gcov_put_32((embed_u32)value);
    linux_gcov_put_32((embed_u32)(value >> 32u));
}

// The next word of 32 bits in the file, or LINUX_GCOV_NONE for a new file or a read past its end. A file
// changed by another build then reads as none, not as the bytes after it
static embed_u32 linux_gcov_got_32(void)
{
    if (s_gcov.fresh || (s_gcov.at + 4u > s_gcov.file_bytes))
    {
        return LINUX_GCOV_NONE;
    }
    embed_u32 value = 0u;
    // Explicit cast writes the word as the bytes that the file holds
    unsigned char *const to = (unsigned char *)&value;
    for (embed_word step = 0u; step < EMBED_SIZEOF(value); step += 1u)
    {
        to[step] = s_gcov.bytes[s_gcov.at + step];
    }
    s_gcov.at += EMBED_SIZEOF(value);
    return value;
}

static embed_u64 linux_gcov_got_64(void)
{
    const embed_u32 low = linux_gcov_got_32();
    const embed_u32 high = linux_gcov_got_32();
    return ((embed_u64)high << 32u) | (embed_u64)low;
}

// Each folder of the file's path made, the first first, as __llvm_profile_recursive_mkdir makes them. A folder that is
// there already is no fault
static void linux_gcov_folders_made(void)
{
    for (embed_word at = 1u; s_gcov.path[at] != '\0'; at += 1u)
    {
        if (s_gcov.path[at] == '/')
        {
            s_gcov.path[at] = '\0';
            (void)kernel_mkdir(s_gcov.path, 0755u);
            s_gcov.path[at] = '/';
        }
    }
}

// The file at the path opened for reading and writing, made where it is not there. The order of GCDAProfiling.c:
// open, then make, then make the folders and make, then open where another process made it first
static int linux_gcov_opened(void)
{
    int descriptor = kernel_open(s_gcov.path, KERNEL_O_RDWR | KERNEL_O_CLOEXEC, 0u);
    if (descriptor < 0)
    {
        descriptor = kernel_open(s_gcov.path, KERNEL_O_RDWR | KERNEL_O_CREAT | KERNEL_O_EXCL | KERNEL_O_CLOEXEC, 0644u);
    }
    if (descriptor < 0)
    {
        linux_gcov_folders_made();
        descriptor = kernel_open(s_gcov.path, KERNEL_O_RDWR | KERNEL_O_CREAT | KERNEL_O_EXCL | KERNEL_O_CLOEXEC, 0644u);
    }
    if (descriptor < 0)
    {
        descriptor = kernel_open(s_gcov.path, KERNEL_O_RDWR | KERNEL_O_CLOEXEC, 0u);
    }
    return descriptor;
}

// The bytes of the open file read whole, from its start: 1, or 0 where they are past the room or a read fails
static int linux_gcov_read(void)
{
    const kernel_offset size = kernel_lseek(s_gcov.descriptor, 0, KERNEL_SEEK_END);
    if ((size < 0) || ((unsigned long long)size > LINUX_GCOV_FILE_BYTES))
    {
        return 0;
    }
    // Explicit cast takes the size of the file, which the room bounds
    s_gcov.file_bytes = (embed_word)size;
    embed_word got = 0u;
    while (got < s_gcov.file_bytes)
    {
        const kernel_ssize read =
            kernel_pread(s_gcov.descriptor, s_gcov.bytes + got, s_gcov.file_bytes - got, (kernel_offset)got);
        if (read <= 0)
        {
            return 0;
        }
        // Explicit cast takes the count of a read that gave bytes
        got += (embed_word)read;
    }
    return 1;
}

void llvm_gcda_start_file(const char *orig_filename, embed_u32 version, embed_u32 checksum);
void llvm_gcda_emit_function(embed_u32 ident, embed_u32 func_checksum, embed_u32 cfg_checksum);
void llvm_gcda_emit_arcs(embed_u32 num_counters, embed_u64 *counters);
void llvm_gcda_summary_info(void);
void llvm_gcda_end_file(void);
void llvm_gcov_init(LinuxGcovCall writeout, LinuxGcovCall reset);

void llvm_gcda_start_file(const char *orig_filename, embed_u32 version, embed_u32 checksum)
{
    s_gcov.open = 0;
    s_gcov.at = 0u;
    s_gcov.end = 0u;
    s_gcov.file_bytes = 0u;
    embed_word length = 0u;
    while ((orig_filename[length] != '\0') && (length + 1u < EMBED_SIZEOF(s_gcov.path)))
    {
        s_gcov.path[length] = orig_filename[length];
        length += 1u;
    }
    s_gcov.path[length] = '\0';
    if (orig_filename[length] != '\0')
    {
        linux_gcov_said("the path is too long, and the writeout leaves the file as it was: ");
        return;
    }
    s_gcov.descriptor = linux_gcov_opened();
    if (s_gcov.descriptor < 0)
    {
        linux_gcov_said("cannot open ");
        return;
    }
    // the lock serializes the processes that write the same file. A file system with no locks writes as before
    (void)kernel_flock(s_gcov.descriptor, KERNEL_LOCK_EX);
    if (!linux_gcov_read())
    {
        linux_gcov_said("cannot read ");
        (void)kernel_flock(s_gcov.descriptor, KERNEL_LOCK_UN);
        (void)kernel_close(s_gcov.descriptor);
        s_gcov.descriptor = -1;
        return;
    }
    // a file of no bytes is new: the reads give none, and the counts of this process are the counts
    s_gcov.fresh = s_gcov.file_bytes == 0u;
    s_gcov.open = 1;
    // The version is four bytes, "B33*" for gcov 13.3 or "408*" for gcov 4.8. Explicit casts take each byte
    const unsigned int c3 = (unsigned int)(embed_u8)(version >> 24u);
    const unsigned int c2 = (unsigned int)(embed_u8)(version >> 16u);
    const unsigned int c1 = (unsigned int)(embed_u8)(version >> 8u);
    s_gcov.version =
        (c3 >= 'A') ? (((c3 - 'A') * 100u) + ((c2 - '0') * 10u) + (c1 - '0')) : (((c3 - '0') * 10u) + (c1 - '0'));
    linux_gcov_put_32(LINUX_GCOV_DATA_MAGIC);
    linux_gcov_put_32(version);
    linux_gcov_put_32(checksum);
}

void llvm_gcda_emit_function(embed_u32 ident, embed_u32 func_checksum, embed_u32 cfg_checksum)
{
    if (!s_gcov.open)
    {
        return;
    }
    // gcov 4.7 and later read a third checksum, of the function's graph
    const int extra = s_gcov.version >= 47u;
    linux_gcov_put_32(LINUX_GCOV_TAG_FUNCTION);
    linux_gcov_put_32(extra ? 3u : 2u);
    linux_gcov_put_32(ident);
    linux_gcov_put_32(func_checksum);
    if (extra)
    {
        linux_gcov_put_32(cfg_checksum);
    }
}

void llvm_gcda_emit_arcs(embed_u32 num_counters, embed_u64 *counters)
{
    if (!s_gcov.open)
    {
        return;
    }
    const embed_word before = s_gcov.at;
    embed_u32 tag = linux_gcov_got_32();
    // the counts of the file at this place add to the counts of this process, where the file holds them in this shape
    int merged = 0;
    if (tag != LINUX_GCOV_NONE)
    {
        const embed_u32 words = linux_gcov_got_32();
        if ((tag != LINUX_GCOV_TAG_COUNTER_ARCS) || (words / 2u != num_counters))
        {
            s_gcov.open = 0;
            linux_gcov_said("cannot merge the arcs of a file of another shape: ");
            return;
        }
        merged = 1;
    }
    for (embed_u32 index = 0u; merged && (index < num_counters); index += 1u)
    {
        counters[index] += linux_gcov_got_64();
    }
    s_gcov.at = before;
    linux_gcov_put_32(LINUX_GCOV_TAG_COUNTER_ARCS);
    linux_gcov_put_32(num_counters * 2u);
    for (embed_u32 index = 0u; index < num_counters; index += 1u)
    {
        linux_gcov_put_64(counters[index]);
    }
}

void llvm_gcda_summary_info(void)
{
    if (!s_gcov.open)
    {
        return;
    }
    const embed_word before = s_gcov.at;
    const embed_u32 summary = (s_gcov.version >= 90u) ? LINUX_GCOV_TAG_OBJECT_SUMMARY : LINUX_GCOV_TAG_PROGRAM_SUMMARY;
    // A process writes each file once, at its end, and so it adds one run to the runs of the file
    embed_u32 runs = 1u;
    const embed_u32 tag = linux_gcov_got_32();
    if (tag != LINUX_GCOV_NONE)
    {
        if (tag != summary)
        {
            s_gcov.open = 0;
            linux_gcov_said("cannot merge the runs of a file of another shape: ");
            return;
        }
        (void)linux_gcov_got_32();
        embed_u32 previous = 0u;
        if (s_gcov.version < 90u)
        {
            (void)linux_gcov_got_32();
            (void)linux_gcov_got_32();
            previous = linux_gcov_got_32();
        }
        else
        {
            previous = linux_gcov_got_32();
            (void)linux_gcov_got_32();
        }
        runs = previous + 1u;
    }
    s_gcov.at = before;
    if (s_gcov.version >= 90u)
    {
        linux_gcov_put_32(LINUX_GCOV_TAG_OBJECT_SUMMARY);
        linux_gcov_put_32(2u);
        linux_gcov_put_32(runs);
        linux_gcov_put_32(0u);
    }
    else
    {
        // the shortest summary from which gcov before 9 reads the runs, as GCDAProfiling.c writes it
        linux_gcov_put_32(LINUX_GCOV_TAG_PROGRAM_SUMMARY);
        linux_gcov_put_32(3u);
        linux_gcov_put_32(0u);
        linux_gcov_put_32(0u);
        linux_gcov_put_32(runs);
    }
}

void llvm_gcda_end_file(void)
{
    if (s_gcov.descriptor < 0)
    {
        return;
    }
    if (s_gcov.open)
    {
        // the end of the file is eight zero bytes. The file then holds the bytes to that end alone
        linux_gcov_put_32(0u);
        linux_gcov_put_32(0u);
    }
    embed_word written = 0u;
    while (s_gcov.open && (written < s_gcov.at))
    {
        const kernel_ssize wrote =
            kernel_pwrite(s_gcov.descriptor, s_gcov.bytes + written, s_gcov.at - written, (kernel_offset)written);
        if (wrote <= 0)
        {
            linux_gcov_said("cannot write ");
            s_gcov.open = 0;
        }
        else
        {
            // Explicit cast takes the count of a write that put bytes
            written += (embed_word)wrote;
        }
    }
    if (s_gcov.open)
    {
        (void)kernel_ftruncate(s_gcov.descriptor, (kernel_offset)s_gcov.at);
    }
    (void)kernel_flock(s_gcov.descriptor, KERNEL_LOCK_UN);
    (void)kernel_close(s_gcov.descriptor);
    s_gcov.descriptor = -1;
    s_gcov.open = 0;
}

void llvm_gcov_init(LinuxGcovCall writeout, LinuxGcovCall reset)
{
    // The constructors run on one thread before program_main. A reset is for __gcov_reset, which no code of the tree
    // calls
    (void)reset;
    if (writeout == EMBED_NULL)
    {
        return;
    }
    if (s_gcov.writeout_count >= LINUX_GCOV_OBJECTS)
    {
        s_gcov.dropped += 1u;
        return;
    }
    s_gcov.writeouts[s_gcov.writeout_count] = writeout;
    s_gcov.writeout_count += 1u;
}

// The writeout of each object, the first registered first, at the end that exit gives. A program that a signal ends
// writes no file, as with GCDAProfiling.c
__attribute__((destructor)) static void linux_gcov_written(void)
{
    for (unsigned int index = 0u; index < s_gcov.writeout_count; index += 1u)
    {
        s_gcov.writeouts[index]();
    }
    if (s_gcov.dropped != 0u)
    {
        s_gcov.path[0] = '\0';
        linux_gcov_said("objects past LINUX_GCOV_OBJECTS wrote no counts");
    }
}

#endif
