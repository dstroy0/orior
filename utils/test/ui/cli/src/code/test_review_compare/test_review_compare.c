// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_review_compare.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/review_compare.c
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/review_internal.h"
#include "ui/cli/src/editor/files_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The test's share: the review's, refused while s_refused holds, as where the pool refuses its cell
static int s_refused;

static int share_given(const CliReviewOneCtx *args)
{
    return !s_refused && cli_review_share(args);
}

static const CliReviewOneNs s_test_review_one = {.share = share_given};

// One declaration that the test's reader gives: its name, its type and its line
typedef struct
{
    const char *name;
    const char *type;
    unsigned int line;
} TestDeclared;

// the declarations that the test's reader gives for a text of some bytes, and their count. With none, it reads as
// the tree reads
static const TestDeclared *s_declared;
static unsigned int s_declareds;

static void declared_given(const SymbolsPathTextSizeCfg *args)
{
    if (s_declared == EMBED_NULL)
    {
        symbols_declare(args);
        return;
    }
    for (unsigned int at = 0u; (args->size > 0ULL) && (at < s_declareds); at += 1u)
    {
        EMBED_CALL(args->each_declared, DeclaredCfg, .context = args->context, .name = s_declared[at].name,
                   .length = CLI_UNITY_LENGTH(s_declared[at].name), .type = s_declared[at].type,
                   .line = s_declared[at].line);
    }
}

static const SymbolsPathTextSizeNs s_test_symbols = {.declare = declared_given, .complete = symbols_complete};

// the source compiled here, its share and its reader the test's
#define cli_review_one_internal s_test_review_one
#define symbols_path_text_size s_test_symbols
#include "ui/cli/src/code/review_compare.c"
#undef cli_review_one_internal
#undef symbols_path_text_size

// the review, its texts and calls, and the comparison's capacity, all of the suite's own
static CliReview s_review;
static char s_text[1u << 24u];
static char s_texts[1u << 21u];
// a text that a case builds, past what a literal holds
static char s_long[(1u << 22u) + (1u << 21u)];
static unsigned int s_calls[CLI_REVIEW_CALLS];
static unsigned long long s_compared[(1u << 21u) / EMBED_SIZEOF(unsigned long long)];

// two functions, the second of which calls the first
static const char s_two[] = "def one():\n    return 1\n\n\ndef two():\n    return one()\n";

// a text put in the files' texts: its place
static unsigned int text_put(const char *text)
{
    return EMBED_CALL(cli_review_text_length_internal.text_append, CliReviewTextLengthCtx, .review = &s_review,
                      .text = text, .length = CLI_UNITY_LENGTH(text));
}

// a file that the change touched, at `path` now and `was_path` before. EMBED_NULL for a side that the file has not
static void file_touched(const char *path, const char *was_path, const char *was, const char *now)
{
    CliReviewFile *const file = &s_review.file[s_review.files];
    s_review.files += 1u;
    file->path = text_put(path);
    file->was_path = text_put((was_path != EMBED_NULL) ? was_path : path);
    file->has_was = was != EMBED_NULL;
    file->was = (was != EMBED_NULL) ? text_put(was) : 0u;
    file->was_size = (was != EMBED_NULL) ? CLI_UNITY_LENGTH(was) : 0ULL;
    file->has_now = now != EMBED_NULL;
    file->now = (now != EMBED_NULL) ? text_put(now) : 0u;
    file->now_size = (now != EMBED_NULL) ? CLI_UNITY_LENGTH(now) : 0ULL;
}

// each piece as `path name how`, with ` from` and its path where it moved from another file, joined by `|`
static void pieces_read(VerbaLinea *out)
{
    for (unsigned int at = 0u; at < s_review.pieces; at += 1u)
    {
        const CliReviewPiece *const piece = &s_review.piece[at];
        mmgr_line_put(out, (at > 0u) ? "|" : "");
        mmgr_line_put(out, s_review.texts + piece->path);
        mmgr_line_ch(out, ' ');
        mmgr_line_put(out, s_review.texts + piece->name);
        mmgr_line_ch(out, ' ');
        mmgr_line_put(out, piece->how);
        if (piece->has_from)
        {
            mmgr_line_put(out, " from ");
            mmgr_line_put(out, s_review.texts + piece->from);
        }
    }
}

