// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_symbols_score.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/code/symbols_score.c
//
// Its cases come from the first suite test_symbols.
//
// test_symbols.c: Python's, Rust's, scripts', C's and the other languages' declarations are read; scores rank the name
// itself first; a first reading reports how far it has gone and a stop stores what it read; the tree is read and a file
// read again once it changes; a call's signature is read from the tree; a name's definition in effect is found through
// includes, conditions and the compilation database's defines; a slice is cut for a view; and a name's usages,
// definition, completions, hints, spans, bracket pair and call hierarchy are read
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "ui/cli/src/code/symbols_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the score `query` assigns `name`, -1 where it does not name it
static long long score_of(const char *query, const char *name)
{
    long long points = 0LL;
    return EMBED_CALL(symbols_query.score, SymbolsQueryCfg, .query = query, .name = name,
                      .name_length = CLI_UNITY_LENGTH(name), .points = &points)
               ? points
               : -1LL;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_scores_rank_the_name_itself_first(void)
{
    const long long exact = score_of("paint", "paint");
    const long long begins = score_of("paint", "paintStrip");
    const long long contains = score_of("paint", "repaint");
    const long long initials = score_of("gtf", "go_to_file");
    const long long characters = score_of("pnt", "paint");
    TEST_ASSERT_GREATER_THAN_INT64(begins, exact);
    TEST_ASSERT_GREATER_THAN_INT64(contains, begins);
    TEST_ASSERT_GREATER_THAN_INT64(initials, contains);
    TEST_ASSERT_GREATER_THAN_INT64(characters, initials);
}

void test_a_words_start_ranks_over_characters(void)
{
    TEST_ASSERT_GREATER_THAN_INT64(score_of("pnt", "paint"), score_of("gtf", "goToFile"));
}

void test_a_query_that_names_none_does_not_answer(void)
{
    TEST_ASSERT_EQUAL_INT64(-1LL, score_of("xyz", "paint"));
}
