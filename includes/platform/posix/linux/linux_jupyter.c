// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_jupyter.c: the reader's Jupyter data on Linux, under XDG's data folder, or under ~/.local/share where XDG
// names none
#include "../../../base/system_calls/query_calls.h"
#include "../../../base/system_calls/system_calls.h"
#include "../../../develop/jupyter/jupyter_calls.h"

#if defined(__linux__)

unsigned int jupyter_reader_folders(const JupyterSystemCtx *args)
{
    char home[PATH_MAX_LEN];
    char under[PATH_MAX_LEN];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "XDG_DATA_HOME",
                   .value_out = home, .capacity = EMBED_SIZEOF(home)))
    {
        return EMBED_CALL(jupyter_system.folder_append, JupyterSystemCtx, .folders = args->folders,
                          .count = args->count, .folder = home, .name = "jupyter");
    }
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "HOME", .value_out = home,
                    .capacity = EMBED_SIZEOF(home)))
    {
        return args->count;
    }
    char local[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = home, .relative = ".local", .joined = local);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = local, .relative = "share", .joined = under);
    return EMBED_CALL(jupyter_system.folder_append, JupyterSystemCtx, .folders = args->folders, .count = args->count,
                      .folder = under, .name = "jupyter");
}
#endif