// the review compared, its pieces asserted against `required`
static void assert_pieces(const char *required)
{
    char out[1024];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    cli_review_compare(&s_review);
    pieces_read(&line);
    CLI_TEST_ASSERT_TEXT(required, out, line.at);
}

// the files named apart, joined by `|`, asserted against `required`
static void assert_others(const char *required)
{
    char out[1024];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    for (unsigned int at = 0u; at < s_review.others; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, s_review.text + s_review.other[at]);
    }
    CLI_TEST_ASSERT_TEXT(required, out, line.at);
}

void setUp(void)
{
    cli_unity_begun();
    s_refused = 0;
    s_declared = EMBED_NULL;
    s_declareds = 0u;
    memor.set(&(MemoriaCfg){.dst = &s_review, .val = 0, .bytes = EMBED_SIZEOF(s_review)});
    TEST_ASSERT_TRUE(cli_review_compared_bytes() <= EMBED_SIZEOF(s_compared));
    s_review.compared = s_compared;
    s_review.text = s_text;
    s_review.text_capacity = EMBED_SIZEOF(s_text);
    s_review.texts = s_texts;
    s_review.texts_capacity = EMBED_SIZEOF(s_texts);
    s_review.call = s_calls;
}

void tearDown(void)
{
}

void test_a_file_that_did_not_change_gives_no_piece(void)
{
    file_touched("a.py", EMBED_NULL, s_two, s_two);
    assert_pieces("");
    assert_others("");
}

void test_a_function_whose_body_changed_is_a_changed_piece_with_its_text_before_and_now(void)
{
    file_touched("a.py", EMBED_NULL, s_two, "def one():\n    return 2\n\n\ndef two():\n    return one()\n");
    assert_pieces("a.py one changed");
    TEST_ASSERT_EQUAL_STRING("def one():\n    return 1", s_review.texts + s_review.piece[0].was);
    TEST_ASSERT_EQUAL_STRING("def one():\n    return 2", s_review.texts + s_review.piece[0].now);
    TEST_ASSERT_EQUAL_UINT(0u, s_review.piece[0].line);
}

void test_a_function_put_in_is_added_and_one_taken_out_is_removed(void)
{
    file_touched("a.py", EMBED_NULL, s_two, "def one():\n    return 1\n\n\ndef three():\n    return 3\n");
    assert_pieces("a.py two removed|a.py three added");
    TEST_ASSERT_EQUAL_STRING("", s_review.texts + s_review.piece[1].was);
    TEST_ASSERT_EQUAL_STRING("def three():\n    return 3", s_review.texts + s_review.piece[1].now);
    TEST_ASSERT_EQUAL_STRING("", s_review.texts + s_review.piece[0].now);
}

void test_a_new_file_adds_each_function_and_names_no_file_apart(void)
{
    file_touched("a.py", EMBED_NULL, EMBED_NULL, "import os\n\ndef one():\n    return 1\n");
    assert_pieces("a.py one added");
    assert_others("");
}

void test_a_file_taken_out_removes_each_function(void)
{
    file_touched("a.py", EMBED_NULL, s_two, EMBED_NULL);
    assert_pieces("a.py one removed|a.py two removed");
}

void test_a_function_moved_to_another_file_whole_is_one_piece_that_moved(void)
{
    file_touched("a.py", EMBED_NULL, s_two, "def one():\n    return 1\n");
    file_touched("b.py", EMBED_NULL, EMBED_NULL, "def two():\n    return one()\n");
    assert_pieces("b.py two moved from a.py");
    TEST_ASSERT_EQUAL_STRING("def two():\n    return one()", s_review.texts + s_review.piece[0].was);
}

void test_a_function_moved_with_too_few_of_its_lines_kept_is_removed_and_added(void)
{
    file_touched("a.py", EMBED_NULL, s_two, "def one():\n    return 1\n");
    file_touched("b.py", EMBED_NULL, EMBED_NULL, "def two():\n    x = 1\n    y = 2\n    return x + y\n");
    assert_pieces("a.py two removed|b.py two added");
}

void test_a_moved_function_takes_the_later_of_two_places_that_keep_its_lines_alike(void)
{
    file_touched("a.py", EMBED_NULL, s_two, "def one():\n    return 1\n");
    file_touched("b.py", EMBED_NULL, EMBED_NULL, "def two():\n    return one()\n");
    file_touched("c.py", EMBED_NULL, EMBED_NULL, "def two():\n    return one()\n");
    assert_pieces("b.py two added|c.py two moved from a.py");
}

