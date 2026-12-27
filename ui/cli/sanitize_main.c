// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sanitize_main.c: the entry of a program that a sanitizer builds on Linux, and of a suite that a sanitizer runs there.
// The sanitizer's runtime needs the C library, and so the C library's start runs first. Its _start takes the place of
// the platform's, which the link lets go. This main reads what the platform's _start reads, and then enters the
// program as that _start does. Only a build under ORIOR_SANITIZE, or a suite under --sanitize, compiles it.
//
// The C library lays the storage of each thread, and the sanitizer follows only the threads that it starts. Thus a
// thread starts here through pthread_create, in the place of the platform's own clone. The link keeps this file's
// kernel_thread_started and kernel_thread_joined ahead of the library's, as this object comes first. The record of a
// thread comes from pages of its own, as the platform's record does (linux_process_calls.c)
#include <pthread.h>
#include <sys/auxv.h>

#include "../../includes/platform/posix/linux/linux_runtime.h"
#include "../../includes/platform/posix/posix_kernel.h"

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

// the pages of a thread's record given back
static void sanitize_record_released(KernelThread *thread)
{
    (void)kernel_munmap(thread, EMBED_SIZEOF(*thread));
}

static void *sanitize_thread_began(void *record)
{
    KernelThread *const thread = record;
    thread->run(thread->context);
    if (thread->detached)
    {
        sanitize_record_released(thread);
    }
    return EMBED_NULL;
}

int kernel_thread_started(KernelThread **thread, void (*run)(void *context), void *context, embed_word stack_bytes,
                          int detached)
{
    void *const area = kernel_mmap(EMBED_NULL, EMBED_SIZEOF(KernelThread), KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                   KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    if (area == KERNEL_MAP_FAILED)
    {
        return -1;
    }
    KernelThread *const record = area;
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
        sanitize_record_released(record);
        return -1;
    }
    *thread = record;
    return 0;
}

void kernel_thread_joined(KernelThread *thread)
{
    pthread_join(thread->thread, EMBED_NULL);
    sanitize_record_released(thread);
}

int main(int count, char **words, char **environment)
{
    LinuxStart start = {0};
    start.count = count;
    start.words = words;
    start.environment = environment;
    // the vector of the kernel follows the environment, as the platform's _start reads it
    char **after = environment;
    while (*after != EMBED_NULL)
    {
        after += 1;
    }
    start.vector = (const unsigned long *)(after + 1);
    start.segments = (const void *)getauxval(AT_PHDR);
    start.segment_count = getauxval(AT_PHNUM);
    start.page_bytes = getauxval(AT_PAGESZ);
    start.hardware_caps = getauxval(AT_HWCAP);
    start.random = (const unsigned char *)getauxval(AT_RANDOM);
    start.vdso = (const void *)getauxval(AT_SYSINFO_EHDR);
    linux_start_set(&start);
    return linux_program_run(count, words);
}
