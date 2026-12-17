// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_sea.c: Node's single executable on macOS, where a node older than 25.5 needs postject, which impero does not
// run
#include "../../../../ui/cli/src/command_line/callback_cfg.h"
#include "../../../../ui/cli/src/messages/messages.h"
#include "../../../../ui/cli/src/programs/sea.h"

#if defined(__APPLE__)

int cli_sea_older_node(const CliSeaSystemCfg *args)
{
    const unsigned long long version[2] = {args->major, args->minor};
    cli_message_put(&(CliMessageCfg){.id = "sea.macos-needs-postject",
                                     .out = args->err_msg,
                                     .number_names = (const char *const[]){"major", "minor"},
                                     .numbers = version,
                                     .number_count = 2u});
    return 0;
}
#endif
