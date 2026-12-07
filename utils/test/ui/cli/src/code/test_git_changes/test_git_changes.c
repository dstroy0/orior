// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_changes.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_changes.c
//
// Each case makes its own repository in a folder of the case, with a first commit and changes after it. git
// runs there alone. The case checks that the folder holds its own repository before it sets its config or commits
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/command_line/pool.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_repo[CLI_PATH_MAX_LEN];
static unsigned int s_woken_count;

static void woken_counted(void)
{
    s_woken_count += 1u;
}

// git run in the case's repository with up to six words
static void git_run(const char *one, const char *two, const char *three, const char *four)
{
    const char *const words[4] = {one, two, three, four};
    unsigned int count = 0u;
    while ((count < 4u) && (words[count] != NULL))
    {
        count += 1u;
    }
    cli_unity_git(s_repo, words, count);
}

// The repository made: a.txt of three lines, b.txt, gone.txt, and sub/c.txt committed. Then a.txt changed in its
// second line with a fourth added, gone.txt taken out, and new.txt put in
static void repo_made(void)
{
    cli_unity_folder("changes_repo", s_repo);
    git_run("init", "-q", "-b", "main");
    char git[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_repo, .relative = ".git", .joined = git);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git),
                             "the case's folder holds its own repository");
    git_run("config", "user.name", "check", NULL);
    git_run("config", "user.email", "check@example.invalid", NULL);
    git_run("config", "commit.gpgsign", "false", NULL);
    cli_unity_file(s_repo, "a.txt", "one\ntwo\nthree\n");
    cli_unity_file(s_repo, "b.txt", "b\n");
    cli_unity_file(s_repo, "gone.txt", "x\n");
    char sub[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_repo, .relative = "sub", .joined = sub);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = sub));
    cli_unity_file(sub, "c.txt", "c\n");
    git_run("add", "-A", NULL, NULL);
    git_run("commit", "-q", "-m", "first");
    cli_unity_file(s_repo, "a.txt", "one\nTWO\nthree\nfour\n");
    char gone[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_repo, .relative = "gone.txt", .joined = gone);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = gone));
    cli_unity_file(s_repo, "new.txt", "n\n");
}

// the changes read again from the case's repository
static void read_again(void)
{
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_repo);
}

static unsigned int files_now(void)
{
    return EMBED_CALL(cli_changes.files, CliGitChangesCfg, .root = s_repo);
}

static unsigned int rows_now(void)
{
    return EMBED_CALL(cli_changes.rows, CliGitChangesCfg, .root = s_repo);
}

static unsigned int taken_now(void)
{
    return EMBED_CALL(cli_changes.taken, CliGitChangesCfg, .root = s_repo);
}

// the row at `at`, in a static row: NULL where there is none
static const CliChangedRow *row_at(unsigned int at)
{
    static CliChangedRow s_row;
    return EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = at, .row = &s_row) ? &s_row : NULL;
}

// the file row whose name is `name`: its place, the rows' count where none is
static unsigned int file_row(const char *name)
{
    const unsigned int rows = rows_now();
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        const CliChangedRow *const row = row_at(at);
        if ((row != NULL) && (row->type == CLI_CHANGES_ROW_FILE) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row->name, .other = name, .cap = CLI_PATH_MAX_LEN}))
        {
            return at;
        }
    }
    return rows;
}

// git's refusal of the last commit, pull, push or roll back, in a static text
static const char *refused(void)
{
    static char s_refusal[CLI_CHANGES_REFUSAL_MAX + 1u];
    (void)EMBED_CALL(cli_changes.refusal, CliGitChangesCfg, .text_out = s_refusal);
    return s_refusal;
}

// the message typed in place of the one there
static void message_typed(const char *text)
{
    char message[CLI_CHANGES_MESSAGE_MAX];
    while (EMBED_CALL(cli_changes.message, CliGitChangesCfg, .text_out = message) != 0ULL)
    {
        (void)EMBED_CALL(cli_changes.key, CliGitChangesCfg, .name = "Backspace");
    }
    EMBED_CALL(cli_changes.type, CliGitChangesCfg, .text = text, .size = CLI_UNITY_LENGTH(text));
}

void setUp(void)
{
    cli_unity_begun();
    s_woken_count = 0u;
    repo_made();
    read_again();
}

