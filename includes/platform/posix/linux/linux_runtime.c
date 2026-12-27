// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_runtime.c: what a static program of Linux takes from the kernel and from the compiler, with no C library. It
// holds the entry of the image, which reads the words, the environment and the vector of the kernel from the stack.
// It lays the thread storage of each thread from the template of the image. The four calls of memory that the compiler
// emits are MMgr's (config/mmgr_string_shim.c), which fill and copy a word at a time
#if defined(__linux__)

#include "linux_runtime.h"
#include "embed_atomic.h"
#include "linux_kernel.h"
#include "memoria_operor/memoria_operor.h"

// the state that the entry reads from the stack, for the platform
static LinuxStart s_linux_start;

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
    const LinuxSegment *const segments = (const LinuxSegment *)s_linux_start.segments;
    for (unsigned long at = 0UL; (segments != EMBED_NULL) && (at < s_linux_start.segment_count); at += 1UL)
    {
        if (segments[at].type == LINUX_SEGMENT_TLS)
        {
            // Explicit cast reads the address of the segment of a static image, which needs no relocation
            s_linux_start.template_bytes = (const void *)(embed_address)segments[at].address;
            s_linux_start.template_file = (embed_word)segments[at].file_bytes;
            s_linux_start.template_memory = (embed_word)segments[at].memory_bytes;
            s_linux_start.template_align = (segments[at].align < 16U) ? 16U : (embed_word)segments[at].align;
        }
    }
}

// the bytes that a block of thread storage takes, with the block of the thread in it, rounded to the alignment
const LinuxStart *linux_start(void)
{
    return &s_linux_start;
}

void linux_start_set(const LinuxStart *start)
{
    s_linux_start = *start;
}

embed_word linux_storage_bytes(void)
{
    const embed_word align = s_linux_start.template_align;
    const embed_word storage = (s_linux_start.template_memory + align - 1u) & ~(align - 1u);
    return storage + LINUX_THREAD_BLOCK_BYTES + align;
}

// The thread storage of a thread laid in `area` of linux_storage_bytes bytes. The call copies the template, zeroes the
// rest, and writes the block of the thread. The pointer of the thread that the processor takes for it. x86-64 lays
// the storage below the block of the thread, which points at itself. AArch64 lays the block of 16 bytes first, and the
// storage after it
void *linux_storage_laid(void *area)
{
    const embed_word align = s_linux_start.template_align;
    // Explicit cast reads the address of the area as a number, to round it up to the alignment
    const embed_address first = ((embed_address)area + align - 1u) & ~(embed_address)(align - 1u);
#if defined(__x86_64__)
    // the storage lies below the block of the thread on x86-64 alone
    const embed_word storage = (s_linux_start.template_memory + align - 1u) & ~(align - 1u);
    // Explicit casts step through the area as bytes, and write the self pointer of the block of the thread
    unsigned char *const block = (unsigned char *)first + storage;
    unsigned char *const data = block - storage;
    *(void **)block = block;
#else
    unsigned char *const block = (unsigned char *)first;
    unsigned char *const data = block + ((16u + align - 1u) & ~(align - 1u));
#endif
    if (s_linux_start.template_file > 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = data, .src = s_linux_start.template_bytes,
                   .bytes = s_linux_start.template_file);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = data + s_linux_start.template_file, .val = 0u,
               .bytes = s_linux_start.template_memory - s_linux_start.template_file);
    return block;
}

// the pointer of the thread that the processor takes for the thread that calls
void linux_thread_pointer_set(void *pointer)
{
#if defined(__x86_64__)
    // the code of arch_prctl that sets the base of FS
    (void)linux_call2(LINUX_CALL_ARCH_PRCTL, 0x1002L, (long)(embed_address)pointer);
#else
    __asm__ volatile("msr tpidr_el0, %0" : : "r"(pointer) : "memory");
#endif
}

