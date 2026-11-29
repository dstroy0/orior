// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_runtime.c: what a static program of Linux takes from the kernel and from the compiler, with no C library. It
// holds the entry of the image, which reads the words, the environment and the vector of the kernel from the stack.
// It lays the thread storage of each thread from the template of the image. Last are the four calls of memory that
// the compiler emits
#if defined(__linux__)

#include "linux_runtime.h"
#include "linux_kernel.h"

// the four calls of memory, which the compiler emits for copies and fills of structures. No loop of the compiler in
// them becomes a call of itself
__attribute__((no_builtin)) void *memset(void *destination, int value, size_t count)
{
    // Explicit casts write the destination as bytes, and take the low byte of the value, as memset takes it
    unsigned char *const to = (unsigned char *)destination;
    const unsigned char byte = (unsigned char)value;
#if defined(__x86_64__)
    unsigned char *at = to;
    size_t left = count;
    __asm__ volatile("rep stosb" : "+D"(at), "+c"(left) : "a"(byte) : "memory");
#else
    // each byte is a step of the fill
    for (size_t at = 0u; at < count; at += 1u)
    {
        to[at] = byte;
    }
#endif
    return destination;
}

__attribute__((no_builtin)) void *memcpy(void *destination, const void *source, size_t count)
{
    // Explicit casts read and write the two regions as bytes
    unsigned char *const to = (unsigned char *)destination;
    const unsigned char *const from = (const unsigned char *)source;
#if defined(__x86_64__)
    unsigned char *at = to;
    const unsigned char *read = from;
    size_t left = count;
    __asm__ volatile("rep movsb" : "+D"(at), "+S"(read), "+c"(left) : : "memory");
#else
    // each byte is a step of the copy
    for (size_t at = 0u; at < count; at += 1u)
    {
        to[at] = from[at];
    }
#endif
    return destination;
}

__attribute__((no_builtin)) void *memmove(void *destination, const void *source, size_t count)
{
    // Explicit casts read and write the two regions as bytes
    unsigned char *const to = (unsigned char *)destination;
    const unsigned char *const from = (const unsigned char *)source;
    if ((to <= from) || (to >= (from + count)))
    {
        // a destination below the source, or past its end, takes the copy upward
        return memcpy(destination, source, count);
    }
    // A destination inside the source takes the copy downward, in pieces of the gap of the two, from the last piece.
    // A piece and its destination do not overlap, and each piece goes before the copy of the piece below it overwrites
    // it
    const size_t gap = (size_t)(to - from);
    size_t left = count;
    while (left > 0u)
    {
        const size_t piece = (left < gap) ? left : gap;
        left -= piece;
        (void)memcpy(to + left, from + left, piece);
    }
    return destination;
}

__attribute__((no_builtin)) int memcmp(const void *left, const void *right, size_t count)
{
    // Explicit casts read the two regions as bytes. Each byte is a step of the compare, which ends at the first
    // difference
    const unsigned char *const one = (const unsigned char *)left;
    const unsigned char *const two = (const unsigned char *)right;
    for (size_t at = 0u; at < count; at += 1u)
    {
        if (one[at] != two[at])
        {
            return (one[at] < two[at]) ? -1 : 1;
        }
    }
    return 0;
}

// the state that the entry reads from the stack, for the platform
LinuxStart g_linux_start;

// the kinds of the entries of the vector of the kernel that the runtime reads
#define LINUX_AUX_END 0UL
#define LINUX_AUX_PHDR 3UL
#define LINUX_AUX_PHENT 4UL
#define LINUX_AUX_PHNUM 5UL
#define LINUX_AUX_PAGESZ 6UL
#define LINUX_AUX_HWCAP 16UL
#define LINUX_AUX_RANDOM 25UL
#define LINUX_AUX_SYSINFO_EHDR 33UL

// the kind of the header of a program that holds the template of thread storage
#define LINUX_SEGMENT_TLS 7U

// one header of a program of the image, as ELF64 lays it
typedef struct
{
    embed_u32 type;
    embed_u32 flags;
    embed_u64 offset;
    embed_u64 address;
    embed_u64 physical;
    embed_u64 file_bytes;
    embed_u64 memory_bytes;
    embed_u64 align;
} LinuxSegment;

// The template of thread storage of the image, from its headers: where its bytes lie, and how many lie in the file.
// Then how many the storage holds, and its alignment. The template has no bytes where the image has no storage of
// threads
static void linux_template_read(void)
{
    const LinuxSegment *const segments = (const LinuxSegment *)g_linux_start.segments;
    for (unsigned long at = 0UL; (segments != NULL) && (at < g_linux_start.segment_count); at += 1UL)
    {
        if (segments[at].type == LINUX_SEGMENT_TLS)
        {
            // Explicit cast reads the address of the segment of a static image, which needs no relocation
            g_linux_start.template_bytes = (const void *)(uintptr_t)segments[at].address;
            g_linux_start.template_file = (size_t)segments[at].file_bytes;
            g_linux_start.template_memory = (size_t)segments[at].memory_bytes;
            g_linux_start.template_align = (segments[at].align < 16U) ? 16U : (size_t)segments[at].align;
        }
    }
}

// the bytes that a block of thread storage takes, with the block of the thread in it, rounded to the alignment
size_t linux_storage_bytes(void)
{
    const size_t align = g_linux_start.template_align;
    const size_t storage = (g_linux_start.template_memory + align - 1u) & ~(align - 1u);
    return storage + LINUX_THREAD_BLOCK_BYTES + align;
}

