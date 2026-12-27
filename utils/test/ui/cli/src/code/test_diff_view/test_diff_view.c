// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_diff_view.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/diff_view.c
//
// Its cases come from the first suite test_diff_view.
//
// test_diff_view.c: two texts of a file side by side. The file against the last commit positions a row for each line.
// A changed line shows on both sides, an added line sits across from a gap, and shared lines stay level. The checks
// read the sentences of the bar, and the steps that wrap at the ends and start at the row in view.
//
// A file that the last commit lacks shows each line as added. A file with no change positions no row and gives its
// sentence. Each pair gives its texts and sentences: a commit and the file, and two commits with the older first.
// Also a commit and its first parent, the clipboard and the file, and two files. The view refuses a snapshot that the
// history lacks, and tells why.
//
// With white space set aside, lines that differ only in white space stay level. Its box goes off while structure is
// on, and orior's folder keeps the setting. Texts that differ too much give their sentence
#include "ui/cli/src/code/diff_view.h"
#include "ui/cli/src/code/git.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[PATH_MAX_LEN];

static char s_home[PATH_MAX_LEN];

static char s_out[1u << 16u];

static char s_error[1024];

static char s_first[64];

static char s_second[64];

static char s_far[2u][2200u * 8u];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    EMBED_CALL(cli_diff_view_source_err_msg.close, CliDiffViewSourceErrMsgCfg, .root = EMBED_NULL);
}

// git run at the root with the words sent, EMBED_NULL past the last: 1, or 0
static int git_ran(const char *one, const char *two, const char *three, const char *four)
{
    const char *const words[4] = {one, two, three, four};
    unsigned int count = 0u;
    while ((count < 4u) && (words[count] != EMBED_NULL))
    {
        count += 1u;
    }
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    const int ran = EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root,
                               .request = words, .count = count, .out = &out, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    return ran;
}

// a repository at the folder `name` with a.txt committed as `text`
static void repository_created(const char *name, const char *text)
{
    cli_unity_folder(name, s_root);
    TEST_ASSERT_TRUE(git_ran("init", "-q", "-b", "main"));
    TEST_ASSERT_TRUE(git_ran("config", "user.name", "t", EMBED_NULL));
    TEST_ASSERT_TRUE(git_ran("config", "user.email", "t@t", EMBED_NULL));
    cli_unity_file(s_root, "a.txt", text);
    TEST_ASSERT_TRUE(git_ran("add", ".", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(git_ran("commit", "-q", "-m", "first"));
}

// the id of the last commit into `id`, sized for 64 bytes
static void last_id(char *id)
{
    TEST_ASSERT_TRUE(git_ran("rev-parse", "HEAD", EMBED_NULL, EMBED_NULL));
    // the first line of what git wrote, at most 63 bytes
    const unsigned long long length = cellul.span_not(&(CatenaFinitaCfg){.src = s_out, .cap = 63u, .other = "\n"});
    memor.cpy(&(MemoriaCfg){.dst = id, .src = s_out, .bytes = length});
    id[length] = '\0';
}

// the view opened from `source` on `path`: what open answered
static int opened(unsigned int source, const char *path, const char *other_path, const char *id, const char *other_id)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    return EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = s_root, .source = source,
                      .path = path, .other_path = other_path, .id = id, .other_id = other_id, .err_msg = &err_msg);
}

// the row `at` is `type`, its left line `left`, EMBED_NULL for none, and its right `right`
static void row_is(unsigned int at, unsigned int type, const char *left, const char *right)
{
    CliDiffViewRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_diff_view_at_row_length.row, CliDiffViewAtRowLengthCfg, .at = at, .row = &row));
    TEST_ASSERT_EQUAL_UINT(type, row.type);
    TEST_ASSERT_EQUAL_INT(left != EMBED_NULL, row.has_left);
    TEST_ASSERT_EQUAL_INT(right != EMBED_NULL, row.has_right);
    const char *const texts[2] = {left, right};
    const unsigned short *const units[2] = {row.left_units, row.right_units};
    const unsigned long long counts[2] = {row.left_count, row.right_count};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        if (texts[side] == EMBED_NULL)
        {
            continue;
        }
        TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(texts[side]), counts[side]);
        for (unsigned long long unit = 0ULL; unit < counts[side]; unit += 1ULL)
        {
            TEST_ASSERT_EQUAL_UINT((unsigned char)texts[side][unit], units[side][unit]);
        }
    }
}

