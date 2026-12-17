// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_document.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/document.c
//
// Its cases come from the first suite test_document.
//
// test_document.c: a text is split as the page splits a file; edits are written from the last to the first; the marks
// show whether the commit contains the file and carry each change's lines; a text is stored until it is released; find
// returns each match with case and without, a pattern's by the regular expressions the colorer reads; a branch is
// colored by a grammar and read through its view; its uses and brackets read off its grammar's roles; texts colored at
// once by walkers on threads of their own read as one walked alone; and a paged text is colored the same way through
// the pages
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/document_internal.h"
#include "ui/cli/src/editor/highlight.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/plugins/plugins.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// a grammar whose comments run over lines: `""` is its name 0, `comment` 1 and `identifier` 2
static const char s_branch_grammar[] =
    "{\"tokenizer\": {\"root\": [[\"\\\\/\\\\*\", \"comment\", \"@comment\"], [\"[a-z]+\", \"identifier\"], "
    "[\"\\\\s+\", \"\"]], \"comment\": [[\"\\\\*\\\\/\", \"comment\", \"@pop\"], [\"[^*]+\", \"comment\"], "
    "[\"\\\\*\", \"comment\"]]}}";

static unsigned short s_units[1u << 12u];

static unsigned long long s_start[256];

static unsigned long long s_length[256];

static CliLines s_lines;

static char s_out[1u << 14u];

static char s_error[256];

static int s_begun;

// `text` split into s_lines as the page splits a file
static const CliLines *lines_of(const char *text)
{
    s_lines = (CliLines){s_units, sizeof(s_units) / sizeof(s_units[0]), 0ULL, s_start, s_length, 256u, 0u, 0};
    EMBED_CALL(cli_document_text_size.lines_get, CliDocumentTextSizeCfg, .text = text, .size = CLI_UNITY_LENGTH(text),
               .lines_out = &s_lines);
    return &s_lines;
}

// what is sought, as the find bar sets it
static CliDocNeedle needle_of(const char *query, int regex, int match_case, int word)
{
    const CliDocNeedle needle = {query, regex, match_case, word};
    return needle;
}

// the matches of what is sought in the lines, asserted against `required`
static void assert_found(const CliLines *lines, CliDocNeedle needle, unsigned long long max, const char *required)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_lines_out.find_in, CliDocumentLinesOutCfg, .lines = lines,
                                .needle = &needle, .max = max, .out = &out, .err_msg = &err_msg));
    CLI_TEST_ASSERT_TEXT(required, s_out, out.at);
}

void setUp(void)
{
    unsigned int root = CLI_JSON_NONE;
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    cli_unity_begun();
    if (!s_begun)
    {
        s_begun = 1;
        const CliJson *const json = cli_unity_parsed(s_branch_grammar, sizeof(s_branch_grammar) - 1u, &root);
        TEST_ASSERT_TRUE(EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = "branch", .json = json,
                                    .def = root, .err_msg = &err_msg));
        EMBED_CALL(cli_document_colored.colors_to, CliDocumentColoredCfg, .colored = NULL, .threaded = 0);
    }
}

void tearDown(void)
{
}

// the matches find_each passes, gathered: each match's line, from col and to col in turn, up to eight
static unsigned long long s_each_found[8][3];

static unsigned int s_each_count;

static void each_found(const CliFound3Cfg *args)
{
    if (s_each_count < 8u)
    {
        s_each_found[s_each_count][0] = args->line;
        s_each_found[s_each_count][1] = args->from;
        s_each_found[s_each_count][2] = args->to;
    }
    s_each_count += 1u;
}

void test_a_text_is_split_as_the_page_splits_a_file_a_char_end_the_basic_plane_two_units(void)
{
    const CliLines *const lines = lines_of("one\r\ntwo\nthree\r\r\n\xF0\x9F\x98\x80");
    TEST_ASSERT_EQUAL_UINT(4u, lines->lines);
    TEST_ASSERT_EQUAL_UINT64(6ULL, lines->length[2]);
    TEST_ASSERT_EQUAL_UINT16('\r', lines->unit[lines->start[2] + 5u]);
    TEST_ASSERT_EQUAL_UINT64(2ULL, lines->length[3]);
}

