// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_fuzzy.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_fuzzy.c
//
// Its cases come from the first suites test_files and test_files_rank.
//
// test_files.c: a paste copies or moves and writes over nothing. A file and a folder go to a tree on another machine
// a part at a time. A file and a folder that come in arrive whole, and each file reports its end. A tree in a folder
// that its repository ignores lists its files from the disk. Git tracks a file in a folder that starts after git's
// view, and not one in an ignored folder
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/files_search_hits.h"
#include "ui/cli/src/text/base64.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static void files_set_up(void)
{
    cli_unity_begun();
}

static void files_tear_down(void)
{
    cli_tree_forgotten();
}

void test_a_fuzzy_match_scores_the_querys_characters_found_in_their_order(void)
{
    unsigned int required[8];
    unsigned int displayed[16];
    unsigned int lower[16];
    unsigned int latest[8];
    unsigned int hits[8];
    double score = 0.0;
    unsigned int hit_count = 0u;
    const unsigned int requested = EMBED_CALL(cli_files_query_characters.want, CliFilesQueryLettersCfg, .query = "ab",
                                              .characters = required, .capacity = 8u);
    TEST_ASSERT_EQUAL_UINT(2u, requested);
    const unsigned int count = EMBED_CALL(cli_files_text.characters, CliFilesTextCfg, .text = "xAyb", .capacity = 16u,
                                          .displayed = displayed, .lower = lower);
    TEST_ASSERT_EQUAL_UINT(4u, count);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_count.fuzzy_matches, CliFilesCountCfg, .count = count, .score = &score,
                                .hits = hits, .required = required, .requested_count = requested,
                                .displayed_read = displayed, .lower_read = lower, .latest = latest,
                                .hit_count = &hit_count));
    TEST_ASSERT_EQUAL_UINT(2u, hit_count);
    TEST_ASSERT_EQUAL_UINT(1u, hits[0]);
    TEST_ASSERT_EQUAL_UINT(3u, hits[1]);
    TEST_ASSERT_TRUE(score > 0.0);
    const unsigned int reversed = EMBED_CALL(cli_files_query_characters.want, CliFilesQueryLettersCfg, .query = "ba",
                                             .characters = required, .capacity = 8u);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_count.fuzzy_matches, CliFilesCountCfg, .count = count, .score = &score,
                                 .hits = hits, .required = required, .requested_count = reversed,
                                 .displayed_read = displayed, .lower_read = lower, .latest = latest,
                                 .hit_count = &hit_count));
}

// ---- the cases of the first suite test_files_rank ----

static char s_error[1024];

static VerbaLinea s_err_msg;

static unsigned int s_hits[CLI_FUZZY_CHARACTERS];

// `query` matches `text` past `from` with the hits `required`
static void assert_hits(const char *required, const char *query, const char *text, unsigned long long from)
{
    double score = 0.0;
    unsigned int count = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_query.fuzzy, CliFilesQueryCfg, .query = query, .text = text, .from_u64 = from,
                                .score = &score, .hits = s_hits, .count_pointer = &count,
                                .owner = g_cli_files_views_owner));
    char hits[256];
    VerbaLinea line = {hits, sizeof(hits), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "," : "");
        mmgr_line_decimal(&line, s_hits[at], 1u);
    }
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(required, hits);
}

// `query` matches `text` past `from` with the score `required`
static void assert_score(double required, const char *query, const char *text, unsigned long long from)
{
    double score = 0.0;
    unsigned int count = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_query.fuzzy, CliFilesQueryCfg, .query = query, .text = text, .from_u64 = from,
                                .score = &score, .hits = s_hits, .count_pointer = &count,
                                .owner = g_cli_files_views_owner));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, required, score);
}

// `query` does not match `text` past `from`
static void assert_no_fuzzy_match(const char *query, const char *text, unsigned long long from)
{
    double score = 0.0;
    unsigned int count = 0u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_query.fuzzy, CliFilesQueryCfg, .query = query, .text = text,
                                 .from_u64 = from, .score = &score, .hits = s_hits, .count_pointer = &count,
                                 .owner = g_cli_files_views_owner));
}

static void files_rank_set_up(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
}

static void files_rank_tear_down(void)
{
}

void test_a_typed_name_matches_its_characters_in_the_name(void)
{
    assert_hits("11,12,13,14", "edit", "src/ui/src/edit.js", 11ULL);
}

void test_a_name_without_the_characters_does_not_match(void)
{
    assert_no_fuzzy_match("xyz", "src/ui/src/edit.js", 11ULL);
}

void test_an_empty_query_matches_with_no_hits(void)
{
    assert_hits("", "", "a.rs", 0ULL);
}

void test_each_score_is_the_palettes_own(void)
{
    assert_score(42.2, "view", "src/ui/src/editor/view.js", 18ULL);
    assert_score(42.34, "edit", "src/ui/src/edit.js", 11ULL);
}

void test_a_match_too_torn_is_no_match(void)
{
    assert_no_fuzzy_match("view", "src/vendor/item/eventwatch.js", 21ULL);
}

void test_a_query_torn_into_too_many_pieces_is_no_match(void)
{
    assert_no_fuzzy_match("abcd", "a/x/b/x/c/x/d", 12ULL);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_files[] = {"test_a_fuzzy_match_scores_the_querys_characters_found_in_their_order",
                                              NULL};
static const char *const s_fixture_files_rank[] = {"test_a_typed_name_matches_its_characters_in_the_name",
                                                   "test_a_name_without_the_characters_does_not_match",
                                                   "test_an_empty_query_matches_with_no_hits",
                                                   "test_each_score_is_the_palettes_own",
                                                   "test_a_match_too_torn_is_no_match",
                                                   "test_a_query_torn_into_too_many_pieces_is_no_match",
                                                   NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_files))
    {
        files_set_up();
    }
    if (fixture_holds(s_fixture_files_rank))
    {
        files_rank_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_files))
    {
        files_tear_down();
    }
    if (fixture_holds(s_fixture_files_rank))
    {
        files_rank_tear_down();
    }
}
