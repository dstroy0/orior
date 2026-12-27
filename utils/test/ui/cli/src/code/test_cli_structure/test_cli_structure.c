// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_structure.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/cli_structure.c
//
// Its cases come from the first suite test_structure.
//
// test_structure.c: structural compare: tokens are names, numbers, strings and signs, layout alone is no change, a
// moved line reads as moved and a name changed everywhere as renamed, a moved block takes its closing sign along, and a
// name changed two ways is not renamed
#include "ui/cli/src/code/structure.h"
#include "ui/cli/src/code/structure_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the source compiled here too. Thus a case reaches the compare of two names whose hashes are the same
#include "ui/cli/src/code/cli_structure.c"

// the state of the compare that each test runs
static CliStructureState s_state;

static CliSide s_side;

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_tokens_are_names_numbers_strings_and_signs(void)
{
    static const char s_text[] = "let x_1 = 3.5 + \"a \\\" b\";\n  \xC3\xA9(y)";
    static const char *const s_requested[9] = {"let", "x_1", "=", "3.5", "+", "\"a \\\" b\"", ";", "\xC3\xA9", "("};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = s_text,
                                .size = EMBED_SIZEOF(s_text) - 1u, .side = &s_side));
    TEST_ASSERT_EQUAL_UINT(11u, s_side.tokens);
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        CLI_TEST_ASSERT_TEXT(s_requested[at], s_text + s_side.token[at].start,
                             s_side.token[at].end - s_side.token[at].start);
    }
}

// More names than a run of the names holds, so that the naming merges its runs: 600 lines, each a name of its own and
// a sign. The same text named twice gives each token and line the number of the first naming, and each name a number
// of its own
void test_the_names_of_many_tokens_and_lines_hold_through_the_merges(void)
{
    enum
    {
        MANY = 600u
    };
    static char s_many[MANY * 16u];
    static CliSide s_old;
    static CliSide s_now;
    static unsigned char s_seen[(CLI_STRUCTURE_NAMES / 2u) + 1u];
    VerbaLinea line = {s_many, EMBED_SIZEOF(s_many), 0ULL};
    for (unsigned int at = 0u; at < MANY; at += 1u)
    {
        mmgr_line_put(&line, "n");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, ";\n");
    }
    const embed_word size = mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = s_many,
                                .size = size, .side = &s_old));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = s_many,
                                .size = size, .side = &s_now));
    TEST_ASSERT_EQUAL_UINT(2u * MANY, s_old.tokens);
    TEST_ASSERT_TRUE(cli_structure_by_name(&(CliStructureOldCtx){.state = &s_state, .old = &s_old, .now = &s_now}));
    for (unsigned int at = 0u; at < s_old.tokens; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_old.token_name[at], s_now.token_name[at]);
        // each name a number of its own, and every sign the one number of the sign
        const unsigned int name = s_old.token_name[at];
        TEST_ASSERT_TRUE((at % 2u) == 1u ? (name == s_old.token_name[1]) : (s_seen[name] == 0u));
        s_seen[name] = 1u;
    }
    for (unsigned int at = 0u; at < s_old.lines; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_old.line_name[at], s_now.line_name[at]);
        for (unsigned int before = 0u; before < at; before += 1u)
        {
            TEST_ASSERT_NOT_EQUAL(s_old.line_name[before], s_old.line_name[at]);
        }
    }
}

void test_each_token_is_positioned_in_utf16_on_its_line(void)
{
    static const char s_text[] = "let x_1 = 3.5 + \"a \\\" b\";\n  \xC3\xA9(y)";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = s_text,
                                .size = EMBED_SIZEOF(s_text) - 1u, .side = &s_side));
    const CliToken *const last = &s_side.token[s_side.tokens - 1u];
    TEST_ASSERT_EQUAL_UINT(1u, last->line);
    TEST_ASSERT_EQUAL_UINT(5u, last->from);
    TEST_ASSERT_EQUAL_UINT(6u, last->to);
}

// ---- characters past ASCII, white space, the sides' rooms, the shortest edit and names of one hash ----

// the text `text` of `size` bytes lexed into s_side: whether the lex took it
static int lexed(const char *text, unsigned long long size)
{
    return EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = text,
                      .size = size, .side = &s_side);
}

