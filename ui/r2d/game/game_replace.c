// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_replace.c: one replace of a span of the text of a game (game_replace.h)
#include "game_replace.h"

int game_replace_sent(const GameReplaceCfg *args)
{
    const GameReplace *const replace = args->replace;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = args->each,
                     .context = args->context);
    if (!replace->ready)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = replace->put,
                                .length = replace->length,
                                .from = {replace->from_line, replace->from_column},
                                .to = {replace->to_line, replace->to_column},
                                .drag = args->drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &replaced,
                      .err_msg = &err_msg) != 0;
}
