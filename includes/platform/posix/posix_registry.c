// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_registry.c: only Windows has a registry. Here the PATH stays as the program found it at the start. A folder for
// the reader's PATH goes into their shell's profile instead
#include "../../base/pool/pool.h"
#include "../../base/system_calls/system_calls.h"
#include "../../text/messages/messages.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#if !defined(_WIN32)
int command_line_registry_machine_path(const OutCtx *args)
{
    (void)args;
    return 0;
}

int command_line_registry_user_value(const OutCapacityCtx *args)
{
    (void)args;
    return 0;
}

int command_line_registry_set_user_value(const ErrMsgNameCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "registry.windows-only",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"name"},
                                           .values = &args->name,
                                           .count = 1u});
    return 0;
}

void registry_announce(void)
{
    // this system has no registry that announces a change
}

void command_line_registry_expand(const OutCtx *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->out,
                            .src = args->text,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1u});
}
#endif
