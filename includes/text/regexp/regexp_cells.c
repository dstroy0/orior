// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// regexp_cells.c: the cells of the regular expressions in the CLI, from the CLI's own pool on the temporary tier.
// They are under the owner of the CLI's text (includes/text/regexp/regexp_base.h)
#include "../../base/pool/pool.h"
#include "regexp_base.h"

void *regexp_cell_taken(unsigned long long bytes)
{
    // a read's or a match's cell is far below what an embed_word counts
    return g_platform_guard->temporary_buf_alloc((embed_word)bytes, g_text_owner);
}

void regexp_cell_released(void *cell)
{
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_text_owner);
    }
}