// the bar's text `part` reads `text`
static void bar_is(unsigned int part, const char *text)
{
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const read = EMBED_CALL(cli_diff_view_at_row_length.bar, CliDiffViewAtRowLengthCfg, .part = part,
                                        .length_out = &length, .text_out = copied);
    CLI_TEST_ASSERT_TEXT(text, read, length);
}

// the where sentence reads `text`
static void where_is(const char *text)
{
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const read = EMBED_CALL(cli_diff_view_at_row_length.where, CliDiffViewAtRowLengthCfg,
                                        .length_out = &length, .text_out = copied);
    CLI_TEST_ASSERT_TEXT(text, read, length);
}

// the body's sentence in place of rows reads `text`
static void empty_is(const char *text)
{
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const read = EMBED_CALL(cli_diff_view_at_row_length.empty, CliDiffViewAtRowLengthCfg,
                                        .length_out = &length, .text_out = copied);
    CLI_TEST_ASSERT_TEXT(text, read, length);
}

static unsigned int rows(void)
{
    return EMBED_CALL(cli_diff_view_at_row_length.rows, CliDiffViewAtRowLengthCfg, .at = 0u);
}

static unsigned int stepped(int direction, unsigned int at)
{
    return EMBED_CALL(cli_diff_view_at_row_length.step, CliDiffViewAtRowLengthCfg, .direction = direction, .at = at);
}

// the sides sentence of commit `older` against commit `newer`, or against the file as it is for EMBED_NULL, into
// `into`, sized for 256 bytes
static void commit_sides(char *into, const char *older, const char *newer)
{
    VerbaLinea line = {into, 256ULL, 0ULL};
    mmgr_line_put_n(&line, older, 7u);
    mmgr_line_put(&line, " by t, then ");
    if (newer != EMBED_NULL)
    {
        mmgr_line_put_n(&line, newer, 7u);
        mmgr_line_put(&line, " by t");
    }
    else
    {
        mmgr_line_put(&line, "working copy");
    }
    (void)mmgr_line_finish(&line);
}

void test_the_file_against_the_last_commit_positions_a_row_each_line(void)
{
    repository_created("diff_view_head", "one\ntwo\nthree\nfour\nfive\n");
    cli_unity_file(s_root, "a.txt", "one\nTWO\nthree\nfour\nFIVE\nsix\n");
    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_HEAD, "a.txt", EMBED_NULL, EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(7u, rows());
    row_is(0u, CLI_SAME, "one", "one");
    row_is(1u, CLI_CHANGED, "two", "TWO");
    row_is(2u, CLI_SAME, "three", "three");
    row_is(4u, CLI_CHANGED, "five", "FIVE");
    row_is(5u, CLI_DIFF_VIEW_ADDED, EMBED_NULL, "six");
    row_is(6u, CLI_SAME, "", "");
    CliDiffViewRow past;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_diff_view_at_row_length.row, CliDiffViewAtRowLengthCfg, .at = 7u, .row = &past));
    bar_is(CLI_DIFF_VIEW_BAR_LABEL, "a.txt");
    bar_is(CLI_DIFF_VIEW_BAR_SIDES, "last commit, then working copy");
    bar_is(CLI_DIFF_VIEW_BAR_SPACE, "Ignore whitespace");
    bar_is(CLI_DIFF_VIEW_BAR_STRUCTURE, "Compare by structure");
    where_is("change 1 of 2");
    empty_is("");
    unsigned long long length = 9ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    (void)EMBED_CALL(cli_diff_view_at_row_length.summary, CliDiffViewAtRowLengthCfg, .length_out = &length,
                     .text_out = copied);
    TEST_ASSERT_EQUAL_UINT64(0ULL, length);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_diff_view_at_row_length.marks, CliDiffViewAtRowLengthCfg, .at = 1u));
}