void test_characters_of_three_and_four_bytes_count_their_units_and_bad_bytes_are_each_a_sign(void)
{
    // a name of a character of three bytes, a sign of four bytes that takes two units, and a name after it
    static const char s_wide[] = "\xE4\xB8\x80 \xF0\x9F\x98\x80x";
    TEST_ASSERT_TRUE(lexed(s_wide, EMBED_SIZEOF(s_wide) - 1u));
    TEST_ASSERT_EQUAL_UINT(3u, s_side.tokens);
    TEST_ASSERT_EQUAL_UINT(2u, s_side.token[1].from);
    TEST_ASSERT_EQUAL_UINT(4u, s_side.token[1].to);
    // Each of these is a sign of one byte: a lead byte of no character, and a character cut at the end. Also a
    // character with a bad byte after its lead
    static const char s_bad[] = "\xFF\xE4\x41\xE4\xB8";
    TEST_ASSERT_TRUE(lexed(s_bad, EMBED_SIZEOF(s_bad) - 1u));
    TEST_ASSERT_EQUAL_UINT(5u, s_side.tokens);
    TEST_ASSERT_EQUAL_UINT(1u, s_side.token[0].end - s_side.token[0].start);
    TEST_ASSERT_EQUAL_UINT(1u, s_side.token[1].end - s_side.token[1].start);
}

void test_every_white_space_of_unicode_parts_tokens_and_the_bytes_next_to_it_do_not(void)
{
    // Each white space between signs. These are a tab, a form feed, a space, U+0085, U+00A0, U+1680 and U+2000. Then
    // U+200A, U+2028, U+2029, U+202F, U+205F and U+3000
    static const char s_white[] = "!\t!\f! !\xC2\x85!\xC2\xA0!\xE1\x9A\x80!\xE2\x80\x80!\xE2\x80\x8A!\xE2\x80\xA8!"
                                  "\xE2\x80\xA9!\xE2\x80\xAF!\xE2\x81\x9F!\xE3\x80\x80!";
    TEST_ASSERT_TRUE(lexed(s_white, EMBED_SIZEOF(s_white) - 1u));
    TEST_ASSERT_EQUAL_UINT(14u, s_side.tokens);
    // the bytes next to them are signs: U+0001, U+000E, U+0021, U+1FFF, U+200B and U+2030
    static const char s_near[] = "\x01\x0E!\xE1\xBF\xBF\xE2\x80\x8B\xE2\x80\xB0";
    TEST_ASSERT_TRUE(lexed(s_near, EMBED_SIZEOF(s_near) - 1u));
    TEST_ASSERT_EQUAL_UINT(6u, s_side.tokens);
}

void test_names_numbers_and_strings_take_what_follows_them_to_their_end(void)
{
    // A name of dollars and underscores, and a number with its underscores and points. Then a string of a backtick,
    // one of a quote with an escape, and one cut at its line's end
    static const char s_text[] = "$a_$b 1_000.5x `t` 'q\\'s' \"open\n";
    TEST_ASSERT_TRUE(lexed(s_text, EMBED_SIZEOF(s_text) - 1u));
    TEST_ASSERT_EQUAL_UINT(5u, s_side.tokens);
    CLI_TEST_ASSERT_TEXT("$a_$b", s_text + s_side.token[0].start, s_side.token[0].end - s_side.token[0].start);
    CLI_TEST_ASSERT_TEXT("1_000.5x", s_text + s_side.token[1].start, s_side.token[1].end - s_side.token[1].start);
    CLI_TEST_ASSERT_TEXT("'q\\'s'", s_text + s_side.token[3].start, s_side.token[3].end - s_side.token[3].start);
    CLI_TEST_ASSERT_TEXT("\"open", s_text + s_side.token[4].start, s_side.token[4].end - s_side.token[4].start);
    // a token's first character tells a name from another
    TEST_ASSERT_TRUE(cli_structure_starts_name(&(CliStructureSideCtx){.side_read = &s_side, .token = 0u}));
    TEST_ASSERT_FALSE(cli_structure_starts_name(&(CliStructureSideCtx){.side_read = &s_side, .token = 1u}));
}

// a text of more lines, or more tokens, than a side holds
static char s_many[CLI_STRUCTURE_TOKENS + 8u];

void test_a_text_past_a_sides_lines_or_tokens_is_refused(void)
{
    memor.set(&(MemoriaCfg){.dst = s_many, .val = '\n', .bytes = EMBED_SIZEOF(s_many)});
    TEST_ASSERT_FALSE(lexed(s_many, EMBED_SIZEOF(s_many)));
    memor.set(&(MemoriaCfg){.dst = s_many, .val = '!', .bytes = EMBED_SIZEOF(s_many)});
    TEST_ASSERT_FALSE(lexed(s_many, EMBED_SIZEOF(s_many)));
}

static CatalogStep s_steps[4096];

