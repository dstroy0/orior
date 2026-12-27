// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_run.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_run.c
//
// Its cases come from the first suites test_at_terminal and test_command_line.
//
// test_at_terminal.c: a window command runs at the terminal only where the terminal can do it. Branches and stashes go
// through their commands, and tests run and report each failure and the counts. The settings that a sync sends come
// in, and an undo takes them back. A window command with no window open runs at the terminal where it can, and else
// opens a window. A branch with commits of its own goes away only where the delete forces it. The update of the
// snapshots runs at the terminal, and a tree with no build tells why
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/develop/runner/runner.h"
#include "includes/network/comms/comms.h"
#include "includes/network/comms/interface.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_internal.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/text.h"
#include "ui/cli/src/command_line/at_terminal.h"
#include "ui/cli/src/machine/settings_sync.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// What the run wrote to its output and its errors, a line each with a newline after it. The source compiles here too.
// Stand-ins record its writes, and a stand-in of the pool's guard refuses the temporary cell a case names
static char s_written[1u << 17u];
static unsigned long long s_written_at;
static char s_errored[1u << 14u];
static unsigned long long s_errored_at;

static void recorded(char *into, unsigned long long capacity, unsigned long long *at, const char *text,
                     unsigned long long size)
{
    VerbaLinea line = {into, capacity, *at};
    mmgr_line_put_n(&line, text, size);
    mmgr_line_ch(&line, '\n');
    if (mmgr_line_finish(&line) != 0ULL)
    {
        *at = line.at;
    }
}

static void out_given(const CommandLineCommandLineCtx *args)
{
    recorded(s_written, EMBED_SIZEOF(s_written), &s_written_at, args->text, CLI_UNITY_LENGTH(args->text));
}

static void err_given(const CommandLineCommandLineCtx *args)
{
    recorded(s_errored, EMBED_SIZEOF(s_errored), &s_errored_at, args->text, CLI_UNITY_LENGTH(args->text));
}

static void out_line_given(const CommandLineTextSizeCtx *args)
{
    recorded(s_written, EMBED_SIZEOF(s_written), &s_written_at, args->text, args->size);
}

static void err_line_given(const CommandLineTextSizeCtx *args)
{
    recorded(s_errored, EMBED_SIZEOF(s_errored), &s_errored_at, args->text, args->size);
}

static void terminal_write_given(const QueryErrorsCtx *args)
{
    recorded(s_written, EMBED_SIZEOF(s_written), &s_written_at, args->text, args->length);
}

static const CommandLineNsTable s_test_out = {.out = out_given, .err = err_given};
static const CommandLineTextSizeNs s_test_lines = {.out_line = out_line_given, .err_line = err_line_given};
static const QueryErrorsNs s_test_terminal = {.terminal_write = terminal_write_given};

static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

#define command_line_internal s_test_out
#define command_line_text_size_internal s_test_lines
#define query_errors_internal s_test_terminal
#define g_platform_guard s_test_guard
#include "ui/cli/src/command_line/command_line_run.c"
#undef command_line_internal
#undef command_line_text_size_internal
#undef query_errors_internal
#undef g_platform_guard

static char s_out[1u << 16u];

static char s_err_buf[1u << 16u];

static char s_root[PATH_MAX_LEN];

// git run in s_root with its words, ended by EMBED_NULL. The test asserts that it ended well
static void git_run_result(const char *const *words)
{
    RunResult *const run_result = run_result_alloc();
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = s_root,
                                        .settings = EMBED_NULL, .count = 0u, .run_result = run_result,
                                        .err_msg = &err_msg),
                             words[1]);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, run_result->code, words[1]);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
}

// a repository `name` at s_root with one commit of a.txt, a commit here not signed whatever the machine's configuration
static void repository_created(const char *name)
{
    static const char *const s_setup[6][7] = {{"git", "init", "-q", "-b", "main", EMBED_NULL},
                                              {"git", "config", "user.name", "t", EMBED_NULL},
                                              {"git", "config", "user.email", "t@t", EMBED_NULL},
                                              {"git", "config", "commit.gpgsign", "false", EMBED_NULL},
                                              {"git", "add", ".", EMBED_NULL},
                                              {"git", "commit", "-q", "-m", "first", EMBED_NULL}};
    cli_unity_folder(name, s_root);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        git_run_result(s_setup[at]);
    }
    cli_unity_file(s_root, "a.txt", "one\n");
    git_run_result(s_setup[4]);
    git_run_result(s_setup[5]);
}

