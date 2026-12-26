// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// learn_words.c: the words of the command line of the learner (learn_words.h)
#include "learn_words.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"

int khw_learn_words_read(int count, char **word, KhwLearnWords *read)
{
    *read = (KhwLearnWords){.rounds = 1u, .enumerate = KHW_LEARN_NO_POSITION};
    int split = 0;
    while ((split < count) && (!EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[split],
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "--", .ci = EMBED_FALSE)))
    {
        split += 1;
    }
    if ((split < 7) || (split >= count) || ((count - split) < 2))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "orior_khw_learn <part> <path.khw> <layout> <mnemonics> <fields> <machine "
                                       "writer> [<rounds>] -- <carrier word>...");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    read->split = split;
    read->writer = (KhwVendorWriter){.part = word[1],
                                     .path = word[2],
                                     .layout = word[3],
                                     .mnemonics = word[4],
                                     .machine_writer = word[6]};
    read->fields = word[5];
    for (int at = 7; at < split; at += 1)
    {
        if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "--position", .ci = EMBED_FALSE)) &&
            ((at + 1) < split))
        {
            read->enumerate = (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = word[at + 1],
                                                       .end = NULL, .base = 10);
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--forms", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            read->forms = word[at + 1];
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--seeds", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            read->seeds = word[at + 1];
            at += 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--discover", .ci = EMBED_FALSE))
        {
            read->discover = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--turns", .ci = EMBED_FALSE))
        {
            read->turns = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--registers", .ci = EMBED_FALSE))
        {
            read->registers = 1;
        }
        else if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                            .other = "--costs", .ci = EMBED_FALSE))
        {
            read->costs = 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--stale", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            read->stale = word[at + 1];
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--late", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            read->late = word[at + 1];
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--branch", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            read->branch = word[at + 1];
            at += 1;
        }
        else if ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word[at], .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "--reach", .ci = EMBED_FALSE)) &&
                 ((at + 1) < split))
        {
            read->reaching = word[at + 1];
            at += 1;
        }
        else
        {
            read->rounds =
                (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = word[at], .end = NULL, .base = 10);
        }
    }
    return 1;
}