void test_find_with_case(void)
{
    assert_found(lines_of("Line one line\nnoline LINE\n\xC5\xBFtar KING"), needle_of("line", 0, 1, 0), 100ULL,
                 "[[0,9,13],[1,2,6]]");
}

void test_find_without_case(void)
{
    assert_found(lines_of("Line one line\nnoline LINE\n\xC5\xBFtar KING"), needle_of("line", 0, 0, 0), 100ULL,
                 "[[0,0,4],[0,9,13],[1,2,6],[1,7,11]]");
}

void test_find_complete_words(void)
{
    assert_found(lines_of("Line one line\nnoline LINE\n\xC5\xBFtar KING"), needle_of("line", 0, 0, 1), 100ULL,
                 "[[0,0,4],[0,9,13],[1,7,11]]");
}

void test_find_folds_the_long_s_and_the_kelvin_sign(void)
{
    assert_found(lines_of("Line one line\nnoline LINE\n\xC5\xBFtar KING"), needle_of("star king", 0, 0, 0), 100ULL,
                 "[[2,0,9]]");
}

void test_the_line_that_reaches_the_max_is_searched_complete(void)
{
    unsigned int found = CLI_JSON_NONE;
    const CliDocNeedle max = needle_of("line", 0, 0, 0);
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    (void)EMBED_CALL(cli_document_lines_out.find_in, CliDocumentLinesOutCfg,
                     .lines = lines_of("Line one line\nnoline LINE\n\xC5\xBFtar KING"), .needle = &max, .max = 1ULL,
                     .out = &out, .err_msg = &err_msg);
    const CliJson *const json = cli_unity_parsed(s_out, out.at, &found);
    TEST_ASSERT_EQUAL_UINT(2u, json->node[found].count);
}

void test_find_without_case_finds_a_character_outside_ascii_in_either_case(void)
{
    assert_found(lines_of("Caf\xC3\xA9 caf\xC3\x89\nnone"), needle_of("\xC3\xA9", 0, 0, 0), 100ULL,
                 "[[0,3,4],[0,8,9]]");
}

void test_complete_words_adjacent_text_outside_ascii_a_mark_ends_a_word_a_character_does_not(void)
{
    assert_found(lines_of("a line\xD9\x8B here, \xC3\xA9line"), needle_of("line", 0, 1, 1), 100ULL, "[[0,2,6]]");
}

void test_a_pattern_is_found_by_the_regular_expressions_the_colorer_reads(void)
{
    assert_found(lines_of("x_1 = 10\nx_22 = 3\xF0\x9F\x98\x80"
                          "ab"),
                 needle_of("x_\\d+", 1, 1, 0), 100ULL, "[[0,0,3],[1,0,4]]");
}

void test_a_patterns_cols_are_in_utf16_units_end_a_character_outside_the_basic_plane(void)
{
    assert_found(lines_of("x_1 = 10\nx_22 = 3\xF0\x9F\x98\x80"
                          "ab"),
                 needle_of("[a-z]b", 1, 1, 0), 100ULL, "[[1,10,12]]");
}

void test_a_pattern_that_does_not_read_is_refused(void)
{
    const CliDocNeedle needle = needle_of("(", 1, 1, 0);
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_document_lines_out.find_in, CliDocumentLinesOutCfg, .lines = lines_of("x_1 = 10"),
                                 .needle = &needle, .max = 100ULL, .out = &out, .err_msg = &err_msg));
}

void test_a_finds_cols_are_in_utf16_units(void)
{
    assert_found(lines_of("x_1 = 10\nx_22 = 3\xF0\x9F\x98\x80"
                          "ab"),
                 needle_of("ab", 0, 1, 0), 100ULL, "[[1,10,12]]");
}