void tearDown(void)
{
    // the list and its parts let go
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = NULL);
}

// ---- the list ----

void test_the_list_has_each_changed_file_and_none_with_no_tree(void)
{
    TEST_ASSERT_EQUAL_UINT(3u, files_now());
    TEST_ASSERT_EQUAL_UINT(3u, rows_now());
    TEST_ASSERT_EQUAL_UINT(3u, taken_now());
    const CliChangedRow *const a = row_at(file_row("a.txt"));
    TEST_ASSERT_NOT_NULL(a);
    TEST_ASSERT_EQUAL_CHAR('M', a->state);
    TEST_ASSERT_TRUE(a->taken);
    TEST_ASSERT_TRUE(a->opens);
    TEST_ASSERT_FALSE(a->open);
    TEST_ASSERT_NULL(row_at(3u));
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = NULL);
    TEST_ASSERT_EQUAL_UINT(0u, files_now());
    TEST_ASSERT_EQUAL_UINT(0u, rows_now());
}

void test_a_file_left_out_stays_out_through_the_next_read_and_all_come_back(void)
{
    const unsigned int a = file_row("a.txt");
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a);
    TEST_ASSERT_EQUAL_UINT(2u, taken_now());
    TEST_ASSERT_FALSE(row_at(a)->taken);
    read_again();
    TEST_ASSERT_EQUAL_UINT(2u, taken_now());
    EMBED_CALL(cli_changes.take_all, CliGitChangesCfg, .root = s_repo, .on = 0);
    TEST_ASSERT_EQUAL_UINT(0u, taken_now());
    EMBED_CALL(cli_changes.take_all, CliGitChangesCfg, .root = s_repo, .on = 1);
    TEST_ASSERT_EQUAL_UINT(3u, taken_now());
    // a toggle past the rows does nothing
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = 99u);
    TEST_ASSERT_EQUAL_UINT(3u, taken_now());
}

void test_a_files_changes_open_under_its_row_and_close_again(void)
{
    const unsigned int a = file_row("a.txt");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = a));
    TEST_ASSERT_TRUE(row_at(a)->open);
    const unsigned int rows = rows_now();
    TEST_ASSERT_GREATER_THAN_UINT(3u, rows);
    // under the file, its change, then the lines it takes out and puts in
    const CliChangedRow *const hunk = row_at(a + 1u);
    TEST_ASSERT_EQUAL_UINT(CLI_CHANGES_ROW_HUNK, hunk->type);
    TEST_ASSERT_TRUE(hunk->taken);
    const CliChangedRow *const line = row_at(a + 2u);
    TEST_ASSERT_EQUAL_UINT(CLI_CHANGES_ROW_LINE, line->type);
    TEST_ASSERT_TRUE(line->gone);
    // a change row and a line row open nothing, and the row past the list opens nothing
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = a + 1u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = rows));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = a));
    TEST_ASSERT_EQUAL_UINT(3u, rows_now());
}

void test_a_line_left_out_takes_its_file_in_part_and_its_file_toggled_takes_it_whole(void)
{
    const unsigned int a = file_row("a.txt");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = a));
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a + 2u);
    TEST_ASSERT_FALSE(row_at(a + 2u)->taken);
    TEST_ASSERT_TRUE(row_at(a)->part);
    TEST_ASSERT_TRUE(row_at(a + 1u)->part);
    // the change toggled with a line out takes all its lines in, then all out, then all in
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a + 1u);
    TEST_ASSERT_TRUE(row_at(a + 1u)->taken);
    TEST_ASSERT_FALSE(row_at(a + 1u)->part);
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a + 1u);
    TEST_ASSERT_FALSE(row_at(a + 1u)->taken);
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a + 1u);
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a + 2u);
    // the file left out whole and taken whole: its lines' choices go
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a);
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a);
    TEST_ASSERT_TRUE(row_at(a)->taken);
    TEST_ASSERT_FALSE(row_at(a)->part);
}

// ---- the message and the commit ----

void test_the_message_types_and_erases(void)
{
    message_typed("first line");
    char message[CLI_CHANGES_MESSAGE_MAX];
    TEST_ASSERT_EQUAL_UINT64(10ULL, EMBED_CALL(cli_changes.message, CliGitChangesCfg, .text_out = message));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.key, CliGitChangesCfg, .name = "Backspace"));
    TEST_ASSERT_EQUAL_UINT64(9ULL, EMBED_CALL(cli_changes.message, CliGitChangesCfg, .text_out = message));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.key, CliGitChangesCfg, .name = "Enter"));
}

