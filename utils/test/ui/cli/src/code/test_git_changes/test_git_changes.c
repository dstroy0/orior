// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_changes.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_changes.c
//
// Each case makes its own repository in a folder of the case, with a first commit and changes after it. git
// runs there alone. The case checks that the folder holds its own repository before it sets its config or commits
//
// The source compiles here too, under a stand-in of the pool's guard that refuses the temporary or movable cell a case
// names
#include "includes/base/pool/pool.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/typed.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/editor/files.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the temporary and the movable cell at the counts that the pool refuses, none where 0
static unsigned int s_temporary_refused;
static unsigned int s_temporary_taken;
// where 1, the pool refuses every temporary cell
static int s_temporary_all;
static unsigned int s_movable_refused;
static unsigned int s_movable_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_temporary_taken += 1u;
    return ((s_temporary_taken == s_temporary_refused) || s_temporary_all)
               ? EMBED_NULL
               : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    s_movable_taken += 1u;
    return (s_movable_taken == s_movable_refused) ? EMBED_NULL : g_platform_guard->movable_buf_alloc(size, owner);
}

#define g_platform_guard s_test_guard
#include "ui/cli/src/code/git_changes.c"
#undef g_platform_guard

// the next temporary or movable cell that the source takes, `count` on from now: refused
static void temporary_refused(unsigned int count)
{
    s_temporary_taken = 0u;
    s_temporary_refused = count;
}

static void movable_refused(unsigned int count)
{
    s_movable_taken = 0u;
    s_movable_refused = count;
}

static char s_repo[PATH_MAX_LEN];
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
    while ((count < 4u) && (words[count] != EMBED_NULL))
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
    char git[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_repo, .relative = ".git", .joined = git);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git),
                             "the case's folder holds its own repository");
    git_run("config", "user.name", "check", EMBED_NULL);
    git_run("config", "user.email", "check@example.invalid", EMBED_NULL);
    git_run("config", "commit.gpgsign", "false", EMBED_NULL);
    cli_unity_file(s_repo, "a.txt", "one\ntwo\nthree\n");
    cli_unity_file(s_repo, "b.txt", "b\n");
    cli_unity_file(s_repo, "gone.txt", "x\n");
    char sub[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_repo, .relative = "sub", .joined = sub);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = sub));
    cli_unity_file(sub, "c.txt", "c\n");
    git_run("add", "-A", EMBED_NULL, EMBED_NULL);
    git_run("commit", "-q", "-m", "first");
    cli_unity_file(s_repo, "a.txt", "one\nTWO\nthree\nfour\n");
    char gone[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_repo, .relative = "gone.txt", .joined = gone);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = gone));
    cli_unity_file(s_repo, "new.txt", "n\n");
}

// the changes read again from the case's repository
static void read_again(void)
{
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_repo);
}

// the steps of the pane run until one puts a read of a worker in place, for 20 seconds at most
static int step_placed(void)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int placed = 0;
    while (!placed && (clock_milliseconds() < until))
    {
        placed = EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 1);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return placed;
}