void test_a_file_renamed_with_its_functions_alike_gives_no_piece(void)
{
    file_touched("b.py", "a.py", s_two, s_two);
    assert_pieces("");
}

void test_a_function_of_a_renamed_file_that_changed_is_changed_at_its_new_path(void)
{
    file_touched("b.py", "a.py", s_two, "def one():\n    return 1\n\n\ndef two():\n    return one() + 1\n");
    assert_pieces("b.py two changed");
}

void test_a_file_whose_language_the_tree_does_not_read_is_named_apart(void)
{
    file_touched("notes.txt", EMBED_NULL, "a\n", "b\n");
    assert_pieces("");
    assert_others("notes.txt");
}

void test_a_change_above_the_first_function_names_the_file_apart(void)
{
    file_touched("a.py", EMBED_NULL, "import os\n\ndef one():\n    return 1\n",
                 "import sys\n\ndef one():\n    return 1\n");
    assert_pieces("");
    assert_others("a.py");
}

void test_the_files_named_apart_are_sorted_each_once(void)
{
    file_touched("z.txt", EMBED_NULL, "a\n", "b\n");
    file_touched("m.txt", EMBED_NULL, "a\n", "b\n");
    file_touched("z.txt", EMBED_NULL, "c\n", "d\n");
    assert_pieces("");
    assert_others("m.txt|z.txt");
}

void test_the_pieces_are_sorted_by_path_then_line(void)
{
    file_touched("b.py", EMBED_NULL, EMBED_NULL, "def b1():\n    return 1\n\ndef b2():\n    return 2\n");
    file_touched("a.py", EMBED_NULL, EMBED_NULL,
                 "def a1():\n    return 1\n\ndef a2():\n    return 2\n\ndef a3():\n    return 3\n");
    assert_pieces("a.py a1 added|a.py a2 added|a.py a3 added|b.py b1 added|b.py b2 added");
    TEST_ASSERT_EQUAL_UINT(3u, s_review.piece[1].line);
}

void test_a_piece_lists_the_pieces_that_it_calls(void)
{
    file_touched("a.py", EMBED_NULL, EMBED_NULL, s_two);
    assert_pieces("a.py one added|a.py two added");
    TEST_ASSERT_EQUAL_UINT(0u, s_review.piece[0].count);
    TEST_ASSERT_EQUAL_UINT(1u, s_review.piece[1].count);
    TEST_ASSERT_EQUAL_UINT(0u, s_review.call[s_review.piece[1].first]);
}

void test_a_piece_that_calls_its_own_name_lists_no_call_of_itself(void)
{
    file_touched("a.py", EMBED_NULL, EMBED_NULL, "def again():\n    return again()\n");
    assert_pieces("a.py again added");
    TEST_ASSERT_EQUAL_UINT(0u, s_review.piece[0].count);
}

void test_functions_of_one_name_match_in_their_order(void)
{
    static const char s_was[] = "def go():\n    return 1\n\ndef go():\n    return 2\n";
    file_touched("a.py", EMBED_NULL, s_was, "def go():\n    return 1\n\ndef go():\n    return 3\n");
    assert_pieces("a.py go changed");
    TEST_ASSERT_EQUAL_UINT(3u, s_review.piece[0].line);
}

void test_the_blank_lines_after_a_function_are_not_its_text(void)
{
    file_touched("a.py", EMBED_NULL, EMBED_NULL, "def one():\n    return 1\n\n\n\n");
    assert_pieces("a.py one added");
    TEST_ASSERT_EQUAL_STRING("def one():\n    return 1", s_review.texts + s_review.piece[0].now);
}

void test_a_piece_text_past_the_capacity_is_refused(void)
{
    s_review.texts_capacity = 4ULL;
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_review_text_length_internal.piece_text_append, CliReviewTextLengthCtx,
                                          .review = &s_review, .text = "four", .length = 4ULL));
    TEST_ASSERT_EQUAL_UINT(0u, s_review.texts_used);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_review_text_length_internal.piece_text_append, CliReviewTextLengthCtx,
                                          .review = &s_review, .text = "abc", .length = 3ULL));
    TEST_ASSERT_EQUAL_UINT(4u, s_review.texts_used);
    TEST_ASSERT_EQUAL_STRING("abc", s_review.texts);
}