void test_a_commit_with_no_message_or_no_file_says_why(void)
{
    message_typed("");
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.commit, CliGitChangesCfg, .root = s_repo));
    TEST_ASSERT_EQUAL_STRING("The commit message is empty.", refused());
    message_typed("change");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = at);
    }
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.commit, CliGitChangesCfg, .root = s_repo));
    TEST_ASSERT_EQUAL_STRING("Select a file to commit.", refused());
}

void test_a_commit_takes_every_file_taken_and_leaves_the_rest(void)
{
    message_typed("change");
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = file_row("new.txt"));
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_changes.commit, CliGitChangesCfg, .root = s_repo), refused());
    read_again();
    TEST_ASSERT_EQUAL_UINT(1u, files_now());
    TEST_ASSERT_EQUAL_UINT(file_row("new.txt"), 0u);
}

void test_a_commit_in_part_takes_the_lines_taken_and_leaves_the_rest_changed(void)
{
    const unsigned int a = file_row("a.txt");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = a));
    // the line that puts in `four` left out: the last line row under the change
    unsigned int last = a + 1u;
    while ((row_at(last + 1u) != NULL) && (row_at(last + 1u)->type == CLI_CHANGES_ROW_LINE))
    {
        last += 1u;
    }
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = last);
    message_typed("in part");
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_changes.commit, CliGitChangesCfg, .root = s_repo), refused());
    read_again();
    TEST_ASSERT_EQUAL_UINT(1u, files_now());
    TEST_ASSERT_EQUAL_CHAR('M', row_at(file_row("a.txt"))->state);
}

// ---- the watch, the remote and the roll back ----

void test_a_stale_list_wakes_the_window_and_the_step_reads_it_again(void)
{
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = woken_counted);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 1));
    cli_unity_file(s_repo, "b.txt", "B\n");
    EMBED_CALL(cli_changes.stale, CliGitChangesCfg, .root = s_repo);
    TEST_ASSERT_EQUAL_UINT(1u, s_woken_count);
    // off, the step reads nothing, and the mark waits
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 0));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 1));
    TEST_ASSERT_EQUAL_UINT(4u, files_now());
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = NULL);
    EMBED_CALL(cli_changes.stale, CliGitChangesCfg, .root = s_repo);
    TEST_ASSERT_EQUAL_UINT(1u, s_woken_count);
}

void test_a_branch_that_follows_no_remote_neither_pulls_nor_pushes(void)
{
    unsigned int ahead = 9u;
    unsigned int behind = 9u;
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .root = s_repo, .ahead = &ahead, .behind = &behind));
    TEST_ASSERT_EQUAL_UINT(0u, ahead);
    TEST_ASSERT_EQUAL_UINT(0u, behind);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.pull, CliGitChangesCfg, .root = s_repo));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', refused()[0]);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.push, CliGitChangesCfg, .root = s_repo));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', refused()[0]);
}

void test_a_roll_back_arms_first_and_then_rolls_back_the_files_taken(void)
{
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = file_row("new.txt"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.rollback, CliGitChangesCfg, .root = s_repo, .now_ms = 1000ULL));
    // past its time, the roll back arms again
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.rollback, CliGitChangesCfg, .root = s_repo,
                                 .now_ms = 2000ULL + CLI_CHANGES_ROLLBACK_MS));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.rollback, CliGitChangesCfg, .root = s_repo,
                                .now_ms = 2100ULL + CLI_CHANGES_ROLLBACK_MS));
    read_again();
    TEST_ASSERT_EQUAL_UINT(1u, files_now());
    // nothing taken: nothing to roll back
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = 0u);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.rollback, CliGitChangesCfg, .root = s_repo, .now_ms = 5000ULL));
}

void test_a_files_menu_opens_with_its_rows_and_a_row_past_the_list_has_none(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.menu, CliGitChangesCfg, .at = file_row("a.txt")));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.menu, CliGitChangesCfg, .at = file_row("gone.txt")));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.menu, CliGitChangesCfg, .at = 99u));
}
