// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// main.c: the entry of r2d, its pool, and the text of a refusal. The words `bake <skeleton|game> <folder>` bake the
// sheets and open no window (r2d_bake.c). Each other word runs the program (r2d.c)
#include "console.h"
#include "r2d.h"

// The pool of r2d, the regions of the temporary tier among them. The editor keeps each page of the bake of its
// skeleton, and a large skeleton of Spine gives 1 GiB of pages. A bake after an edit makes its pages before the store
// gives back the last ones. Thus two bakes have to fit. The system gives a page only where r2d writes it
#define R2D_POOL_BYTES (3ULL << 30u)

// the pool of r2d, which takes no size and no setting of another program
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return R2D_POOL_BYTES - (unsigned long long)MMGR_CARCER_REGION_AREA;
}

void r2d_said(const R2dCfg *args)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = ERR_MSG_MAX_LEN);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = args->text, .length = length);
}

int r2d_refused(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    char text[PATH_MAX_LEN + ERR_MSG_MAX_LEN];
    VerbaLinea said = mmgr_line_over(text, EMBED_SIZEOF(text));
    command_line_message_put(
        &(MessageCfg){.id = "r2d.refused",
                      .out = &said,
                      .names = (const char *const[]){"path", "reason"},
                      .values = (const char *const[]){(r2d->relative != EMBED_NULL) ? r2d->relative : "", args->text},
                      .count = 2u});
    mmgr_line_ch(&said, '\n');
    const embed_word length = mmgr_line_finish(&said);
    EMBED_CALL(r2d_said, R2dCfg, .text = text);
    EMBED_CALL(r2d_console.put, R2dConsoleCfg, .text = text, .length = length);
    args->r2d->owed = 1;
    return 1;
}

int program_main(int word_count, char **words)
{
    (void)pool_made(POOL_BYTES);
    const R2dWordsCfg given = {word_count, words};
    if ((word_count >= 2) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .other = "bake", .cap = EMBED_SIZEOF("bake")))
    {
        return r2d_baked(&given);
    }
    if ((word_count >= 2) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .other = "export", .cap = EMBED_SIZEOF("export")))
    {
        return r2d_exported(&given);
    }
    if ((word_count >= 2) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .other = "pack", .cap = EMBED_SIZEOF("pack")))
    {
        return r2d_packed(&given);
    }
    if ((word_count >= 2) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = words[1], .other = "unpack", .cap = EMBED_SIZEOF("unpack")))
    {
        return r2d_unpacked(&given);
    }
    return r2d_ran(&given);
}
