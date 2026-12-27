// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_measured.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/text/measured.c
//
// Its cases come from the first suite test_text_walks.
//
// test_text_walks.c: the scans over the bytes of a text give the answer of a scan of one byte at a time. They do so
// from every position and over every length around the width of a lane and of a word. They read nothing past their
// bounds
#include "embed_types.h"
#include "includes/text/text.h"
#include "ui/cli/src/text/measured.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define WALK_BYTES 300u

static char s_text[WALK_BYTES + 1u];

// the text filled with a newline every `every` bytes, 0 for none. The scans of a word and of a lane turn on them
static void text_filled(unsigned int every)
{
    for (unsigned int at = 0u; at < WALK_BYTES; at += 1u)
    {
        s_text[at] = ((every != 0u) && ((at % every) == (every - 1u))) ? '\n' : ((at % 2u) != 0u) ? ' ' : 'x';
    }
    s_text[WALK_BYTES] = '\n';
}

void setUp(void)
{
    cli_unity_begun();
    text_filled(0u);
}

void tearDown(void)
{
}

void test_a_measured_line_counts_what_is_written_and_stores_none_of_it(void)
{
    char piece[8];
    VerbaLinea line;
    EMBED_CALL(cli_measured_piece.measure_begin, CliMeasuredPieceCfg, .line = &line, .piece = piece,
               .piece_size = EMBED_SIZEOF(piece));
    mmgr_line_put(&line, "twenty characters long!!");
    mmgr_line_put(&line, "x");
    TEST_ASSERT_TRUE(mmgr_line_ok(&line));
    TEST_ASSERT_EQUAL_UINT64(25ULL, EMBED_CALL(cli_measured_table.measure, CliMeasuredCfg, .line_read = &line));
}