void test_the_comparison_capacity_holds_the_comparison(void)
{
    TEST_ASSERT_TRUE(cli_review_compared_bytes() > (3ULL * CLI_REVIEW_PIECES * EMBED_SIZEOF(CliReviewPiece)));
}

// `count` lines of `line` written into s_long after `head`, `tail` after them
static void long_written(const char *head, const char *line, unsigned int count, const char *tail)
{
    VerbaLinea out = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&out, head);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&out, line);
    }
    mmgr_line_put(&out, tail);
    TEST_ASSERT_TRUE(mmgr_line_finish(&out) != 0ULL);
}

void test_a_text_with_no_newline_at_its_end_reads_its_last_line(void)
{
    file_touched("a.py", EMBED_NULL, "def one():\n    return 1", "def one():\n    return 2");
    assert_pieces("a.py one changed");
    TEST_ASSERT_EQUAL_STRING("def one():\n    return 2", s_review.texts + s_review.piece[0].now);
}

void test_a_file_of_more_lines_than_the_declarations_it_holds_reads_each_declaration(void)
{
    long_written("def one():\n    return 1\n", "\n", CLI_REVIEW_DECLS + 1u, "def two():\n    return 2\n");
    file_touched("a.py", EMBED_NULL, EMBED_NULL, s_long);
    assert_pieces("a.py one added|a.py two added");
}

void test_constants_on_lines_side_by_side_are_each_one_line_with_no_body(void)
{
    file_touched("a.py", EMBED_NULL, "LIMIT = 3\nWIDTH = 4\n", "LIMIT = 5\nWIDTH = 4\n");
    assert_pieces("a.py LIMIT changed");
    TEST_ASSERT_EQUAL_STRING("LIMIT = 5", s_review.texts + s_review.piece[0].now);
    TEST_ASSERT_EQUAL_UINT(0u, s_review.piece[0].count);
}

void test_pieces_past_the_max_are_left_out(void)
{
    VerbaLinea out = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    for (unsigned int at = 0u; at <= CLI_REVIEW_DECLS; at += 1u)
    {
        mmgr_line_put(&out, "def f");
        mmgr_line_decimal(&out, at, 1u);
        mmgr_line_put(&out, "():\n    return 0\n");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&out) != 0ULL);
    file_touched("a.py", EMBED_NULL, EMBED_NULL, s_long);
    cli_review_compare(&s_review);
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_PIECES, s_review.pieces);
}

void test_a_piece_text_past_the_texts_capacity_leaves_the_piece_with_no_text(void)
{
    file_touched("a.py", EMBED_NULL, EMBED_NULL, "def one():\n    return 1\n");
    s_review.texts_capacity = 24ULL;
    assert_pieces("a.py one added");
    TEST_ASSERT_TRUE(s_review.texts_used <= 24u);
}

void test_a_file_too_long_for_a_cell_of_the_pool_is_named_apart(void)
{
    long_written("def one():\n    return 1\n", "\n", (1u << 22u) + (1u << 21u) - 64u, "");
    file_touched("a.py", EMBED_NULL, s_long, s_long);
    assert_pieces("");
    assert_others("a.py");
}

void test_a_change_above_the_first_function_of_a_file_taken_out_names_no_file_apart(void)
{
    file_touched("a.py", EMBED_NULL, "import os\n\ndef one():\n    return 1\n", EMBED_NULL);
    assert_pieces("a.py one removed");
    assert_others("");
}

void test_a_second_function_of_one_name_put_in_is_added(void)
{
    file_touched("a.py", EMBED_NULL, "def go():\n    return 1\n",
                 "def go():\n    return 1\n\ndef go():\n    return 2\n");
    assert_pieces("a.py go added");
    TEST_ASSERT_EQUAL_UINT(3u, s_review.piece[0].line);
}

void test_a_name_of_another_type_is_no_move(void)
{
    file_touched("a.py", EMBED_NULL, "def LIMIT():\n    return 3\n", EMBED_NULL);
    file_touched("b.py", EMBED_NULL, EMBED_NULL, "LIMIT = 3\n");
    assert_pieces("a.py LIMIT removed|b.py LIMIT added");
}