// the shortest edit from `n` numbers of `a` to `m` of `b`, in a capacity of `capacity` steps: its count
static unsigned int shortest(const unsigned int *a, unsigned int n, const unsigned int *b, unsigned int m,
                             unsigned int capacity)
{
    return cli_structure_shortest(
        &(CliStructureACtx){.a = a, .n = n, .b = b, .m = m, .steps = s_steps, .capacity = capacity, .state = &s_state});
}

void test_the_shortest_edit_keeps_the_same_ends_and_takes_out_and_puts_in_the_middle(void)
{
    static const unsigned int s_one[3] = {1u, 2u, 3u};
    static const unsigned int s_other[3] = {1u, 4u, 3u};
    // the same sequences are all equal
    TEST_ASSERT_EQUAL_UINT(3u, shortest(s_one, 3u, s_one, 3u, 16u));
    TEST_ASSERT_EQUAL_UINT(CLI_STEP_EQUAL, s_steps[2].type);
    // a middle that differs: the ends equal, one out and one in
    TEST_ASSERT_EQUAL_UINT(4u, shortest(s_one, 3u, s_other, 3u, 16u));
    TEST_ASSERT_EQUAL_UINT(CLI_STEP_EQUAL, s_steps[0].type);
    TEST_ASSERT_EQUAL_UINT(CLI_STEP_EQUAL, s_steps[3].type);
    TEST_ASSERT_EQUAL_UINT(2u, s_steps[3].x);
    // a number put in, and one taken out
    static const unsigned int s_short[2] = {1u, 3u};
    TEST_ASSERT_EQUAL_UINT(3u, shortest(s_short, 2u, s_one, 3u, 16u));
    TEST_ASSERT_EQUAL_UINT(CLI_STEP_IN, s_steps[1].type);
    TEST_ASSERT_EQUAL_UINT(3u, shortest(s_one, 3u, s_short, 2u, 16u));
    TEST_ASSERT_EQUAL_UINT(CLI_STEP_OUT, s_steps[1].type);
    // a middle with an equal number between edits, and a sequence of none against some
    static const unsigned int s_wide[5] = {7u, 1u, 8u, 3u, 9u};
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_STRUCTURE_NONE, shortest(s_one, 3u, s_wide, 5u, 16u));
    TEST_ASSERT_EQUAL_UINT(3u, shortest(s_one, 0u, s_one, 3u, 16u));
    // the steps past the capacity, and edits past CLI_MAX_EDITS, give none
    TEST_ASSERT_EQUAL_UINT(CLI_STRUCTURE_NONE, shortest(s_one, 3u, s_other, 3u, 5u));
    static unsigned int s_left[800];
    static unsigned int s_right[800];
    for (unsigned int at = 0u; at < 800u; at += 1u)
    {
        s_left[at] = at;
        s_right[at] = at + 1000u;
    }
    TEST_ASSERT_EQUAL_UINT(CLI_STRUCTURE_NONE, shortest(s_left, 800u, s_right, 800u, 4096u));
}

static CliSide s_one_side;
static CliSide s_other_side;

void test_names_of_one_hash_whose_texts_or_lines_differ_are_not_the_same(void)
{
    // "ab" and "cd" on one line against "ab" alone: tokens of other texts, lines of other counts and other names
    static const char s_one[] = "ab cd\nab";
    static const char s_other[] = "cd ab\nab";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = s_one,
                                .size = EMBED_SIZEOF(s_one) - 1u, .side = &s_one_side));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state,
                                .text = s_other, .size = EMBED_SIZEOF(s_other) - 1u, .side = &s_other_side));
    TEST_ASSERT_TRUE(
        cli_structure_by_name(&(CliStructureOldCtx){.state = &s_state, .old = &s_one_side, .now = &s_other_side}));
    TEST_ASSERT_FALSE(
        cli_token_same(&(StructureCtx){.one = &s_one_side, .at_u32 = 0u, .other = &s_other_side, .other_at = 0u}));
    TEST_ASSERT_FALSE(
        cli_line_same(&(StructureCtx){.one = &s_one_side, .line = 0u, .other = &s_one_side, .other_line = 1u}));
    TEST_ASSERT_FALSE(
        cli_line_same(&(StructureCtx){.one = &s_one_side, .line = 0u, .other = &s_other_side, .other_line = 0u}));
    // a name of the same hash whose text differs, in the run and in the order, is not the token's
    CliNameOrder *const names = &s_state.token_names;
    names->run_count = 1u;
    names->run[0] = (CliNameRecord){7ULL, &s_one_side, 1u, 5u};
    names->ordered = 1u;
    names->order[0] = (CliNameRecord){7ULL, &s_one_side, 1u, 6u};
    TEST_ASSERT_EQUAL_UINT(0u, cli_name_found(names, 7ULL, &s_other_side, 1u, 0));
    TEST_ASSERT_EQUAL_UINT(5u, cli_name_found(names, 7ULL, &s_other_side, 0u, 0));
}

