// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_jupyter.c: a Jupyter kernel on the POSIX systems. Its shared data is under /usr/local/share and /usr/share, an
// environment's python is in its bin, and a signal interrupts the kernel. The reader's own data is where each system
// keeps it (linux/linux_jupyter.c, macos/macos_jupyter.c)
#include "../../base/system_calls/system_calls.h"
#include "../../develop/jupyter/jupyter_calls.h"
#include "../../text/messages/messages.h"

#if !defined(_WIN32)

unsigned int jupyter_shared_folders(const JupyterSystemCtx *args)
{
    const unsigned int count = EMBED_CALL(jupyter_system.folder_append, JupyterSystemCtx, .folders = args->folders,
                                          .count = args->count, .folder = "/usr/local/share", .name = "jupyter");
    return EMBED_CALL(jupyter_system.folder_append, JupyterSystemCtx, .folders = args->folders, .count = count,
                      .folder = "/usr/share", .name = "jupyter");
}

void jupyter_status(const JupyterSystemCtx *args)
{
    if (args->code < 0LL)
    {
        mmgr_line_put(args->err_msg, command_line_message("jupyter.signal"));
        return;
    }
    // the code is 0 or above here
    const unsigned long long code = (unsigned long long)args->code;
    command_line_message_put(&(MessageCfg){.id = "jupyter.exit-status",
                                           .out = args->err_msg,
                                           .number_names = (const char *const[]){"code"},
                                           .numbers = &code,
                                           .number_count = 1u});
}

const char *jupyter_env_python(void)
{
    return "bin/python3";
}

unsigned int jupyter_interrupt_setting(const JupyterSystemCtx *args)
{
    // a signal interrupts the kernel, and no event goes to it
    return args->count;
}

void jupyter_children_end(const JupyterSystemCtx *args)
{
    // the kill that follows ends the kernel's process alone
    (void)args;
}

int jupyter_kernel_interrupt(const JupyterSystemCtx *args)
{
    // the call ignores what kill reports of the signal, as the reader learns of no failure of it
    (void)EMBED_CALL(cols_internal.spawn_interrupt, ColsCtx, .spawned_read = &args->kernel->spawned);
    return 1;
}
#endif