// The thread storage of a thread laid in `area` of linux_storage_bytes bytes. The call copies the template, zeroes the
// rest, and writes the block of the thread. The pointer of the thread that the processor takes for it. x86-64 lays
// the storage below the block of the thread, which points at itself. AArch64 lays the block of 16 bytes first, and the
// storage after it
void *linux_storage_laid(void *area)
{
    const size_t align = g_linux_start.template_align;
    const size_t storage = (g_linux_start.template_memory + align - 1u) & ~(align - 1u);
    // Explicit cast reads the address of the area as a number, to round it up to the alignment
    const uintptr_t first = ((uintptr_t)area + align - 1u) & ~(uintptr_t)(align - 1u);
#if defined(__x86_64__)
    // Explicit casts step through the area as bytes, and write the self pointer of the block of the thread
    unsigned char *const block = (unsigned char *)first + storage;
    unsigned char *const data = block - storage;
    *(void **)block = block;
#else
    unsigned char *const block = (unsigned char *)first;
    unsigned char *const data = block + ((16u + align - 1u) & ~(align - 1u));
#endif
    if (g_linux_start.template_file > 0u)
    {
        (void)memcpy(data, g_linux_start.template_bytes, g_linux_start.template_file);
    }
    (void)memset(data + g_linux_start.template_file, 0, g_linux_start.template_memory - g_linux_start.template_file);
    return block;
}

// the pointer of the thread that the processor takes for the thread that calls
void linux_thread_pointer_set(void *pointer)
{
#if defined(__x86_64__)
    // the code of arch_prctl that sets the base of FS
    (void)linux_call2(LINUX_CALL_ARCH_PRCTL, 0x1002L, (long)(uintptr_t)pointer);
#else
    __asm__ volatile("msr tpidr_el0, %0" : : "r"(pointer) : "memory");
#endif
}

// The start of the process, from the stack that the kernel laid. The stack holds the count of the words, the words,
// the environment and the vector of the kernel. The thread storage of the first thread comes from the template, in pages of its own
#if defined(__aarch64__)
// The value of the kind `kind` in the vector of the kernel, or 0 where the vector holds none. The helpers of the
// compiler for atomics ask it for the features of the processor as the initializers run
unsigned long __getauxval(unsigned long kind);
unsigned long __getauxval(unsigned long kind)
{
    for (const unsigned long *entry = g_linux_start.vector; (entry != NULL) && (entry[0] != LINUX_AUX_END);
         entry += 2)
    {
        if (entry[0] == kind)
        {
            return entry[1];
        }
    }
    return 0UL;
}
#endif

__attribute__((noreturn, used)) void linux_started(long *stack)
{
    // Explicit casts read the words that the kernel laid on the stack as the count, the words and the environment
    g_linux_start.count = (int)stack[0];
    g_linux_start.words = (char **)(stack + 1);
    g_linux_start.environment = g_linux_start.words + g_linux_start.count + 1;
    char **after = g_linux_start.environment;
    while (*after != NULL)
    {
        after += 1;
    }
    // The vector of the kernel follows the environment, to its end. Each entry holds a kind and a value.
    // Explicit cast reads the words past the end of the environment as the entries of the vector
    g_linux_start.vector = (const unsigned long *)(after + 1);
    for (const unsigned long *entry = g_linux_start.vector; entry[0] != LINUX_AUX_END; entry += 2)
    {
        switch (entry[0])
        {
        case LINUX_AUX_PHDR:
            // Explicit cast reads the address of the headers of the image
            g_linux_start.segments = (const void *)entry[1];
            break;
        case LINUX_AUX_PHNUM:
            g_linux_start.segment_count = entry[1];
            break;
        case LINUX_AUX_PAGESZ:
            g_linux_start.page_bytes = entry[1];
            break;
        case LINUX_AUX_HWCAP:
            g_linux_start.hardware_caps = entry[1];
            break;
        case LINUX_AUX_RANDOM:
            // Explicit cast reads the address of the 16 random bytes of the kernel
            g_linux_start.random = (const unsigned char *)entry[1];
            break;
        case LINUX_AUX_SYSINFO_EHDR:
            // Explicit cast reads the address of the image of the kernel in the process
            g_linux_start.vdso = (const void *)entry[1];
            break;
        default:
            break;
        }
    }
    linux_template_read();
    // the pages of the thread storage of the first thread, which last as long as the process
    const long area = linux_call6(LINUX_CALL_MMAP, 0L, (long)linux_storage_bytes(), 3L, 0x22L, -1L, 0L);
    if (linux_failed(area))
    {
        (void)linux_call1(LINUX_CALL_EXIT_GROUP, 127L);
    }
    // Explicit cast takes the answer of the map as the address of the pages
    linux_thread_pointer_set(linux_storage_laid((void *)area));
    const int code = linux_program_run(g_linux_start.count, g_linux_start.words);
    (void)linux_call1(LINUX_CALL_EXIT_GROUP, (long)code);
    for (;;)
    {
    }
}

// The entry of the image. The kernel enters with the stack of the start. The entry passes it to linux_started on a
// stack aligned to 16 bytes, with no frame before it
#if defined(__x86_64__)
__attribute__((naked, noreturn)) void _start(void)
{
    __asm__ volatile("xorl %ebp, %ebp\n"
                     "movq %rsp, %rdi\n"
                     "andq $-16, %rsp\n"
                     "callq linux_started\n"
                     "hlt\n");
}
#else
__attribute__((naked, noreturn)) void _start(void)
{
    __asm__ volatile("mov x29, #0\n"
                     "mov x30, #0\n"
                     "mov x0, sp\n"
                     "and x1, x0, #-16\n"
                     "mov sp, x1\n"
                     "bl linux_started\n"
                     "brk #0\n");
}
#endif

#endif