// The start of the process, from the stack that the kernel laid. The stack holds the count of the words, the words,
// the environment and the vector of the kernel. The thread storage of the first thread comes from the template, in
// pages of its own
#if defined(__aarch64__)
// The value of the kind `kind` in the vector of the kernel, or 0 where the vector holds none. The helpers of the
// compiler for atomics ask it for the features of the processor as the initializers run
unsigned long __getauxval(unsigned long kind);
unsigned long __getauxval(unsigned long kind)
{
    for (const unsigned long *entry = s_linux_start.vector; (entry != EMBED_NULL) && (entry[0] != LINUX_AUX_END);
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

// The bounds of the constructors and the destructors of the image, which the linker gives a static image. An image
// with none of them has no array, and the weak bounds then read as one address. The code of the tree has no
// constructor. An object built for coverage has one, which gives the runtime of its counters the call that writes them
// (linux_gcov.c)
typedef void (*LinuxImageCall)(int count, char **words, char **environment);
extern const LinuxImageCall __init_array_start[] __attribute__((weak, visibility("hidden")));
extern const LinuxImageCall __init_array_end[] __attribute__((weak, visibility("hidden")));
extern const LinuxImageCall __fini_array_start[] __attribute__((weak, visibility("hidden")));
extern const LinuxImageCall __fini_array_end[] __attribute__((weak, visibility("hidden")));

// 1 once a thread began the destructors, which run once
static embed_atomic_u32 s_destructors_begun = EMBED_ATOMIC_INIT(0u);

// The constructors of the image, the first first. The System V ABI of ELF gives each the words and the environment,
// and a constructor that takes no arguments leaves them in their registers
static void linux_constructors_ran(void)
{
    for (const LinuxImageCall *call = __init_array_start; call < __init_array_end; call += 1)
    {
        (*call)(s_linux_start.count, s_linux_start.words, s_linux_start.environment);
    }
}

void linux_destructors_ran(void)
{
    if (EMBED_ATOMIC_EXCHANGE_32(&s_destructors_begun, 1u) != 0u)
    {
        return;
    }
    for (const LinuxImageCall *call = __fini_array_end; call > __fini_array_start; call -= 1)
    {
        call[-1](s_linux_start.count, s_linux_start.words, s_linux_start.environment);
    }
}

__attribute__((noreturn, used)) void linux_started(long *stack)
{
    // Explicit casts read the words that the kernel laid on the stack as the count, the words and the environment
    s_linux_start.count = (int)stack[0];
    s_linux_start.words = (char **)(stack + 1);
    s_linux_start.environment = s_linux_start.words + s_linux_start.count + 1;
    char **after = s_linux_start.environment;
    while (*after != EMBED_NULL)
    {
        after += 1;
    }
    // The vector of the kernel follows the environment, to its end. Each entry holds a kind and a value.
    // Explicit cast reads the words past the end of the environment as the entries of the vector
    s_linux_start.vector = (const unsigned long *)(after + 1);
    for (const unsigned long *entry = s_linux_start.vector; entry[0] != LINUX_AUX_END; entry += 2)
    {
        switch (entry[0])
        {
        case LINUX_AUX_PHDR:
            // Explicit cast reads the address of the headers of the image
            s_linux_start.segments = (const void *)entry[1];
            break;
        case LINUX_AUX_PHNUM:
            s_linux_start.segment_count = entry[1];
            break;
        case LINUX_AUX_PAGESZ:
            s_linux_start.page_bytes = entry[1];
            break;
        case LINUX_AUX_HWCAP:
            s_linux_start.hardware_caps = entry[1];
            break;
        case LINUX_AUX_RANDOM:
            // Explicit cast reads the address of the 16 random bytes of the kernel
            s_linux_start.random = (const unsigned char *)entry[1];
            break;
        case LINUX_AUX_SYSINFO_EHDR:
            // Explicit cast reads the address of the image of the kernel in the process
            s_linux_start.vdso = (const void *)entry[1];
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
    // the constructors run on the first thread with its storage laid, before the process stage
    linux_constructors_ran();
    const int code = linux_program_run(s_linux_start.count, s_linux_start.words);
    linux_destructors_ran();
    (void)linux_call1(LINUX_CALL_EXIT_GROUP, (long)code);
    for (;;)
    {
        // the call ends the process or the thread and never returns, and this loop tells the compiler so
    }
}

// The entry of the image. The kernel enters with the stack of the start. The entry passes it to linux_started on a
// stack aligned to 16 bytes, with no frame before it. The entry is assembly at file scope. GCC ignores the naked
// attribute on aarch64 and may give a C function a prologue. That would move the stack before the entry reads it
#if defined(__x86_64__)
__asm__(".text\n"
        ".global _start\n"
        ".type _start, @function\n"
        "_start:\n"
        "    xorl %ebp, %ebp\n"
        "    movq %rsp, %rdi\n"
        "    andq $-16, %rsp\n"
        "    callq linux_started\n"
        "    hlt\n"
        ".size _start, . - _start\n");
#else
__asm__(".text\n"
        ".global _start\n"
        ".type _start, %function\n"
        "_start:\n"
        "    mov x29, #0\n"
        "    mov x30, #0\n"
        "    mov x0, sp\n"
        "    and x1, x0, #-16\n"
        "    mov sp, x1\n"
        "    bl linux_started\n"
        "    brk #0\n"
        ".size _start, . - _start\n");
#endif

#endif
