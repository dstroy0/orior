// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_tessera_run.c: tessera_run on POSIX: the interrupts left to the command, the processors named, the records
// and the life of the parent. The command's start, its time and its end are the platform's (platform.h)
#include "../../compute/engine/engine_tessera_run/engine_tessera_run_calls.h"
#include "../platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "posix_kernel.h"

#if !(defined(_WIN32))

void run_unmeasured_noted(void)
{
    // the note names a job object, which only Windows has, and so POSIX notes nothing
}

void run_interrupts_passed(void)
{
    // an interrupt or a hangup from the terminal reaches the command, which ends. This process waits for it, then
    // releases its job or writes its last record
    (void)platform_signal_handled(KERNEL_SIGINT, KERNEL_SIG_IGN);
    (void)platform_signal_handled(KERNEL_SIGQUIT, KERNEL_SIG_IGN);
    (void)platform_signal_handled(KERNEL_SIGHUP, KERNEL_SIG_IGN);
}

int run_processors_named(unsigned long long processors)
{
    char text[24];
    VerbaLinea formed_line_1 = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_decimal(&formed_line_1, processors, 1u);
    (void)mmgr_line_finish(&formed_line_1);
    const int written = (int)formed_line_1.at;
    return (written > 0) && platform_environment_set("TESSERA_RUN_PROCESSORS", text);
}

// the parent's record, locked for this process's life and let go with it: how its child finds that it lives. The
// descriptor closes on exec: no child takes the lock with it
int run_record_make(RunChannel *channel, const char *path)
{
    channel->record = kernel_open(path, KERNEL_O_WRONLY | KERNEL_O_CREAT | KERNEL_O_TRUNC | KERNEL_O_CLOEXEC, 0644);
    if (channel->record < 0)
    {
        return 0;
    }
    if (kernel_flock(channel->record, KERNEL_LOCK_EX | KERNEL_LOCK_NB) != 0)
    {
        kernel_close(channel->record);
        return 0;
    }
    return 1;
}

// one signature serves the implementation of each platform, and so this one keeps the type the others take
void run_record_put(RunChannel *channel, const char *line, embed_word length) // NOSONAR
{
    const kernel_ssize written = kernel_pwrite(channel->record, line, length, 0);
    (void)written;
}

// one signature serves the implementation of each platform, and so this one keeps the type the others take
void run_record_close(RunChannel *channel) // NOSONAR
{
    kernel_close(channel->record);
}

// 1 while the parent lives. A Windows parent (this child runs in WSL) shares its record only for reading, and an open
// for writing errors while it lives. A Linux parent takes a lock on it. The parent lets either go when it ends
int run_parent_alive(const char *parent)
{
    const int opened = kernel_open(parent, KERNEL_O_WRONLY | KERNEL_O_CLOEXEC, 0u);
    if (opened < 0)
    {
        return kernel_error_last() != KERNEL_ENOENT;
    }
    const int locked = kernel_flock(opened, KERNEL_LOCK_EX | KERNEL_LOCK_NB) == 0;
    kernel_close(opened);
    return !locked;
}
#endif
