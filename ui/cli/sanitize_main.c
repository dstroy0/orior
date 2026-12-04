// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sanitize_main.c: the entry of a program that a sanitizer builds on Linux, and of a suite that a sanitizer runs there.
// The sanitizer's runtime needs the C library, and so the C library's start runs first. Its _start takes the place of
// the platform's, which the link lets go. This main reads what the platform's _start reads, and then enters the
// program as that _start does. Only a build under ORIOR_SANITIZE, or a suite under --sanitize, compiles it.
//
// The C library lays the storage of each thread, and the sanitizer follows only the threads that it starts. Thus a
// thread starts here through pthread_create, in the place of the platform's own clone. The link keeps this file's
// kernel_thread_started and kernel_thread_joined ahead of the library's, as this object comes first
#include <pthread.h>
#include <stdlib.h>
#include <sys/auxv.h>

#include "../../includes/platform/posix/linux/linux_runtime.h"
#include "../../includes/platform/posix/posix_kernel.h"

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define SANITIZE_ADDRESS 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define SANITIZE_ADDRESS 1
#endif

#if defined(SANITIZE_ADDRESS)
// The regular expressions measure their depth by the address of a local against that of the match's start. The
// address sanitizer's check of a use after a return moves each local into a frame off the stack. That measure reads
// such a frame as too deep. The match compiles here with its limit redeclared. The limit reads both locals at the frames of
// the real stack that the sanitizer keeps for them, against the same bytes. The link keeps this match ahead of the
// library's, and the sanitizer's every check stays on
#include <sanitizer/asan_interface.h>

#include "../../includes/regexp/regexp.h"
#include "../../includes/regexp/regexp_match_internal.h"

// the regular expressions' max bytes of the stack, as regexp.h gives it, read before the redeclaration takes its name
static const embed_word s_sanitize_stack_max = REGEXP_STACK_MAX;

// the address on the real stack of a local, where the sanitizer moved it into a frame of its own
static embed_word sanitize_real(embed_word address)
{
    void *const real = __asan_addr_is_in_fake_stack(__asan_get_current_fake_stack(), (void *)address, NULL, NULL);
    return (real != NULL) ? (embed_word)real : address;
}

// the depth the match measured where the real stack holds no more than the regular expressions' max, else 0
static embed_word sanitize_depth_max(embed_word depth, embed_word here, embed_word base)
{
    const embed_word real_here = sanitize_real(here);
    const embed_word real_base = sanitize_real(base);
    const embed_word real = (real_here > real_base) ? (real_here - real_base) : (real_base - real_here);
    return (real > s_sanitize_stack_max) ? 0u : depth;
}

#undef REGEXP_STACK_MAX
#define REGEXP_STACK_MAX sanitize_depth_max(depth, here, run->base)
#include "../../includes/regexp/regexp_match.c"
#include "../../includes/regexp/regexp_walk.c"
#undef REGEXP_STACK_MAX
#endif

// a thread that pthread_create started: what it runs, and whether it frees this record as it ends
struct KernelThread
{
    pthread_t thread;
    void (*run)(void *context);
    void *context;
    int detached;
};

// the least stack of a thread here: the sanitizer's checks take more stack than the plain build's frames
#define SANITIZE_STACK_BYTES (4u << 20u)

static void *sanitize_thread_began(void *record)
{
    KernelThread *const thread = record;
    thread->run(thread->context);
    if (thread->detached)
    {
        free(thread);
    }
    return NULL;
}

int kernel_thread_started(KernelThread **thread, void (*run)(void *context), void *context, size_t stack_bytes,
                          int detached)
{
    KernelThread *const record = malloc(sizeof(*record));
    if (record == NULL)
    {
        return -1;
    }
    record->run = run;
    record->context = context;
    record->detached = (detached != 0);
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, (stack_bytes > SANITIZE_STACK_BYTES) ? stack_bytes : SANITIZE_STACK_BYTES);
    if (detached != 0)
    {
        pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    }
    const int started = pthread_create(&record->thread, &attributes, sanitize_thread_began, record);
    pthread_attr_destroy(&attributes);
    if (started != 0)
    {
        free(record);
        return -1;
    }
    *thread = record;
    return 0;
}

void kernel_thread_joined(KernelThread *thread)
{
    pthread_join(thread->thread, NULL);
    free(thread);
}

int main(int count, char **words, char **environment)
{
    g_linux_start.count = count;
    g_linux_start.words = words;
    g_linux_start.environment = environment;
    // the vector of the kernel follows the environment, as the platform's _start reads it
    char **after = environment;
    while (*after != NULL)
    {
        after += 1;
    }
    g_linux_start.vector = (const unsigned long *)(after + 1);
    g_linux_start.segments = (const void *)getauxval(AT_PHDR);
    g_linux_start.segment_count = getauxval(AT_PHNUM);
    g_linux_start.page_bytes = getauxval(AT_PAGESZ);
    g_linux_start.hardware_caps = getauxval(AT_HWCAP);
    g_linux_start.random = (const unsigned char *)getauxval(AT_RANDOM);
    g_linux_start.vdso = (const void *)getauxval(AT_SYSINFO_EHDR);
    return linux_program_run(count, words);
}
