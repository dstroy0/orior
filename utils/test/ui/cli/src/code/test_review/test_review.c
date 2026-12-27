// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_review.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/review.c
//
// The cases fill a review's files by hand, as git would, and lay its rows. A changed piece shows its head, then the
// lines its two texts share, take out and put in. The pieces that call one another come together, the caller first,
// with a gap row between two groups. An added piece puts in each line at its line in the file. A file named apart is a
// row of its own, and the close leaves no rows
#include "ui/cli/src/code/review.c"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the work state of the suite's review, and the movable text that its files' paths and texts grow in
static ReviewWork s_work;
static PlatformText s_files;

// two functions, the second of which calls the first
static const char s_two[] = "def one():\n    return 1\n\n\ndef two():\n    return one()\n";

// a file that the change touched at `path`, with its text before and now, EMBED_NULL for a side that it has not
static void file_touched(const char *path, const char *was, const char *now)
{
    CliReviewFile *const file =
        EMBED_CALL(file_begun, ReviewCtx, .work = &s_work, .files = &s_files, .at = "", .path = path, .was_path = path);
    TEST_ASSERT_NOT_NULL(file);
    file->has_was = was != EMBED_NULL;
    file->was = (was != EMBED_NULL)
                    ? EMBED_CALL(files_put, ReviewCtx, .files = &s_files, .text = was, .size = CLI_UNITY_LENGTH(was))
                    : 0u;
    file->was_size = (was != EMBED_NULL) ? CLI_UNITY_LENGTH(was) : 0ULL;
    file->has_now = now != EMBED_NULL;
    file->now = (now != EMBED_NULL)
                    ? EMBED_CALL(files_put, ReviewCtx, .files = &s_files, .text = now, .size = CLI_UNITY_LENGTH(now))
                    : 0u;
    file->now_size = (now != EMBED_NULL) ? CLI_UNITY_LENGTH(now) : 0ULL;
}

// The files' texts given to the review in one cell of their size. Then the review compared and its rows laid, as the
// open does after it reads the files
static void rows_made(void)
{
    TEST_ASSERT_NOT_NULL(platform_text_bytes(&s_files));
    s_work.review.text = s_files.view;
    s_work.review.used = (unsigned int)platform_text_size(&s_files);
    s_work.review.text_capacity = (unsigned long long)s_work.review.used + 1ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(review_compared, ReviewCtx, .open = &s_open, .work = &s_work, .id = EMBED_NULL));
    s_open.open = 1;
}

// the row `at` read
static CliReviewRow s_row;
static const CliReviewRow *row_at(unsigned int at)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_row_table.row, CliReviewRowCfg, .at = at, .row_out = &s_row));
    return &s_row;
}

// each row as one letter of its type, P, S, A, R, O or G, joined, asserted against `required`
static void assert_types(const char *required)
{
    char out[256];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    const unsigned int rows = EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u);
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        mmgr_line_ch(&line, "PSAROG"[row_at(at)->type]);
    }
    CLI_TEST_ASSERT_TEXT(required, out, line.at);
}

// The row `at` asserted as the head of the piece of `how`, `name` at `path` and line `line` from 1. Its text starts
// with how and a space. It ends with a space, the name, the dot, the path and the line. The type that the grammar
// gives lies between them, with no space in it
static void assert_head(unsigned int at, const char *how, const char *name, const char *path, unsigned int line)
{
    char ends[512];
    VerbaLinea line_out = {ends, EMBED_SIZEOF(ends), 0ULL};
    mmgr_line_ch(&line_out, ' ');
    mmgr_line_put(&line_out, name);
    mmgr_line_put(&line_out, " \xc2\xb7 ");
    mmgr_line_put(&line_out, path);
    mmgr_line_ch(&line_out, ':');
    mmgr_line_decimal(&line_out, line, 0u);
    const CliReviewRow *const row = row_at(at);
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_ROW_PIECE, row->type);
    TEST_ASSERT_EQUAL_STRING(path, row->path);
    const unsigned long long how_length = CLI_UNITY_LENGTH(how);
    TEST_ASSERT_TRUE(row->length > (how_length + 1ULL + line_out.at));
    TEST_ASSERT_EQUAL_MEMORY(how, row->text, how_length);
    TEST_ASSERT_EQUAL_CHAR(' ', row->text[how_length]);
    CLI_TEST_ASSERT_TEXT(ends, row->text + row->length - line_out.at, line_out.at);
    const unsigned long long type_length = row->length - line_out.at - how_length - 1ULL;
    TEST_ASSERT_NULL(memor.chr(&(MemoriaCfg){.src = row->text + how_length + 1ULL, .val = ' ', .bytes = type_length}));
}

