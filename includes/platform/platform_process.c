// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_process.c: the entry of every program, which the platform owns. The process stage comes first: the entry
// places the pool of the program before program_main runs, and ends the stage after program_main returns. A program
// defines program_main and no main, and so no program can skip the order or run it in another order
#include "platform_internal.h"

// the bytes of the pool where the program declares none, the fewest that the platform places
EMBED_WEAK_ZERO(const unsigned long long, g_program_pool_bytes)

// The process stage around program_main: the pool placed, the words of the command line read, and the stage ended.
// The code of the process, or 1 where the platform could not place the pool
static int platform_staged(int count, char **words)
{
    if (platform_open(g_program_pool_bytes) == 0)
    {
        static const char refused[] = "  FAILED: the platform places the pool of the program\n";
        platform_terminal_write(1, refused, sizeof(refused) - 1u);
        return 1;
    }
    char **const arguments = (words != NULL) ? words : platform_arguments_read(&count);
    platform_initializers_run();
    const int code = program_main(count, arguments);
    platform_close();
    return code;
}

#if defined(_WIN32)
// The entry of the image that the linker takes, with no C runtime before it. The system gives it no words, and the
// platform reads the command line itself
#pragma comment(linker, "/ENTRY:platform_entry")
int platform_entry(void)
{
    platform_process_exited(platform_staged(0, NULL));
    return 0;
}
#else
int main(int argc, char **argv)
{
    return platform_staged(argc, argv);
}
#endif