// The act `which` at `now_ms` run to its end, and the changes then read again. 1 where git did it, and 0 where it did
// not begin or git refused it
static int act_done(unsigned int which, unsigned long long now_ms)
{
    if (EMBED_CALL(cli_changes.act, CliGitChangesCfg, .root = s_repo, .which = which, .now_ms = now_ms) !=
        CLI_CHANGES_ACT_BEGUN)
    {
        return 0;
    }
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    unsigned int ended = 0u;
    int acted = CLI_CHANGES_ACTED_NONE;
    while ((acted == CLI_CHANGES_ACTED_NONE) && (clock_milliseconds() < until))
    {
        acted = EMBED_CALL(cli_changes.acted, CliGitChangesCfg, .which_out = &ended);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = s_repo);
    return (acted == CLI_CHANGES_ACTED_DONE) && (ended == which);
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

// the row at `at`, in a static row: EMBED_NULL where there is none
static const CliChangedRow *row_at(unsigned int at)
{
    static CliChangedRow s_row;
    return EMBED_CALL(cli_changes.row, CliGitChangesCfg, .at = at, .row = &s_row) ? &s_row : EMBED_NULL;
}

// the file row whose name is `name`: its place, the rows' count where none is
static unsigned int file_row(const char *name)
{
    const unsigned int rows = rows_now();
    for (unsigned int at = 0u; at < rows; at += 1u)
    {
        const CliChangedRow *const row = row_at(at);
        if ((row != EMBED_NULL) && (row->type == CLI_CHANGES_ROW_FILE) &&
            cellul.eq(&(CatenaFinitaCfg){.src = row->name, .other = name, .cap = PATH_MAX_LEN}))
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
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_guard.movable_buf_alloc = movable_given;
    s_temporary_refused = 0u;
    s_temporary_all = 0;
    s_movable_refused = 0u;
    s_woken_count = 0u;
    repo_made();
    read_again();
}

void tearDown(void)
{
    s_temporary_refused = 0u;
    s_temporary_all = 0;
    s_movable_refused = 0u;
    // the list and its parts let go
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = EMBED_NULL);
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
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = EMBED_NULL);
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
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_COMMIT, 0ULL));
    TEST_ASSERT_EQUAL_STRING("The commit message is empty.", refused());
    message_typed("change");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = at);
    }
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_COMMIT, 0ULL));
    TEST_ASSERT_EQUAL_STRING("Select a file to commit.", refused());
}

void test_a_commit_takes_every_file_taken_and_leaves_the_rest(void)
{
    message_typed("change");
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = file_row("new.txt"));
    TEST_ASSERT_TRUE_MESSAGE(act_done(CLI_CHANGES_COMMIT, 0ULL), refused());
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
    while ((row_at(last + 1u) != EMBED_NULL) && (row_at(last + 1u)->type == CLI_CHANGES_ROW_LINE))
    {
        last += 1u;
    }
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = last);
    message_typed("in part");
    TEST_ASSERT_TRUE_MESSAGE(act_done(CLI_CHANGES_COMMIT, 0ULL), refused());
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
    // the step gives the read to a worker, and the list stays as it was until a later step
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 1));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.reading, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_EQUAL_UINT(3u, files_now());
    TEST_ASSERT_TRUE(step_placed());
    // the worker woke the window at its end
    TEST_ASSERT_EQUAL_UINT(2u, s_woken_count);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.reading, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_EQUAL_UINT(4u, files_now());
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 1));
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = EMBED_NULL);
    EMBED_CALL(cli_changes.stale, CliGitChangesCfg, .root = s_repo);
    TEST_ASSERT_EQUAL_UINT(2u, s_woken_count);
}

void test_changes_asked_for_come_with_the_choices_of_the_reader(void)
{
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = file_row("a.txt"));
    TEST_ASSERT_EQUAL_UINT(2u, taken_now());
    cli_unity_file(s_repo, "b.txt", "B\n");
    EMBED_CALL(cli_changes.ask, CliGitChangesCfg, .root = s_repo);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.reading, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_EQUAL_UINT(3u, files_now());
    TEST_ASSERT_TRUE(step_placed());
    TEST_ASSERT_EQUAL_UINT(4u, files_now());
    TEST_ASSERT_EQUAL_UINT(3u, taken_now());
    // with no tree the list empties at once
    EMBED_CALL(cli_changes.ask, CliGitChangesCfg, .root = EMBED_NULL);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.reading, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_EQUAL_UINT(0u, files_now());
}

void test_a_direct_read_takes_the_place_of_the_one_a_worker_has(void)
{
    EMBED_CALL(cli_changes.ask, CliGitChangesCfg, .root = s_repo);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 1));
    cli_unity_file(s_repo, "b.txt", "B\n");
    read_again();
    TEST_ASSERT_EQUAL_UINT(4u, files_now());
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.reading, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 1));
    TEST_ASSERT_EQUAL_UINT(4u, files_now());
}

