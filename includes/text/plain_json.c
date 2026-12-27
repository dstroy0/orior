// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plain_json.c: the walk that takes the comments and the last commas out of a JSON text (plain_json.h)
#include "plain_json.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "text.h"

void text_plain_json(const TextPlainJsonCfg *args)
{
    unsigned long long at = 0ULL;
    int in_string = 0;
    while (at < args->size)
    {
        const char character = args->text[at];
        if (in_string)
        {
            mmgr_line_ch(args->plain, character);
            if ((character == '\\') && ((at + 1ULL) < args->size))
            {
                mmgr_line_ch(args->plain, args->text[at + 1u]);
                at += 2ULL;
                continue;
            }
            in_string = character != '"';
            at += 1ULL;
        }
        else if (character == '"')
        {
            in_string = 1;
            mmgr_line_ch(args->plain, character);
            at += 1ULL;
        }
        else if ((character == '/') && ((at + 1ULL) < args->size) && (args->text[at + 1u] == '/'))
        {
            at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text, .at = at,
                            .size = args->size, .set = "\n");
        }
        else if ((character == '/') && ((at + 1ULL) < args->size) && (args->text[at + 1u] == '*'))
        {
            at += 2ULL;
            const unsigned long long closed =
                EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = args->text, .at = at,
                           .size = args->size, .first = '*', .second = '/');
            if (closed < args->size)
            {
                at = closed;
            }
            else if (at <= (args->size - 1ULL))
            {
                at = args->size - 1ULL;
            }
            at += 2ULL;
        }
        else if (character == ',')
        {
            const unsigned long long next =
                (at + 1ULL) +
                cellul.span(&(CatenaFinitaCfg){.src = args->text + at + 1ULL,
                                               .cap = (args->size > at + 1ULL) ? (args->size - at - 1ULL) : 0ULL,
                                               .other = TEXT_WHITE});
            if ((next >= args->size) || ((args->text[next] != ']') && (args->text[next] != '}')))
            {
                mmgr_line_ch(args->plain, character);
            }
            at += 1ULL;
        }
        else
        {
            mmgr_line_ch(args->plain, character);
            at += 1ULL;
        }
    }
}