void test_past_half_the_names_a_side_has_no_more(void)
{
    // a side of more different tokens than half the names, and of more different lines
    static char s_text[CLI_STRUCTURE_TOKENS * 8u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    for (unsigned int at = 0u; at < (CLI_STRUCTURE_TOKENS - 2u); at += 1u)
    {
        mmgr_line_put(&line, "n");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_ch(&line, ' ');
    }
    const embed_word size = mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = s_text,
                                .size = size, .side = &s_one_side));
    unsigned int names = (CLI_STRUCTURE_NAMES / 2u) - 1u;
    unsigned int line_names = 0u;
    s_state.token_names.ordered = 0u;
    s_state.token_names.run_count = 0u;
    TEST_ASSERT_FALSE(cli_side_by_name(
        &(StructureCtx){.state = &s_state, .side = &s_one_side, .names = &names, .line_names = &line_names}));
    names = 0u;
    line_names = CLI_STRUCTURE_NAMES / 2u;
    s_state.token_names.ordered = 0u;
    s_state.token_names.run_count = 0u;
    s_state.line_names.ordered = 0u;
    s_state.line_names.run_count = 0u;
    TEST_ASSERT_FALSE(cli_side_by_name(
        &(StructureCtx){.state = &s_state, .side = &s_one_side, .names = &names, .line_names = &line_names}));
}

void test_the_edit_of_a_shared_head_and_a_capacity_too_small_for_its_steps(void)
{
    // cli_myers itself, with a head that the sequences share, which cli_structure_shortest takes off first. The call
    // finds the edits, and the equal head comes after them
    static const unsigned int s_a[3] = {1u, 1u, 2u};
    static const unsigned int s_b[3] = {1u, 1u, 3u};
    TEST_ASSERT_EQUAL_UINT(
        4u, cli_myers(&(StructureCtx){
                .state = &s_state, .a = s_a, .n = 3, .b = s_b, .m = 3, .steps = s_steps, .capacity = 16u}));
    TEST_ASSERT_EQUAL_UINT(CLI_STEP_EQUAL, s_steps[0].type);
    // a capacity of three keeps the edits and one of the head, and a capacity of one holds no edit
    TEST_ASSERT_EQUAL_UINT(
        3u, cli_myers(&(StructureCtx){
                .state = &s_state, .a = s_a, .n = 3, .b = s_b, .m = 3, .steps = s_steps, .capacity = 3u}));
    TEST_ASSERT_EQUAL_UINT(
        CLI_STRUCTURE_NONE,
        cli_myers(&(StructureCtx){
            .state = &s_state, .a = s_a + 2, .n = 1, .b = s_b + 2, .m = 1, .steps = s_steps, .capacity = 1u}));
    // the edit from a sequence to its own head takes the rest out
    static const unsigned int s_long[3] = {1u, 2u, 3u};
    static const unsigned int s_head[2] = {1u, 2u};
    TEST_ASSERT_EQUAL_UINT(3u, shortest(s_long, 3u, s_head, 2u, 16u));
    TEST_ASSERT_EQUAL_UINT(CLI_STEP_OUT, s_steps[2].type);
}

void test_tokens_of_other_lengths_are_not_the_same_and_a_name_may_start_with_an_underscore(void)
{
    static const char s_one[] = "ab cd";
    static const char s_other[] = "cde ab";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state, .text = s_one,
                                .size = EMBED_SIZEOF(s_one) - 1u, .side = &s_one_side));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_structure_text_internal.lex, CliStructureTextCtx, .state = &s_state,
                                .text = s_other, .size = EMBED_SIZEOF(s_other) - 1u, .side = &s_other_side));
    TEST_ASSERT_FALSE(
        cli_token_same(&(StructureCtx){.one = &s_one_side, .at_u32 = 0u, .other = &s_other_side, .other_at = 0u}));
    TEST_ASSERT_TRUE(
        cli_token_same(&(StructureCtx){.one = &s_one_side, .at_u32 = 0u, .other = &s_other_side, .other_at = 1u}));
    static const char s_under[] = "_x";
    TEST_ASSERT_TRUE(lexed(s_under, EMBED_SIZEOF(s_under) - 1u));
    TEST_ASSERT_EQUAL_UINT(1u, s_side.tokens);
    TEST_ASSERT_TRUE(cli_structure_starts_name(&(CliStructureSideCtx){.side_read = &s_side, .token = 0u}));
}