// `command` with `count` words run on the tree at s_root: 1 with what it printed in s_out, or 0 with why in s_err_buf,
// each ended by a 0
static int command_run_result(const char *command, const char *const *args, unsigned int count)
{
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    VerbaLinea err_msg = {s_err_buf, EMBED_SIZEOF(s_err_buf), 0ULL};
    const int run_result =
        EMBED_CALL(cli_at_terminal_command.run, CliAtTerminalCommandCfg, .root = s_root, .command = command,
                   .request = args, .count = count, .out = &out, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    (void)mmgr_line_finish(&err_msg);
    return run_result;
}

// whether the listed branches name `text`
static int branches_contain(const char *text)
{
    TEST_ASSERT_TRUE(command_run_result("branches", EMBED_NULL, 0u));
    return cellul.find(&(CatenaFinitaCfg){.src = s_out, .cap = POOL_BYTES, .other = text, .other_cap = POOL_BYTES}) !=
           EMBED_NULL;
}

static void at_terminal_set_up(void)
{
    cli_unity_begun();
}

static void at_terminal_tear_down(void)
{
}

void test_a_git_command_with_no_window_runs_at_the_terminal_and_makes_its_branch(void)
{
    static Outcome s_outcome;
    repository_created("at_terminal_command_line");
    const char *const branch[5] = {"--root", s_root, "git", "new-branch", "from-the-terminal"};
    EMBED_CALL(command_line_input.run, CommandLineInputCfg, .supplied = branch, .count = 5u, .outcome = &s_outcome);
    TEST_ASSERT_FALSE(s_outcome.window);
    TEST_ASSERT_EQUAL_INT(0, s_outcome.code);
    TEST_ASSERT_TRUE(branches_contain("* from-the-terminal"));
}

void test_a_window_command_with_no_window_opens_a_window(void)
{
    static Outcome s_outcome;
    repository_created("at_terminal_command_line");
    const char *const wrap[5] = {"--root", s_root, "view", "word-wrap", "on"};
    EMBED_CALL(command_line_input.run, CommandLineInputCfg, .supplied = wrap, .count = 5u, .outcome = &s_outcome);
    TEST_ASSERT_TRUE(s_outcome.window);
}

// ---- the cases of the first suite test_command_line ----

// the max lines and messages a case records
#define RECORDED_LINES 64u

// The lines a wrapping wrote
typedef struct
{
    char line[RECORDED_LINES][256];
    unsigned int count;
} WrappedLines;

static WrappedLines s_lines;

static void command_line_set_up(void)
{
    cli_unity_begun();
    s_lines.count = 0u;
}

static void command_line_tear_down(void)
{
}

void test_a_launchs_words_are_read_back_and_no_tree_is_named_where_none_is_rooted(void)
{
    // the outcome a windowed command leaves: its menu, its command and the command's own words, as the window reads
    // them
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    Outcome outcome;
    memor.set(&(MemoriaCfg){.dst = &outcome, .val = 0, .bytes = EMBED_SIZEOF(outcome)});
    outcome.window = 1;
    memor.cpy(&(MemoriaCfg){.dst = outcome.menu, .src = "help", .bytes = 5u});
    memor.cpy(&(MemoriaCfg){.dst = outcome.command, .src = "pointer", .bytes = 8u});
    memor.cpy(&(MemoriaCfg){.dst = outcome.text,
                            .src = "10\0"
                                   "20",
                            .bytes = 6u});
    outcome.arg_at[0] = 0u;
    outcome.arg_at[1] = 3u;
    outcome.args = 2u;
    outcome.used = 6u;
    char text[128];
    VerbaLinea out = mmgr_line_over(text, EMBED_SIZEOF(text));
    EMBED_CALL(command_line_launch_out.launch_words, CommandLineLaunchOutCfg, .launch = &outcome, .out = &out);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_TEXT("help pointer 10 20", text, out.at);
    TEST_ASSERT_EQUAL_STRING("10",
                             EMBED_CALL(command_line_table.launch_arg, CommandLineCfg, .launch = &outcome, .at = 0u));
    TEST_ASSERT_EQUAL_STRING("20",
                             EMBED_CALL(command_line_table.launch_arg, CommandLineCfg, .launch = &outcome, .at = 1u));
    TEST_ASSERT_EQUAL_STRING("", command_line_tree_name());
    TEST_ASSERT_NOT_NULL(command_line_launched());
    TEST_ASSERT_NOT_EQUAL(0u, line_list());
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_at_terminal[] = {
    "test_a_git_command_with_no_window_runs_at_the_terminal_and_makes_its_branch",
    "test_a_window_command_with_no_window_opens_a_window", EMBED_NULL};
static const char *const s_fixture_command_line[] = {
    "test_a_launchs_words_are_read_back_and_no_tree_is_named_where_none_is_rooted", EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_written[0] = '\0';
    s_written_at = 0ULL;
    s_errored[0] = '\0';
    s_errored_at = 0ULL;
    if (!fixture_holds(s_fixture_at_terminal) && !fixture_holds(s_fixture_command_line))
    {
        cli_unity_begun();
    }
    if (fixture_holds(s_fixture_at_terminal))
    {
        at_terminal_set_up();
    }
    if (fixture_holds(s_fixture_command_line))
    {
        command_line_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_at_terminal))
    {
        at_terminal_tear_down();
    }
    if (fixture_holds(s_fixture_command_line))
    {
        command_line_tear_down();
    }
}

// ---- the words of the command line ----

// the words run, their outcome in a static outcome
static const Outcome *ran(const char *const *words, unsigned int count)
{
    static Outcome s_ran;
    memor.set(&(MemoriaCfg){.dst = &s_ran, .val = 0, .bytes = EMBED_SIZEOF(s_ran)});
    s_written_at = 0ULL;
    s_written[0] = '\0';
    s_errored_at = 0ULL;
    s_errored[0] = '\0';
    EMBED_CALL(command_line_input.run, CommandLineInputCfg, .supplied = words, .count = count, .outcome = &s_ran);
    return &s_ran;
}

void test_the_help_is_written_for_no_words_and_each_word_that_asks_for_it(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran(EMBED_NULL, 0u)->code);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, s_written_at);
    static const char *const s_asks[3] = {"--help", "-h", "help"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, ran(&s_asks[at], 1u)->code);
        TEST_ASSERT_GREATER_THAN_UINT64(0ULL, s_written_at);
    }
}