void setUp(void)
{
    cli_unity_begun();
    review_released(&s_open);
    memor.set(&(MemoriaCfg){.dst = &s_work, .val = 0, .bytes = EMBED_SIZEOF(s_work)});
    platform_text_begun(&s_files, CLI_REVIEW_TEXT, platform_place_g_review_owner, PLATFORM_TIER_MOVABLE);
}

void tearDown(void)
{
    platform_text_ended(&s_files);
    review_released(&s_open);
}

void test_a_changed_function_shows_its_head_then_the_lines_its_texts_share_take_out_and_put_in(void)
{
    file_touched("a.py", s_two, "def one():\n    return 2\n\n\ndef two():\n    return one()\n");
    rows_made();
    assert_types("PSRA");
    assert_head(0u, "changed", "one", "a.py", 1u);
    TEST_ASSERT_EQUAL_STRING("def one():", row_at(1u)->text);
    TEST_ASSERT_EQUAL_UINT(0u, row_at(1u)->line);
    TEST_ASSERT_EQUAL_STRING("    return 1", row_at(2u)->text);
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_NONE, row_at(2u)->line);
    TEST_ASSERT_EQUAL_STRING("    return 2", row_at(3u)->text);
    TEST_ASSERT_EQUAL_UINT(1u, row_at(3u)->line);
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_HOW_CHANGED, row_at(0u)->how);
}

void test_the_pieces_that_call_one_another_come_together_the_caller_first_and_a_gap_parts_the_groups(void)
{
    file_touched("a.py", s_two, "def one():\n    return 2\n\n\ndef two():\n    return one() + 1\n");
    file_touched("b.py", "def three():\n    return 3\n", "def three():\n    return 4\n");
    rows_made();
    assert_types("PSRAPSRAGPSRA");
    assert_head(0u, "changed", "two", "a.py", 5u);
    assert_head(4u, "changed", "one", "a.py", 1u);
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_ROW_GAP, row_at(8u)->type);
    assert_head(9u, "changed", "three", "b.py", 1u);
}

void test_an_added_function_puts_in_each_line_at_its_line_in_the_file(void)
{
    file_touched("c.py", EMBED_NULL, "\n\ndef three():\n    return 3\n");
    rows_made();
    assert_types("PAA");
    assert_head(0u, "added", "three", "c.py", 3u);
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_HOW_ADDED, row_at(0u)->how);
    TEST_ASSERT_EQUAL_UINT(2u, row_at(1u)->line);
    TEST_ASSERT_EQUAL_STRING("    return 3", row_at(2u)->text);
    TEST_ASSERT_EQUAL_UINT(3u, row_at(2u)->line);
    TEST_ASSERT_EQUAL_STRING("c.py", row_at(2u)->path);
}

void test_a_removed_function_takes_out_each_line_with_no_line_in_the_file(void)
{
    file_touched("a.py", s_two, "def two():\n    return 2\n");
    rows_made();
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_ROW_PIECE, row_at(0u)->type);
    unsigned int removed = 0u;
    const unsigned int rows = EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u);
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        const CliReviewRow *const row = row_at(at);
        if ((row->type == CLI_REVIEW_ROW_PIECE) && (row->how == CLI_REVIEW_HOW_REMOVED))
        {
            TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_ROW_REMOVED, row_at(at + 1u)->type);
            TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_NONE, row_at(at + 1u)->line);
            removed += 1u;
        }
    }
    TEST_ASSERT_EQUAL_UINT(1u, removed);
}