void test_two_functions_moved_take_two_places_each_once(void)
{
    file_touched("a.py", EMBED_NULL, "def two():\n    return one()\n", EMBED_NULL);
    file_touched("b.py", EMBED_NULL, "def two():\n    return one()\n", EMBED_NULL);
    file_touched("c.py", EMBED_NULL, EMBED_NULL, "def two():\n    return one()\n");
    file_touched("d.py", EMBED_NULL, EMBED_NULL, "def two():\n    return one()\n");
    assert_pieces("c.py two moved from b.py|d.py two moved from a.py");
}

void test_a_move_keeps_the_place_that_shares_the_more_of_its_lines(void)
{
    file_touched("a.py", EMBED_NULL, "def two():\n    a = 1\n    b = 2\n    return a + b\n", EMBED_NULL);
    file_touched("b.py", EMBED_NULL, EMBED_NULL, "def two():\n    a = 1\n    b = 2\n    return a + b\n");
    file_touched("c.py", EMBED_NULL, EMBED_NULL, "def two():\n    a = 1\n    b = 2\n    return a\n");
    assert_pieces("b.py two moved from a.py|c.py two added");
}

void test_a_name_of_another_type_in_one_file_is_removed_and_added(void)
{
    file_touched("a.py", EMBED_NULL, "def LIMIT():\n    return 3\n", "LIMIT = 3\n");
    assert_pieces("a.py LIMIT removed|a.py LIMIT added");
}

void test_calls_past_their_max_are_left_out(void)
{
    // each of 513 functions calls each of the others, 513 times 512 calls, past the max of 2 to the 18th
    VerbaLinea out = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    for (unsigned int at = 0u; at <= 512u; at += 1u)
    {
        mmgr_line_put(&out, "def f");
        mmgr_line_decimal(&out, at, 1u);
        mmgr_line_put(&out, "():\n    return 0");
        for (unsigned int other = 0u; other <= 512u; other += 1u)
        {
            mmgr_line_put(&out, "+f");
            mmgr_line_decimal(&out, other, 1u);
            mmgr_line_put(&out, "()");
        }
        mmgr_line_put(&out, "\n");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&out) != 0ULL);
    file_touched("a.py", EMBED_NULL, EMBED_NULL, s_long);
    cli_review_compare(&s_review);
    TEST_ASSERT_EQUAL_UINT(513u, s_review.pieces);
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_CALLS, s_review.calls);
}

void test_a_move_whose_share_the_pool_refuses_is_removed_and_added(void)
{
    file_touched("a.py", EMBED_NULL, "def two():\n    return one()\n", EMBED_NULL);
    file_touched("b.py", EMBED_NULL, EMBED_NULL, "def two():\n    return one()\n");
    s_refused = 1;
    assert_pieces("a.py two removed|b.py two added");
}

void test_declarations_out_of_line_order_on_one_line_and_past_the_text_are_each_a_piece(void)
{
    static const TestDeclared s_out_of_order[4] = {
        {"x", "function", 2u}, {"y", "function", 0u}, {"z", "function", 2u}, {"w", "function", 9u}};
    s_declared = s_out_of_order;
    s_declareds = 4u;
    file_touched("a.py", EMBED_NULL, "a\nb\nc\n", "");
    assert_pieces("a.py y removed|a.py x removed|a.py z removed|a.py w removed");
    TEST_ASSERT_EQUAL_STRING("", s_review.texts + s_review.piece[1].was);
    TEST_ASSERT_EQUAL_STRING("c", s_review.texts + s_review.piece[2].was);
    TEST_ASSERT_EQUAL_STRING("", s_review.texts + s_review.piece[3].was);
}

void test_a_file_past_the_max_of_those_named_apart_is_left_out(void)
{
    s_review.others = CLI_REVIEW_FILES;
    EMBED_CALL(cli_other_append, ReviewCompareCtx, .review = &s_review, .path = 7u);
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_FILES, s_review.others);
}

void test_a_piece_lists_no_call_of_another_piece_of_its_own_name(void)
{
    file_touched("a.py", EMBED_NULL, EMBED_NULL, "def go():\n    return go()\n\ndef go():\n    return 2\n");
    assert_pieces("a.py go added|a.py go added");
    TEST_ASSERT_EQUAL_UINT(0u, s_review.piece[0].count);
}
