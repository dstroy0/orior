// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// structure.h: compare by structure (cli_structure.c, structure_compare.c). The call sets two texts side by side by
// their tokens, the names, numbers, strings and signs of the code, and not by their characters. White space and line
// breaks between tokens are layout. A line whose tokens did not change counts as reshaped. It does not count as
// changed.
//
// The call compares the lines first, each as the tokens that it contains. A line taken out in one place and put in at
// another with the same tokens, two of them at least, counts as moved. Then the call compares what remains of each
// change token by token. A name that changed to one other name everywhere that it changed counts as renamed. The call
// counts every other token as taken out or put in. Past three thousand edits, at either step, the two texts read as too
// far apart
#ifndef STRUCTURE_H
#define STRUCTURE_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliStructureCfg CliStructureCfg;

// What a line, or a token of it, is: the same in both texts, changed, moved, reshaped, or changed only by names renamed
enum
{
    CLI_SAME,
    CLI_CHANGED,
    CLI_MOVED,
    CLI_RESHAPED,
    CLI_RENAMED
};

struct CliStructureCfg
{
    const char *then;
    unsigned long long then_size;
    const char *now;
    unsigned long long now_size;
    VerbaLinea *out;
};

#endif