void test_a_read_of_a_tree_that_the_window_left_goes_nowhere(void)
{
    EMBED_CALL(cli_changes.ask, CliGitChangesCfg, .root = s_repo);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = s_repo, .on = 1));
    cli_unity_file(s_repo, "b.txt", "B\n");
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while (EMBED_CALL(cli_changes.reading, CliGitChangesCfg, .at = 0u) && (clock_milliseconds() < until))
    {
        TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = "elsewhere", .on = 0));
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.reading, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_EQUAL_UINT(3u, files_now());
}

void test_a_branch_that_follows_no_remote_neither_pulls_nor_pushes(void)
{
    unsigned int ahead = 9u;
    unsigned int behind = 9u;
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .root = s_repo, .ahead = &ahead, .behind = &behind));
    TEST_ASSERT_EQUAL_UINT(0u, ahead);
    TEST_ASSERT_EQUAL_UINT(0u, behind);
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_PULL, 0ULL));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', refused()[0]);
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_PUSH, 0ULL));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', refused()[0]);
}

void test_a_roll_back_arms_first_and_then_rolls_back_the_files_taken(void)
{
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = file_row("new.txt"));
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_ROLLBACK, 1000ULL));
    // past its time, the roll back arms again
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_ROLLBACK, 2000ULL + CLI_CHANGES_ROLLBACK_MS));
    TEST_ASSERT_TRUE(act_done(CLI_CHANGES_ROLLBACK, 2100ULL + CLI_CHANGES_ROLLBACK_MS));
    read_again();
    TEST_ASSERT_EQUAL_UINT(1u, files_now());
    // nothing taken: nothing to roll back
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = 0u);
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_ROLLBACK, 5000ULL));
}

void test_a_files_menu_opens_with_its_rows_and_a_row_past_the_list_has_none(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.menu, CliGitChangesCfg, .at = file_row("a.txt")));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.menu, CliGitChangesCfg, .at = file_row("gone.txt")));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.menu, CliGitChangesCfg, .at = 99u));
}

// ---- parts across reads ----

// the rows under the file `name`, its changes and their lines
static unsigned int rows_under(const char *name)
{
    const unsigned int file = file_row(name);
    unsigned int under = 0u;
    while ((row_at(file + under + 1u) != EMBED_NULL) && (row_at(file + under + 1u)->type != CLI_CHANGES_ROW_FILE))
    {
        under += 1u;
    }
    return under;
}

void test_an_open_part_stays_open_through_a_read_and_closes_where_its_file_goes(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row("a.txt")));
    const unsigned int under = rows_under("a.txt");
    TEST_ASSERT_GREATER_THAN_UINT(0u, under);
    read_again();
    TEST_ASSERT_EQUAL_UINT(under, rows_under("a.txt"));
    // the file changes on disk: the part keeps the store's text, and stays open
    cli_unity_file(s_repo, "a.txt", "zero\none\nTWO\nthree\nfour\n");
    read_again();
    TEST_ASSERT_EQUAL_UINT(under, rows_under("a.txt"));
    // the file as committed: no longer in the list, its part goes
    cli_unity_file(s_repo, "a.txt", "one\ntwo\nthree\n");
    read_again();
    TEST_ASSERT_EQUAL_UINT(2u, files_now());
}

void test_every_line_of_a_part_out_leaves_its_file_out_and_one_in_takes_it_again(void)
{
    const unsigned int a = file_row("a.txt");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = a));
    const unsigned int under = rows_under("a.txt");
    for (unsigned int at = 1u; at <= under; at += 1u)
    {
        if (row_at(a + at)->type == CLI_CHANGES_ROW_LINE)
        {
            EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a + at);
        }
    }
    TEST_ASSERT_FALSE(row_at(a)->taken);
    TEST_ASSERT_FALSE(row_at(a)->part);
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a + 2u);
    TEST_ASSERT_TRUE(row_at(a)->taken);
    // the file comes back whole: its lines were all in once it went out
    TEST_ASSERT_FALSE(row_at(a)->part);
}

