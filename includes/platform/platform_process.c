// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_process.c: the entry of every program, which the platform owns. The process stage comes first: the entry
// places the pool of the program before program_main runs, and ends the stage after program_main returns. A program
// defines program_main and no main, and so no program can skip the order or run it in another order
#include "platform_internal.h"
#if defined(__linux__)
#include "posix/linux/linux_runtime.h"
#endif
#if !defined(_WIN32)
#include "posix/posix_kernel.h"
#endif

// the bytes of the pool where no library of the program defines a call of its own: 0, the fewest that the platform
// places
EMBED_WEAK_DEFAULT(library_pool_bytes)
EMBED_WEAK unsigned long long EMBED_WEAK_NAME(library_pool_bytes)(void)
{
    return 0ULL;
}

// the bytes of the pool where the program defines no call of its own: those of its library
EMBED_WEAK_DEFAULT(program_pool_bytes)
EMBED_WEAK unsigned long long EMBED_WEAK_NAME(program_pool_bytes)(int count, char **words)
{
    (void)count;
    (void)words;
    return library_pool_bytes();
}

// The process stage around program_main: the pool placed, the words of the command line read, and the stage ended.
// The code of the process, or 1 where the platform could not place the pool
static int platform_staged(int count, char **words)
{
    // the words come first: a program can size its pool by a word of its command line
    char **const arguments = (words != EMBED_NULL) ? words : platform_arguments_read(&count);
    if (platform_open(program_pool_bytes(count, arguments)) == 0)
    {
        static const char refused[] = "  FAILED: the platform places the pool of the program\n";
        platform_terminal_write(1, refused, EMBED_SIZEOF(refused) - 1u);
        return 1;
    }
    const int code = program_main(count, arguments);
    platform_close();
    return code;
}

#if defined(_WIN32)
// The entry that the C runtime calls. Its words are in the code page of the system, and so the platform reads the
// command line itself as UTF-8
int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    return platform_staged(0, EMBED_NULL);
}
#elif defined(__linux__)
// The program that the entry of the image runs with no C library before it. The kernel gave its words and its
// environment on the stack of the start (linux_runtime.c)
int linux_program_run(int count, char **words)
{
    kernel_environment_started(linux_start()->environment);
    return platform_staged(count, words);
}
#else
// the entry that the loader of the system calls, with the words and the environment of the process
int main(int argc, char **argv, char **environment)
{
    kernel_environment_started(environment);
    return platform_staged(argc, argv);
}
#endif