void test_the_steps_wrap_and_follow_the_row_in_view(void)
{
    repository_created("diff_view_steps", "one\ntwo\nthree\nfour\nfive\n");
    cli_unity_file(s_root, "a.txt", "one\nTWO\nthree\nfour\nFIVE\n");
    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_HEAD, "a.txt", EMBED_NULL, EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(1u, stepped(0, 0u));
    TEST_ASSERT_EQUAL_UINT(4u, stepped(1, 0u));
    where_is("change 2 of 2");
    TEST_ASSERT_EQUAL_UINT(1u, stepped(1, 0u));
    where_is("change 1 of 2");
    TEST_ASSERT_EQUAL_UINT(4u, stepped(-1, 0u));
    TEST_ASSERT_EQUAL_UINT(1u, stepped(0, 3u));
    where_is("change 1 of 2");
    TEST_ASSERT_EQUAL_UINT(4u, stepped(0, 5u));
    where_is("change 2 of 2");
}

void test_a_file_the_last_commit_lacks_puts_every_line_in(void)
{
    repository_created("diff_view_new", "one\n");
    cli_unity_file(s_root, "b.txt", "new\nlines\n");
    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_HEAD, "b.txt", EMBED_NULL, EMBED_NULL, EMBED_NULL));
    bar_is(CLI_DIFF_VIEW_BAR_SIDES, "not in the last commit");
    TEST_ASSERT_EQUAL_UINT(3u, rows());
    row_is(0u, CLI_DIFF_VIEW_ADDED, EMBED_NULL, "new");
    row_is(2u, CLI_DIFF_VIEW_ADDED, EMBED_NULL, "");
    where_is("change 1 of 1");
}

void test_a_file_that_does_not_differ_positions_no_row(void)
{
    repository_created("diff_view_same", "one\ntwo\n");
    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_HEAD, "a.txt", EMBED_NULL, EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, rows());
    empty_is("No changes since the last commit.");
    where_is("");
    TEST_ASSERT_EQUAL_UINT(0u, stepped(1, 0u));
}

void test_commits_parents_the_clipboard_and_files_pair_their_texts(void)
{
    repository_created("diff_view_commits", "one\n");
    last_id(s_first);
    cli_unity_file(s_root, "a.txt", "two\n");
    TEST_ASSERT_TRUE(git_ran("commit", "-q", "-am", "second"));
    last_id(s_second);
    cli_unity_file(s_root, "a.txt", "three\n");
    char sides[256];

    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_COMMIT, "a.txt", EMBED_NULL, s_first, EMBED_NULL));
    row_is(0u, CLI_CHANGED, "one", "three");
    commit_sides(sides, s_first, EMBED_NULL);
    bar_is(CLI_DIFF_VIEW_BAR_SIDES, sides);

    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_COMMITS, "a.txt", EMBED_NULL, s_second, s_first));
    row_is(0u, CLI_CHANGED, "one", "two");
    commit_sides(sides, s_first, s_second);
    bar_is(CLI_DIFF_VIEW_BAR_SIDES, sides);

    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_PARENT, "a.txt", EMBED_NULL, s_second, EMBED_NULL));
    row_is(0u, CLI_CHANGED, "one", "two");
    VerbaLinea line = {sides, EMBED_SIZEOF(sides), 0ULL};
    mmgr_line_put_n(&line, s_first, 7u);
    mmgr_line_put(&line, ", then ");
    mmgr_line_put_n(&line, s_second, 7u);
    mmgr_line_put(&line, " by t");
    (void)mmgr_line_finish(&line);
    bar_is(CLI_DIFF_VIEW_BAR_SIDES, sides);

    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = s_root,
                                .source = CLI_DIFF_VIEW_CLIPBOARD, .path = "a.txt", .text = "three\n", .size = 6ULL,
                                .err_msg = &err_msg));
    bar_is(CLI_DIFF_VIEW_BAR_SIDES, "clipboard, then file");
    empty_is("The two texts are identical.");

    cli_unity_file(s_root, "b.txt", "three\nmore\n");
    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_FILES, "a.txt", "b.txt", EMBED_NULL, EMBED_NULL));
    bar_is(CLI_DIFF_VIEW_BAR_LABEL, "a.txt \xc2\xb7 b.txt");
    // the label names the two files in their order, and the sides sentence repeats neither
    bar_is(CLI_DIFF_VIEW_BAR_SIDES, "");
    row_is(1u, CLI_DIFF_VIEW_ADDED, EMBED_NULL, "more");

    TEST_ASSERT_FALSE(EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = s_root,
                                 .source = CLI_DIFF_VIEW_SNAPSHOT, .path = "a.txt", .at_ms = 1ULL,
                                 .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, err_msg.at);
    TEST_ASSERT_EQUAL_UINT(0u, rows());
}

