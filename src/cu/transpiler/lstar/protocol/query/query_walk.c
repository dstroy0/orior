// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_walk.c: the program a walk of queries runs as, inside the cell
//
//     query_walk <qualifier> <from> <count> <stride> <turns> <word>
//
// The program reads every number as hexadecimal. It puts one query at each address from `from`, `stride` bytes apart,
// `count` of them. It passes one line for each address, after its answer, to the run of the process that started it.
// The record is QUERY_WALK_RECORD:
//
//     <address> <bit> <type>
//
// The program passes a line before it queries the next address. An address that ends the process ends it with every
// answer before it already passed. The cell reads from the last line where the walk stopped.
//
// `turns` is how many reads ADVANCES puts at an address after its first, before the address reads as one that does not
// advance. A counter that steps once for each clock interrupt is still between two reads far more often than not.
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "query_put.h"
#include "verba_scribo/verba_linea.h"

int program_main(int count_of_words, char **words)
{
    if (count_of_words != 7)
    {
        return 2;
    }
    // the program reads each as hexadecimal, and stores it at the width that the query carries
    const unsigned int qualifier =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[1], .end = EMBED_NULL, .base = 16);
    const unsigned long long from =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[2], .end = EMBED_NULL, .base = 16);
    const unsigned long long count =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[3], .end = EMBED_NULL, .base = 16);
    const unsigned long long stride =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[4], .end = EMBED_NULL, .base = 16);
    const unsigned long long turns =
        EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[5], .end = EMBED_NULL, .base = 16);
    const unsigned int word =
        (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = words[6], .end = EMBED_NULL, .base = 16);
    for (unsigned long long number = 0ULL; number < count; number += 1ULL)
    {
        Query query = {0};
        query.address = from + (number * stride);
        query.qualifier = qualifier;
        query.word = word;
        query.turns = turns;
        query_put(&query);
        // an address in hex and two numbers, each in the room of a 64-bit word's digits
        char text[64];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_hex(&line, query.address, 0u);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, query.bit, 0u);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, query.type, 0u);
        mmgr_line_ch(&line, '\n');
        if (qry_member_append(QUERY_WALK_RECORD, text, line.at, QRY_ORDINARY) == 0ULL)
        {
            return 3;
        }
    }
    return 0;
}