void test_a_file_named_apart_is_a_row_of_its_own_after_a_gap(void)
{
    file_touched("a.py", s_two, "def one():\n    return 2\n\n\ndef two():\n    return one()\n");
    file_touched("notes.zzz", "one\n", "two\n");
    rows_made();
    assert_types("PSRAGO");
    TEST_ASSERT_EQUAL_STRING("notes.zzz", row_at(5u)->text);
    TEST_ASSERT_EQUAL_STRING("notes.zzz", row_at(5u)->path);
}

// the cells of the bound's case: the pieces' texts at more than any of its files need, the calls and the comparison
static char s_texts[1u << 20u];
static unsigned int s_calls[CLI_REVIEW_CALLS];
static unsigned long long s_compared[(1u << 21u) / EMBED_SIZEOF(unsigned long long)];

void test_the_count_bounds_every_byte_that_the_comparison_puts_in_the_pieces_texts(void)
{
    file_touched("a.py",
                 "class Box:\r\n    def put(self):\r\n        return 1\r\n\r\n    def take(self):\r\n        pass\r\n",
                 "class Box:\r\n    def put(self):\r\n        return 2\r\n\r\n\r\ndef a_name_of_some_length():\r\n"
                 "    return Box()\r\n");
    file_touched("b.py", s_two, EMBED_NULL);
    file_touched("c.py", EMBED_NULL, s_two);
    TEST_ASSERT_NOT_NULL(platform_text_bytes(&s_files));
    CliReview *const review = &s_work.review;
    review->text = s_files.view;
    review->used = (unsigned int)platform_text_size(&s_files);
    review->text_capacity = (unsigned long long)review->used + 1ULL;
    const unsigned long long bound = cli_review_texts_bytes(review);
    TEST_ASSERT_TRUE(cli_review_compared_bytes() <= EMBED_SIZEOF(s_compared));
    review->texts = s_texts;
    review->texts_capacity = EMBED_SIZEOF(s_texts);
    review->call = s_calls;
    review->compared = s_compared;
    cli_review_compare(review);
    TEST_ASSERT_TRUE(review->pieces > 0u);
    TEST_ASSERT_TRUE(review->texts_used <= bound);
}

void test_the_bar_names_the_sides_and_the_close_leaves_no_rows(void)
{
    file_touched("a.py", s_two, s_two);
    rows_made();
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u));
    char out[256];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    EMBED_CALL(cli_review_row_table.sentence, CliReviewRowCfg, .part = CLI_REVIEW_SENTENCE_SIDES, .out = &line);
    CLI_TEST_ASSERT_TEXT(command_line_message("diff-view-open.last-commit-then-working"), out, line.at);
    line.at = 0ULL;
    EMBED_CALL(cli_review_row_table.sentence, CliReviewRowCfg, .part = CLI_REVIEW_SENTENCE_EMPTY, .out = &line);
    CLI_TEST_ASSERT_TEXT(command_line_message("diff-view-open.no-changes-since-commit"), out, line.at);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_opening.is_open, CliReviewOpenCfg, .root = EMBED_NULL));
    EMBED_CALL(cli_review_opening.close, CliReviewOpenCfg, .root = EMBED_NULL);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_opening.is_open, CliReviewOpenCfg, .root = EMBED_NULL));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_row_table.row, CliReviewRowCfg, .at = 0u, .row_out = &s_row));
}

// the end of the read that goes on, with why into `why_out` and whether a review is open into `open_out`
static int read_ended(const char *root, char *why_out, int *open_out)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int ended = 0;
    while (!ended && EMBED_CALL(cli_review_opening.reading, CliReviewOpenCfg, .root = EMBED_NULL) &&
           (clock_milliseconds() < until))
    {
        VerbaLinea why = {why_out, ERR_MSG_MAX_LEN, 0ULL};
        ended =
            EMBED_CALL(cli_review_opening.ended, CliReviewOpenCfg, .root = root, .err_msg = &why, .open_out = open_out);
        (void)mmgr_line_finish(&why);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return ended;
}