void test_a_file_open_in_a_view_shows_the_views_text(void)
{
    static const char s_key[] = "check:changes-a";
    EditorShape shape;
    static const char s_text[] = "one\nTWO\nthree\nfour\nfive\n";
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = s_text,
                                .size = EMBED_SIZEOF(s_text) - 1u, .shape = &shape));
    // the window opens a view by its path in the tree
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_key, .path = "a.txt"));
    const unsigned int a = file_row("a.txt");
    const int opened = EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = a);
    const unsigned int under = rows_under("a.txt");
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = EMBED_NULL);
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
    TEST_ASSERT_TRUE(opened);
    // the view's text puts in two lines past the file's one
    TEST_ASSERT_GREATER_THAN_UINT(4u, under);
}

// ---- refusals ----

void test_a_roll_back_that_git_refuses_says_why_for_each_file(void)
{
    // git refuses to write while another process takes its index
    char lock[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_repo, .relative = ".git/index.lock", .joined = lock);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = lock,
                                .bytes = "", .size = 0ULL));
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = file_row("new.txt"));
    (void)act_done(CLI_CHANGES_ROLLBACK, 1000ULL);
    const int rolled = act_done(CLI_CHANGES_ROLLBACK, 1100ULL);
    const char *const why = refused();
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = lock);
    TEST_ASSERT_TRUE(rolled);
    TEST_ASSERT_NOT_NULL(cellul.chr(&(CatenaFinitaCfg){.src = why, .cap = CLI_CHANGES_REFUSAL_MAX, .byte = '\n'}));
    // with no file taken, nothing rolls back
    EMBED_CALL(cli_changes.take_all, CliGitChangesCfg, .root = s_repo, .on = 0);
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_ROLLBACK, 1200ULL));
}

void test_a_commit_or_a_pull_with_no_cell_does_nothing(void)
{
    message_typed("no cell");
    s_temporary_all = 1;
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_COMMIT, 0ULL));
    s_temporary_all = 1;
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_PULL, 0ULL));
    s_temporary_all = 0;
    // the part's cell refused as it opens
    movable_refused(1u);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row("a.txt")));
}

void test_a_file_with_no_text_or_a_head_past_its_room_opens_nothing(void)
{
    // a file of bytes that are not text
    char bin[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_repo, .relative = "bin.dat", .joined = bin);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = bin,
                                .bytes = "a\0b\0", .size = 4ULL));
    // a file whose last commit is past the room of a head
    static char s_large[CHANGES_TEXT_MAX + 64u];
    memor.set(&(MemoriaCfg){.dst = s_large, .val = 'l', .bytes = EMBED_SIZEOF(s_large) - 1u});
    for (unsigned int at = 63u; at < EMBED_SIZEOF(s_large) - 1u; at += 64u)
    {
        s_large[at] = '\n';
    }
    cli_unity_file(s_repo, "large.txt", s_large);
    git_run("add", "large.txt", EMBED_NULL, EMBED_NULL);
    git_run("commit", "-q", "-m", "large");
    s_large[0] = 'L';
    cli_unity_file(s_repo, "large.txt", s_large);
    read_again();
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row("bin.dat")));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row("large.txt")));
}

