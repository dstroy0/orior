// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_jupyter.c: a Jupyter kernel on Windows. Its data is under APPDATA and PROGRAMDATA, and an environment's
// python is at the environment's top. An event the kernel inherits interrupts it, and its own children end before it
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../develop/jupyter/jupyter_calls.h"
#include "../../text/messages/messages.h"

#if defined(_WIN32)

unsigned int jupyter_reader_folders(const JupyterSystemCtx *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "APPDATA", .value_out = home,
                    .capacity = EMBED_SIZEOF(home)))
    {
        return args->count;
    }
    return EMBED_CALL(jupyter_system.folder_append, JupyterSystemCtx, .folders = args->folders, .count = args->count,
                      .folder = home, .name = "jupyter");
}

unsigned int jupyter_shared_folders(const JupyterSystemCtx *args)
{
    char shared[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PROGRAMDATA",
                    .value_out = shared, .capacity = EMBED_SIZEOF(shared)))
    {
        return args->count;
    }
    return EMBED_CALL(jupyter_system.folder_append, JupyterSystemCtx, .folders = args->folders, .count = args->count,
                      .folder = shared, .name = "jupyter");
}

void jupyter_status(const JupyterSystemCtx *args)
{
    char code[24];
    VerbaLinea code_line = {code, EMBED_SIZEOF(code), 0ULL};
    mmgr_line_decimal_signed(&code_line, args->code);
    const char *const shown = (mmgr_line_finish(&code_line) != 0ULL) ? code : "";
    command_line_message_put(&(MessageCfg){.id = "jupyter.exit-code",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"code"},
                                           .values = &shown,
                                           .count = 1u});
}

const char *jupyter_env_python(void)
{
    return "python.exe";
}

// the event the kernel inherits, its number in JPY_INTERRUPT_EVENT
unsigned int jupyter_interrupt_setting(const JupyterSystemCtx *args)
{
    JupyterKernel *const kernel = args->kernel;
    kernel->interrupt_event = event_inheritable();
    VerbaLinea number = {kernel->event_number, EMBED_SIZEOF(kernel->event_number), 0ULL};
    mmgr_line_decimal(&number, kernel->interrupt_event, 1u);
    mmgr_line_finish(&number);
    kernel->settings[args->count] = (PlatformSetting){"JPY_INTERRUPT_EVENT", kernel->event_number};
    return args->count + 1u;
}

// the kernel's whole tree, as a kernel's own children would outlive it
void jupyter_children_end(const JupyterSystemCtx *args)
{
    EMBED_CALL(id_internal.spawn_tree_end, IdCtx, .id_u64 = args->kernel->spawned.id);
}

int jupyter_kernel_interrupt(const JupyterSystemCtx *args)
{
    if (!EMBED_CALL(event_internal.event_set, EventCtx, .event = args->kernel->interrupt_event))
    {
        mmgr_line_put(args->err_msg, command_line_message("jupyter.interrupt-failed"));
        return 0;
    }
    return 1;
}
#endif
