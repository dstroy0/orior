// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spawn_lines.c: a started process's pipe, read until it ends and cut into lines. Each line goes on as it is whole. On
// every platform this goes through the platform's own read
#include "../../../../includes/program/command_line/command_line_base.h"

// the bytes a read of the pipe takes at a time
#define SPAWN_LINES_PIECE 4096ULL

void spawn_lines_read(const SpawnLinesCtx *args)
{
    char piece[SPAWN_LINES_PIECE];
    unsigned long long used = 0ULL;
    for (;;)
    {
        const unsigned long long count =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                       .pipe_handle = args->pipe_handle, .piece = piece, .capacity = EMBED_SIZEOF(piece));
        if (count == 0ULL)
        {
            break;
        }
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            if ((piece[at] == '\n') || (used == args->capacity))
            {
                args->each(args->context, args->line, used);
                used = 0ULL;
            }
            if (piece[at] != '\n')
            {
                args->line[used] = piece[at];
                used += 1ULL;
            }
        }
    }
    if (used > 0ULL)
    {
        args->each(args->context, args->line, used);
    }
}