void test_parts_past_their_max_open_no_more(void)
{
    char name[16];
    for (unsigned int at = 0u; at <= CHANGES_PARTS_MAX; at += 1u)
    {
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, "p");
        mmgr_line_decimal(&line, at, 2u);
        mmgr_line_put(&line, ".txt");
        (void)mmgr_line_finish(&line);
        cli_unity_file(s_repo, name, "one\n");
    }
    git_run("add", "-A", EMBED_NULL, EMBED_NULL);
    git_run("commit", "-q", "-m", "parts");
    for (unsigned int at = 0u; at <= CHANGES_PARTS_MAX; at += 1u)
    {
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, "p");
        mmgr_line_decimal(&line, at, 2u);
        mmgr_line_put(&line, ".txt");
        (void)mmgr_line_finish(&line);
        cli_unity_file(s_repo, name, "two\n");
    }
    read_again();
    unsigned int opened = 0u;
    for (unsigned int at = 0u; at <= CHANGES_PARTS_MAX; at += 1u)
    {
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&line, "p");
        mmgr_line_decimal(&line, at, 2u);
        mmgr_line_put(&line, ".txt");
        (void)mmgr_line_finish(&line);
        opened += EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row(name)) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(CHANGES_PARTS_MAX, opened);
}

// ---- a remote followed ----

void test_a_branch_that_follows_a_remote_counts_its_commits_and_pushes_and_pulls(void)
{
    char remote[PATH_MAX_LEN];
    cli_unity_folder("changes_remote", remote);
    const char *const bare[4] = {"init", "-q", "--bare", remote};
    cli_unity_git(remote, bare, 4u);
    git_run("remote", "add", "origin", remote);
    const char *const push[5] = {"push", "-q", "-u", "origin", "main"};
    cli_unity_git(s_repo, push, 5u);
    read_again();
    unsigned int ahead = 9u;
    unsigned int behind = 9u;
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .root = s_repo, .ahead = &ahead, .behind = &behind));
    TEST_ASSERT_EQUAL_UINT(0u, ahead);
    message_typed("ahead");
    TEST_ASSERT_TRUE_MESSAGE(act_done(CLI_CHANGES_COMMIT, 0ULL), refused());
    read_again();
    (void)EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .root = s_repo, .ahead = &ahead, .behind = &behind);
    TEST_ASSERT_EQUAL_UINT(1u, ahead);
    TEST_ASSERT_TRUE_MESSAGE(act_done(CLI_CHANGES_PUSH, 0ULL), refused());
    (void)EMBED_CALL(cli_changes.sync, CliGitChangesCfg, .root = s_repo, .ahead = &ahead, .behind = &behind);
    TEST_ASSERT_EQUAL_UINT(0u, ahead);
    TEST_ASSERT_TRUE_MESSAGE(act_done(CLI_CHANGES_PULL, 0ULL), refused());
}

// ---- more of the parts ----

void test_a_part_closed_before_another_moves_the_other_up(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row("a.txt")));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row("new.txt")));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row("a.txt")));
    TEST_ASSERT_FALSE(row_at(file_row("a.txt"))->open);
    TEST_ASSERT_TRUE(row_at(file_row("new.txt"))->open);
}

// whether git exits with 0 for the words, run in the case's repository
static int git_succeeds(const char *const *words, unsigned int count)
{
    const char *line[8] = {"git"};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        line[at + 1u] = words[at];
    }
    line[count + 1u] = EMBED_NULL;
    RunResult *const run_result = run_result_alloc();
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int succeeded =
        EMBED_CALL(words_internal.run, WordsCtx, .words = line, .folder = s_repo, .settings = EMBED_NULL, .count = 0u,
                   .run_result = run_result, .err_msg = &err_msg) &&
        (run_result->code == 0);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    return succeeded;
}

// A file taken in part and then taken from the tree: its part closes at the next read, and the commit takes the file
// out. The part's text, which the store kept, does not come back as the file
void test_a_part_whose_file_goes_from_the_tree_closes_and_the_commit_takes_the_file_out(void)
{
    const unsigned int a = file_row("a.txt");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = a));
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = a + 2u);
    TEST_ASSERT_TRUE(row_at(a)->part);
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_repo, .relative = "a.txt", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path));
    read_again();
    const CliChangedRow *const gone = row_at(file_row("a.txt"));
    TEST_ASSERT_EQUAL_CHAR('D', gone->state);
    TEST_ASSERT_FALSE(gone->open);
    TEST_ASSERT_FALSE(gone->part);
    message_typed("a goes");
    TEST_ASSERT_TRUE_MESSAGE(act_done(CLI_CHANGES_COMMIT, 0ULL), refused());
    const char *const in_head[3] = {"cat-file", "-e", "HEAD:a.txt"};
    TEST_ASSERT_FALSE_MESSAGE(git_succeeds(in_head, 3u), "the commit takes a.txt out");
}