// what begin answered for `source` on a.txt, with whether the view opened at once into `open`
static int begun(unsigned int source, const char *id, const char *other_id, int *open)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    const int answer = EMBED_CALL(cli_diff_view_source_err_msg.begin, CliDiffViewSourceErrMsgCfg, .root = s_root,
                                  .source = source, .path = "a.txt", .other_path = "b.txt", .id = id,
                                  .other_id = other_id, .err_msg = &err_msg, .open_out = open);
    (void)mmgr_line_finish(&err_msg);
    return answer;
}

// The end of the reads that go on, for the tree at `root`. It gives what ended answered. Whether the view is open goes
// into `open`, and why into s_error
static int waited(const char *root, int *open)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int ended = 0;
    while (!ended && EMBED_CALL(cli_diff_view_source_err_msg.reading, CliDiffViewSourceErrMsgCfg, .root = EMBED_NULL) &&
           (clock_milliseconds() < until))
    {
        VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
        ended = EMBED_CALL(cli_diff_view_source_err_msg.ended, CliDiffViewSourceErrMsgCfg, .root = root,
                           .err_msg = &err_msg, .open_out = open);
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return ended;
}

void test_a_worker_reads_git_and_the_last_ask_is_the_comparison_that_opens(void)
{
    int open = 1;
    char sides[256];
    repository_created("diff_view_worker", "one\n");
    last_id(s_first);
    cli_unity_file(s_root, "a.txt", "two\n");
    TEST_ASSERT_TRUE(git_ran("commit", "-q", "-am", "second"));
    last_id(s_second);
    cli_unity_file(s_root, "a.txt", "three\n");
    cli_unity_file(s_root, "b.txt", "three\nmore\n");
    // the call comes back with no view open, and the end of the read opens it
    TEST_ASSERT_FALSE(EMBED_CALL(cli_diff_view_source_err_msg.reading, CliDiffViewSourceErrMsgCfg, .root = EMBED_NULL));
    TEST_ASSERT_TRUE(begun(CLI_DIFF_VIEW_HEAD, EMBED_NULL, EMBED_NULL, &open));
    TEST_ASSERT_FALSE(open);
    TEST_ASSERT_EQUAL_UINT(0u, rows());
    TEST_ASSERT_TRUE(waited(s_root, &open));
    TEST_ASSERT_TRUE(open);
    row_is(0u, CLI_CHANGED, "two", "three");
    // an ask after the first takes its place
    TEST_ASSERT_TRUE(begun(CLI_DIFF_VIEW_COMMIT, s_first, EMBED_NULL, &open));
    TEST_ASSERT_TRUE(begun(CLI_DIFF_VIEW_COMMITS, s_second, s_first, &open));
    TEST_ASSERT_TRUE(waited(s_root, &open));
    TEST_ASSERT_TRUE(open);
    row_is(0u, CLI_CHANGED, "one", "two");
    commit_sides(sides, s_first, s_second);
    bar_is(CLI_DIFF_VIEW_BAR_SIDES, sides);
    // a comparison that needs no git opens at once, and the read that goes on does not take its place
    TEST_ASSERT_TRUE(begun(CLI_DIFF_VIEW_HEAD, EMBED_NULL, EMBED_NULL, &open));
    TEST_ASSERT_TRUE(begun(CLI_DIFF_VIEW_FILES, EMBED_NULL, EMBED_NULL, &open));
    TEST_ASSERT_TRUE(open);
    TEST_ASSERT_FALSE(waited(s_root, &open));
    bar_is(CLI_DIFF_VIEW_BAR_LABEL, "a.txt \xc2\xb7 b.txt");
    // a read for a tree that the window left opens nothing
    TEST_ASSERT_TRUE(begun(CLI_DIFF_VIEW_HEAD, EMBED_NULL, EMBED_NULL, &open));
    TEST_ASSERT_FALSE(waited("another", &open));
    bar_is(CLI_DIFF_VIEW_BAR_LABEL, "a.txt \xc2\xb7 b.txt");
    // a commit that git does not have gives why, and no view stays open
    TEST_ASSERT_TRUE(begun(CLI_DIFF_VIEW_COMMIT, "1234567890123456789012345678901234567890", EMBED_NULL, &open));
    TEST_ASSERT_TRUE(waited(s_root, &open));
    TEST_ASSERT_FALSE(open);
    TEST_ASSERT_NOT_EQUAL(0, s_error[0]);
    TEST_ASSERT_EQUAL_UINT(0u, rows());
    TEST_ASSERT_FALSE(EMBED_CALL(cli_diff_view_source_err_msg.reading, CliDiffViewSourceErrMsgCfg, .root = EMBED_NULL));
}