void test_the_version_and_the_completions_are_written_and_a_shell_unknown_is_refused(void)
{
    const char *const version[1] = {"--version"};
    TEST_ASSERT_EQUAL_INT(0, ran(version, 1u)->code);
    CLI_TEST_ASSERT_CONTAINS("imp ", s_written);
    const char *const short_version[1] = {"-V"};
    TEST_ASSERT_EQUAL_INT(0, ran(short_version, 1u)->code);
    const char *const bash[1] = {"--completions=bash"};
    TEST_ASSERT_EQUAL_INT(0, ran(bash, 1u)->code);
    CLI_TEST_ASSERT_CONTAINS("complete -o default", s_written);
    const char *const zsh[2] = {"--completions", "zsh"};
    TEST_ASSERT_EQUAL_INT(0, ran(zsh, 2u)->code);
    CLI_TEST_ASSERT_CONTAINS("bashcompinit", s_written);
    const char *const none[1] = {"--completions"};
    TEST_ASSERT_EQUAL_INT(WRONG, ran(none, 1u)->code);
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_errored[0]);
    const char *const words[2] = {"__words", "git"};
    TEST_ASSERT_EQUAL_INT(0, ran(words, 2u)->code);
    const char *const no_menu[1] = {"__words"};
    TEST_ASSERT_EQUAL_INT(0, ran(no_menu, 1u)->code);
}

void test_root_with_no_folder_or_a_word_that_names_nothing_is_refused(void)
{
    const char *const root[1] = {"--root"};
    TEST_ASSERT_EQUAL_INT(WRONG, ran(root, 1u)->code);
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_errored[0]);
    const char *const nothing[1] = {"no-such-word-anywhere"};
    TEST_ASSERT_NOT_EQUAL_INT(0, ran(nothing, 1u)->code);
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_errored[0]);
    // the run takes the words after `--` as they are
    const char *const after[3] = {"--", "--version", "x"};
    (void)ran(after, 3u);
}