void test_a_head_with_no_cell_opens_nothing_and_all_taken_with_no_list_does_nothing(void)
{
    temporary_refused(1u);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.open, CliGitChangesCfg, .root = s_repo, .at = file_row("a.txt")));
    s_temporary_refused = 0u;
    EMBED_CALL(cli_changes.read, CliGitChangesCfg, .root = EMBED_NULL);
    EMBED_CALL(cli_changes.take_all, CliGitChangesCfg, .root = s_repo, .on = 1);
    TEST_ASSERT_EQUAL_UINT(0u, taken_now());
}

void test_an_act_goes_on_while_the_window_does_and_no_second_one_begins(void)
{
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = woken_counted);
    message_typed("first act");
    TEST_ASSERT_EQUAL_INT(CLI_CHANGES_ACT_BEGUN,
                          EMBED_CALL(cli_changes.act, CliGitChangesCfg, .root = s_repo, .which = CLI_CHANGES_COMMIT));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.acting, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_EQUAL_INT(CLI_CHANGES_ACT_REFUSED,
                          EMBED_CALL(cli_changes.act, CliGitChangesCfg, .root = s_repo, .which = CLI_CHANGES_PUSH));
    TEST_ASSERT_EQUAL_STRING(command_line_message("git-changes.git-still-runs"), refused());
    // the message that the reader types on stays past the end of the commit
    EMBED_CALL(cli_changes.type, CliGitChangesCfg, .text = " and more", .size = 9ULL);
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    unsigned int which = 0u;
    int acted = CLI_CHANGES_ACTED_NONE;
    while ((acted == CLI_CHANGES_ACTED_NONE) && (clock_milliseconds() < until))
    {
        acted = EMBED_CALL(cli_changes.acted, CliGitChangesCfg, .which_out = &which);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(CLI_CHANGES_ACTED_DONE, acted, refused());
    TEST_ASSERT_EQUAL_UINT(CLI_CHANGES_COMMIT, which);
    TEST_ASSERT_EQUAL_UINT(1u, s_woken_count);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.acting, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_EQUAL_INT(CLI_CHANGES_ACTED_NONE, EMBED_CALL(cli_changes.acted, CliGitChangesCfg, .which_out = &which));
    char message[CLI_CHANGES_MESSAGE_MAX];
    (void)EMBED_CALL(cli_changes.message, CliGitChangesCfg, .text_out = message);
    TEST_ASSERT_EQUAL_STRING("first act and more", message);
    // the end asks for the changes, and a worker reads them
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.reading, CliGitChangesCfg, .at = 0u));
    TEST_ASSERT_TRUE(step_placed());
    TEST_ASSERT_EQUAL_UINT(0u, files_now());
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = EMBED_NULL);
}

void test_a_roll_back_names_each_file_that_it_rolled(void)
{
    EMBED_CALL(cli_changes.toggle, CliGitChangesCfg, .at = file_row("new.txt"));
    TEST_ASSERT_FALSE(act_done(CLI_CHANGES_ROLLBACK, 1000ULL));
    TEST_ASSERT_TRUE_MESSAGE(act_done(CLI_CHANGES_ROLLBACK, 1100ULL), refused());
    char path[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.acted_file, CliGitChangesCfg, .at = 0u, .text_out = path));
    TEST_ASSERT_EQUAL_STRING("a.txt", path);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_changes.acted_file, CliGitChangesCfg, .at = 1u, .text_out = path));
    TEST_ASSERT_EQUAL_STRING("gone.txt", path);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_changes.acted_file, CliGitChangesCfg, .at = 2u, .text_out = path));
}