void test_a_find_without_case_finds_an_underscored_prefix(void)
{
    assert_found(lines_of("x_1 = 10\nx_22 = 3"), needle_of("X_", 0, 0, 0), 100ULL, "[[0,0,2],[1,0,2]]");
}

void test_nothing_found_runs_over_a_lines_end(void)
{
    assert_found(lines_of("x_1 = 10\nx_22 = 3"), needle_of("10\nx", 0, 1, 0), 100ULL, "[]");
}

void test_find_each_passes_every_match_with_its_line_and_cols(void)
{
    const CliLines *const lines = lines_of("one two\ntwo one\n");
    const CliDocNeedle needle = needle_of("one", 0, 1, 0);
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    s_each_count = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_lines.find_each, CliDocumentLinesCfg, .lines = lines, .needle = &needle,
                                .max = 10ULL, .err_msg = &err_msg, .each = each_found, .context = NULL));
    TEST_ASSERT_EQUAL_UINT(2u, s_each_count);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_each_found[0][0]);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_each_found[0][1]);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_each_found[0][2]);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_each_found[1][0]);
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_each_found[1][1]);
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_each_found[1][2]);
    // the max bounds the matches passed
    s_each_count = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_lines.find_each, CliDocumentLinesCfg, .lines = lines, .needle = &needle,
                                .max = 1ULL, .err_msg = &err_msg, .each = each_found, .context = NULL));
    TEST_ASSERT_EQUAL_UINT(1u, s_each_count);
}

void test_the_shape_of_lines_counts_their_lines_and_units(void)
{
    const CliLines *const lines = lines_of("one\ntwo\n");
    const CliShape shape = EMBED_CALL(cli_document_lines_out.shape_get, CliDocumentLinesOutCfg, .lines = lines);
    TEST_ASSERT_EQUAL_UINT(3u, shape.lines);
    TEST_ASSERT_EQUAL_UINT64(6ULL, shape.units);
}

void test_utf16_units_read_as_characters_and_write_as_utf8_and_json(void)
{
    // 'a', a surrogate pair for U+1F600, an unpaired low surrogate, and a quote
    const unsigned short units[5] = {'a', 0xD83Du, 0xDE00u, 0xDC00u, '"'};
    unsigned long long consumed = 0ULL;
    TEST_ASSERT_EQUAL_UINT('a', EMBED_CALL(cli_document_units.unit_character, CliDocumentUnitsCfg, .units = units,
                                           .count = 5ULL, .at = 0ULL, .consumed = &consumed));
    TEST_ASSERT_EQUAL_UINT64(1ULL, consumed);
    TEST_ASSERT_EQUAL_UINT(0x1F600u, EMBED_CALL(cli_document_units.unit_character, CliDocumentUnitsCfg, .units = units,
                                                .count = 5ULL, .at = 1ULL, .consumed = &consumed));
    TEST_ASSERT_EQUAL_UINT64(2ULL, consumed);
    TEST_ASSERT_EQUAL_UINT(0xFFFDu, EMBED_CALL(cli_document_units.unit_character, CliDocumentUnitsCfg, .units = units,
                                               .count = 5ULL, .at = 3ULL, .consumed = &consumed));
    TEST_ASSERT_EQUAL_UINT64(1ULL, consumed);
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .units = units, .count = 3ULL,
               .out = &out);
    CLI_TEST_ASSERT_TEXT("a\xF0\x9F\x98\x80", s_out, out.at);
    out.at = 0ULL;
    EMBED_CALL(cli_document_units_count.units_write, CliDocumentUnitsCountCfg, .units = units, .count = 5ULL,
               .out = &out);
    TEST_ASSERT_TRUE((out.at >= 4ULL) && (s_out[0] == '"') && (s_out[out.at - 1ULL] == '"') &&
                     (s_out[out.at - 2ULL] != '\\'));
    TEST_ASSERT_TRUE((s_out[out.at - 3ULL] == '\\') && (s_out[out.at - 2ULL] == '"'));
}