void test_a_menu_alone_lists_its_commands_and_a_word_it_does_not_know_is_refused(void)
{
    char word[LABEL_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    unsigned int refused = 0u;
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = word);
        if (cellul.eq(&(CatenaFinitaCfg){.src = word, .other = "run", .cap = POOL_BYTES}))
        {
            continue;
        }
        const char *const alone[1] = {word};
        (void)ran(alone, 1u);
        const char *const unknown[2] = {word, "no-such-command-here"};
        refused += (ran(unknown, 2u)->code != 0) ? 1u : 0u;
    }
    TEST_ASSERT_GREATER_THAN_UINT(0u, refused);
}

void test_a_file_of_the_tree_named_by_its_path_opens_in_the_window(void)
{
    char tree[PATH_MAX_LEN];
    cli_unity_folder("command_line_run_file", tree);
    cli_unity_file(tree, "a.txt", "one\n");
    // the word is a path from the folder the command line runs in
    char a[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = tree, .relative = "a.txt", .joined = a);
    const char *const file[3] = {"--root", tree, a};
    TEST_ASSERT_TRUE_MESSAGE(ran(file, 3u)->window, s_errored);
    // the tree alone opens its window
    const char *const alone[1] = {tree};
    char root[PATH_MAX_LEN + 8u];
    VerbaLinea line = {root, EMBED_SIZEOF(root), 0ULL};
    mmgr_line_put(&line, "--root=");
    mmgr_line_put(&line, alone[0]);
    (void)mmgr_line_finish(&line);
    const char *const rooted[1] = {root};
    TEST_ASSERT_TRUE_MESSAGE(ran(rooted, 1u)->window, s_errored);
}

void test_with_no_cell_the_run_ends_as_a_step_that_could_not_start(void)
{
    const char *const version[1] = {"--version"};
    s_refused = 1u;
    s_taken = 0u;
    TEST_ASSERT_EQUAL_INT(NO_CODE, ran(version, 1u)->code);
}

// the items of `menu` into s_menu_items, how many
static CommandLineItem s_menu_items[ITEMS_MAX];

static unsigned int menu_items(unsigned int menu)
{
    return EMBED_CALL(commands_menu_capacity.menu_items, CommandsMenuCapacityCfg, .menu = menu, .items = s_menu_items,
                      .capacity = ITEMS_MAX);
}

void test_a_chain_that_ends_on_rows_or_a_window_command_short_of_its_words_is_refused(void)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    char word[LABEL_MAX_LEN];
    unsigned int nodes = 0u;
    unsigned int short_of_words = 0u;
    for (unsigned int menu = 0u; menu < command_line_menus(); menu += 1u)
    {
        EMBED_CALL(commands_menu_word.menu_word, CommandsMenuWordCfg, .menu = menu, .word_out = word);
        const unsigned int items = menu_items(menu);
        for (unsigned int at = 0u; at < items; at += 1u)
        {
            const CommandLineItem *const item = &s_menu_items[at];
            if (item->list != 0u)
            {
                // the rows under it named, and a word that is none of them refused
                const char *const node[2] = {word, item->command};
                TEST_ASSERT_EQUAL_INT(WRONG, ran(node, 2u)->code);
                const char *const none[3] = {word, item->command, "no-such-row"};
                TEST_ASSERT_EQUAL_INT(WRONG, ran(none, 3u)->code);
                nodes += 1u;
            }
            else if (!item->console && !item->setting &&
                     (EMBED_CALL(commands_item.item_words_need, CommandsItemCfg, .item_read = item) > 0u))
            {
                const char *const bare[2] = {word, item->command};
                TEST_ASSERT_EQUAL_INT(WRONG, ran(bare, 2u)->code);
                CLI_TEST_ASSERT_CONTAINS(" takes ", s_errored);
                short_of_words += 1u;
            }
        }
    }
    TEST_ASSERT_GREATER_THAN_UINT(0u, nodes);
    TEST_ASSERT_GREATER_THAN_UINT(0u, short_of_words);
}