void test_white_space_set_aside_positions_lines_level_and_saves_its_setting(void)
{
    cli_unity_folder("diff_view_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    EMBED_CALL(cli_diff_view_option_on.begin, CliDiffViewOptionOnCfg, .entries = EMBED_NULL);
    repository_created("diff_view_space", "a b\nc\n");
    cli_unity_file(s_root, "a.txt", "a   b \nc\n");
    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_HEAD, "a.txt", EMBED_NULL, EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(3u, rows());
    int on = 1;
    int enabled = 0;
    EMBED_CALL(cli_diff_view_option_on.option_get, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_SPACE, .on_out = &on,
               .enabled_out = &enabled);
    TEST_ASSERT_FALSE(on);
    TEST_ASSERT_TRUE(enabled);
    EMBED_CALL(cli_diff_view_option_on.option_get, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_STRUCTURE,
               .on_out = &on, .enabled_out = &enabled);
    TEST_ASSERT_FALSE(enabled);
    (void)EMBED_CALL(cli_diff_view_option_on.option_toggle, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_SPACE,
                     .at = 1u);
    EMBED_CALL(cli_diff_view_option_on.option_get, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_SPACE, .on_out = &on,
               .enabled_out = &enabled);
    TEST_ASSERT_TRUE(on);
    TEST_ASSERT_EQUAL_UINT(0u, rows());
    empty_is("No changes since the last commit.");
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_home, .owner = g_diff_view_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    char space[32];
    TEST_ASSERT_EQUAL_STRING(
        "aside", state_entry_value(&(StateEntryCfg){
                     .entries = &entries, .key = "diff-space", .out = space, .capacity = EMBED_SIZEOF(space)}));
    EMBED_CALL(cli_diff_view_option_on.begin, CliDiffViewOptionOnCfg, .entries = &entries);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    (void)EMBED_CALL(cli_diff_view_option_on.option_toggle, CliDiffViewOptionOnCfg, .option = CLI_DIFF_VIEW_SPACE,
                     .at = 0u);
    TEST_ASSERT_EQUAL_UINT(3u, rows());
    row_is(0u, CLI_CHANGED, "a b", "a   b ");
}

void test_texts_too_far_apart_answer_their_sentence(void)
{
    VerbaLinea then = {s_far[0], EMBED_SIZEOF(s_far[0]), 0ULL};
    VerbaLinea now = {s_far[1], EMBED_SIZEOF(s_far[1]), 0ULL};
    for (unsigned int line = 0u; line < 2200u; line += 1u)
    {
        mmgr_line_put(&then, "a");
        mmgr_line_decimal(&then, line, 1u);
        mmgr_line_put(&then, "\n");
        mmgr_line_put(&now, "b");
        mmgr_line_decimal(&now, line, 1u);
        mmgr_line_put(&now, "\n");
    }
    (void)mmgr_line_finish(&then);
    (void)mmgr_line_finish(&now);
    repository_created("diff_view_far", s_far[0]);
    cli_unity_file(s_root, "a.txt", s_far[1]);
    TEST_ASSERT_TRUE(opened(CLI_DIFF_VIEW_HEAD, "a.txt", EMBED_NULL, EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, rows());
    empty_is("The two files are too different to show side by side.");
}