void test_a_worker_reads_the_change_and_the_last_ask_is_the_review_that_opens(void)
{
    static char s_repo[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    int open = 0;
    const char *const init[2] = {"init", "-q"};
    const char *const name[3] = {"config", "user.name", "t"};
    const char *const email[3] = {"config", "user.email", "t@t"};
    const char *const add[2] = {"add", "-A"};
    const char *const first[4] = {"commit", "-q", "-m", "first"};
    cli_unity_folder("review_read", s_repo);
    cli_unity_git(s_repo, init, 2u);
    cli_unity_git(s_repo, name, 3u);
    cli_unity_git(s_repo, email, 3u);
    cli_unity_file(s_repo, "a.py", s_two);
    cli_unity_git(s_repo, add, 2u);
    cli_unity_git(s_repo, first, 4u);
    cli_unity_file(s_repo, "a.py", "def one():\n    return 2\n\n\ndef two():\n    return one()\n");
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_opening.reading, CliReviewOpenCfg, .root = EMBED_NULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_opening.begin, CliReviewOpenCfg, .root = s_repo, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_opening.reading, CliReviewOpenCfg, .root = EMBED_NULL));
    // no review is open before the end of the read
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_opening.is_open, CliReviewOpenCfg, .root = EMBED_NULL));
    TEST_ASSERT_TRUE_MESSAGE(read_ended(s_repo, why, &open), why);
    TEST_ASSERT_TRUE_MESSAGE(open, why);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_opening.is_open, CliReviewOpenCfg, .root = EMBED_NULL));
    assert_types("PSRA");
    // a commit that the repository does not have gives a reason, and the open review stays
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_opening.begin, CliReviewOpenCfg, .root = s_repo,
                                .commit = "0123456789abcdef", .err_msg = &err_msg));
    TEST_ASSERT_TRUE(read_ended(s_repo, why, &open));
    TEST_ASSERT_FALSE(open);
    CLI_TEST_ASSERT_CONTAINS("0123456789abcdef", why);
    assert_types("PSRA");
    char id[64];
    VerbaLinea id_line = {id, EMBED_SIZEOF(id), 0ULL};
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_repo,
                                .request = (const char *const[]){"rev-parse", "HEAD"}, .count = 2u, .out = &id_line,
                                .err_msg = &err_msg));
    (void)mmgr_line_finish(&id_line);
    id[cellul.span_not(&(CatenaFinitaCfg){.src = id, .cap = id_line.at, .other = "\r\n"})] = '\0';
    // the ask of the commit takes the place of the ask before it
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_opening.begin, CliReviewOpenCfg, .root = s_repo,
                                .commit = "0123456789abcdef", .err_msg = &err_msg));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_review_opening.begin, CliReviewOpenCfg, .root = s_repo, .commit = id, .err_msg = &err_msg));
    TEST_ASSERT_TRUE_MESSAGE(read_ended(s_repo, why, &open), why);
    TEST_ASSERT_TRUE_MESSAGE(open, why);
    // the first commit puts the two functions in, each with its two lines
    TEST_ASSERT_NOT_EQUAL(0u, EMBED_CALL(cli_review_row_table.rows, CliReviewRowCfg, .at = 0u));
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_HOW_ADDED, row_at(0u)->how);
    // the read of a tree that the window left opens nothing
    TEST_ASSERT_TRUE(EMBED_CALL(cli_review_opening.begin, CliReviewOpenCfg, .root = s_repo, .err_msg = &err_msg));
    TEST_ASSERT_FALSE(read_ended("elsewhere", why, &open));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_opening.reading, CliReviewOpenCfg, .root = EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_REVIEW_HOW_ADDED, row_at(0u)->how);
    EMBED_CALL(cli_review_opening.close, CliReviewOpenCfg, .root = EMBED_NULL);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_review_opening.is_open, CliReviewOpenCfg, .root = EMBED_NULL));
}
