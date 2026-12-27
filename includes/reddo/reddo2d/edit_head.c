// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_head.c: a statement of the head of a skeleton with one name, as `images` and `audio` are. The new statement
// takes the place of the first one with its word, and an empty name takes that statement out. A text with no such
// statement takes it after the statement `skeleton`
#include "edit_internal.h"

#include "memoria_operor/memoria_operor.h"

int reddo2d_edit_head_put(const Reddo2dEditCfg *args)
{
    unsigned int own = 0u;
    unsigned int named = 0u;
    unsigned int number = 0u;
    StatementLine statement = {0};
    StatementLine head = {0};
    for (unsigned int at = 0u; at < args->length;)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        number += 1u;
        if ((own == 0u) && statement_begins(line, args->key_word))
        {
            own = number;
            statement = line;
        }
        if ((named == 0u) && statement_begins(line, "skeleton"))
        {
            named = number;
            head = line;
        }
        at = line.next;
    }
    const int takes = args->value_word[0] != '\0';
    if ((own == 0u) && ((named == 0u) || !takes))
    {
        return 0;
    }
    if (own == 0u)
    {
        (void)mmgr_line_put_n(args->out, head.text, head.length);
        mmgr_line_ch(args->out, '\n');
    }
    if (takes)
    {
        const embed_word from = args->out->at;
        mmgr_line_put(args->out, args->key_word);
        mmgr_line_ch(args->out, ' ');
        statement_name_put(args->out, args->value_word);
        const embed_word bytes = args->out->at - from;
        // a statement that has the name already does not change
        if ((own != 0u) && mmgr_line_ok(args->out) && (bytes == statement.length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = statement.text, .other = args->out->out + from, .bytes = bytes) ==
             0))
        {
            return 0;
        }
        mmgr_line_ch(args->out, '\n');
    }
    args->lines_out[0] = (own != 0u) ? own : named;
    args->lines_out[1] = args->lines_out[0] + 1u;
    return mmgr_line_ok(args->out) != EMBED_FALSE;
}
