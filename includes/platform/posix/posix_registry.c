// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// posix_registry.c: only Windows has a registry. Here the PATH stays as impero found it at the start. A folder for
// the reader's PATH goes into their shell's profile instead
#include "../../system_calls/system_calls.h"
#include "../../messages/messages.h"
#include "memoria_operor/memoria_operor.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "../../pool/pool.h"

#if !defined(_WIN32)
int cli_registry_machine_path(const CliOutCtx *args)
{
    (void)args;
    return 0;
}

int cli_registry_user_value(const CliOutCapacityCtx *args)
{
    (void)args;
    return 0;
}

int cli_registry_set_user_value(const CliErrMsgNameCtx *args)
{
    cli_message_put(&(CliMessageCfg){.id = "registry.windows-only",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"name"},
                                     .values = &args->name,
                                     .count = 1u});
    return 0;
}

void cli_registry_announce(void)
{
    // this system has no registry that announces a change
}

void cli_registry_expand(const CliOutCtx *args)
{
    memor.cpy(&(MemoriaCfg){.dst = args->out,
                            .src = args->text,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES}) + 1u});
}
#endif
