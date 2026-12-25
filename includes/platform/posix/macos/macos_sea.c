// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_sea.c: Node's single executable on macOS, where a node older than 25.5 needs postject, which the program does
// not run
#include "../../../base/callback_cfg/callback_cfg.h"
#include "../../../develop/sea/sea.h"
#include "../../../text/messages/messages.h"

#if defined(__APPLE__)

int sea_older_node(const SeaSystemCfg *args)
{
    const unsigned long long version[2] = {args->major, args->minor};
    command_line_message_put(&(MessageCfg){.id = "sea.macos-needs-postject",
                                           .out = args->err_msg,
                                           .number_names = (const char *const[]){"major", "minor"},
                                           .numbers = version,
                                           .number_count = 2u});
    return 0;
}
#endif
