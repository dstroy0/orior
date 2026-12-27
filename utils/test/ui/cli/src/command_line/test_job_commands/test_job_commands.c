// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_job_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/job_commands.c
//
// The runs, the jobs, the clipboard, the question for words and the save of the views are stand-ins. Thus no case
// starts a job or writes on the clipboard of the machine
#include "includes/develop/runner/job_runs.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/job_commands.h"
#include "ui/cli/src/command_line/save_commands.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[256];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

static int ask_given(const CliViewCommandsCfg *args)
{
    char word[64];
    VerbaLinea line = {word, EMBED_SIZEOF(word), 0ULL};
    mmgr_line_put(&line, "ask-");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    called(word);
    return 1;
}

static int save_given(int rested)
{
    called(rested ? "save-rested" : "save-all");
    return 1;
}

// The Run pane's runs: whether Select all finds lines, and the rows of the run on display. Then a job that the id
// chooses, and a job's start and stop. A copy goes to the case's clipboard
static int s_select_finds;
static int s_selected;
static unsigned int s_rows;
static int s_job_chosen;
// the id of the job chosen now, and whether the last choose kept the chosen job and its form
static const char *s_chosen_id;
static int s_chosen_stays;
static char s_clipboard[64];

static void select_all_given(void)
{
    s_selected = s_select_finds;
}

static int selected_given(void)
{
    return s_selected;
}

static unsigned int rows_given(const JobRunsRowCfg *args)
{
    (void)args;
    return s_rows;
}

// a row of the run that gives no line, ~0 for none
static unsigned int s_row_lineless;

static int line_given(const JobRunsRowCfg *args)
{
    if ((args->row_at >= s_rows) || (args->row_at == s_row_lineless))
    {
        return 0;
    }
    *args->line_out = (JobRunLine){.text = "out", .length = 3ULL};
    return 1;
}

static int choose_given(const JobRunsRowCfg *args)
{
    s_chosen_stays = args->chosen_stays;
    if (s_job_chosen)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "jobs/build.json", .cap = PATH_MAX_LEN});
    }
    return s_job_chosen;
}

static int job_start_given(const JobRunsRunCfg *args)
{
    (void)args;
    called("job-start");
    return 1;
}

static int job_stop_given(const JobRunsRunCfg *args)
{
    (void)args;
    called("job-stop");
    return 1;
}

static const char *job_chosen_given(const JobRunsRunCfg *args)
{
    (void)args;
    return s_chosen_id;
}

static int clipboard_write_given(const SizeTextCtx *args)
{
    VerbaLinea line = {s_clipboard, EMBED_SIZEOF(s_clipboard), 0ULL};
    mmgr_line_put_n(&line, args->text, args->size);
    (void)mmgr_line_finish(&line);
    return 1;
}

static const JobRunsRowNs s_test_rows = {.rows = rows_given, .line = line_given, .choose = choose_given};
static const JobRunsRunNs s_test_runs = {.start = job_start_given, .stop = job_stop_given, .chosen = job_chosen_given};
static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {ask_given};

#define notice_post notice_given
#define cli_view_commands s_test_view
#define cli_save_commands_all save_given
#define job_runs_select_all select_all_given
#define job_runs_selected selected_given
#define job_runs_row s_test_rows
#define job_runs_run s_test_runs
#define command_line_clipboard_text_write clipboard_write_given
#include "ui/cli/src/command_line/job_commands.c"
#undef notice_post
#undef cli_view_commands
#undef cli_save_commands_all
#undef job_runs_select_all
#undef job_runs_selected
#undef job_runs_row
#undef job_runs_run
#undef command_line_clipboard_text_write

// ---- the fixture ----

void setUp(void)
{
    cli_unity_begun();
    s_select_finds = 1;
    s_selected = 0;
    s_rows = 0u;
    s_row_lineless = ~0u;
    s_job_chosen = 1;
    s_chosen_id = "";
    s_chosen_stays = 0;
    s_clipboard[0] = '\0';
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    (void)cli_view_opens_taken();
}

void tearDown(void)
{
}

// the command `name` run with the `count` words at `words`. What the command gave, -1 where the module has no command
// of the name
static int jobs_ran(const char *name, const char *const *words, unsigned int count)
{
    int answer = -1;
    (void)cli_job_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = "/tree", .ran_out = &answer});
    return answer;
}

// ---- the lines and the jobs ----

void test_select_all_holds_the_runs_lines_and_copy_then_copies_them_all(void)
{
    TEST_ASSERT_EQUAL_INT(-1, jobs_ran("debug", EMBED_NULL, 0u));
    s_select_finds = 0;
    TEST_ASSERT_EQUAL_INT(0, jobs_ran("output-select-all", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("runs.none-shown"), s_notice);
    s_select_finds = 1;
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("output-select-all", EMBED_NULL, 0u));
    s_rows = 2u;
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("output-copy", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("out\nout\n", s_clipboard);
    // a row that gives no line stays out of the copy
    s_rows = 3u;
    s_row_lineless = 1u;
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("output-copy-all", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("out\nout\n", s_clipboard);
    s_row_lineless = ~0u;
    // with no lines there is nothing to copy
    s_rows = 0u;
    TEST_ASSERT_EQUAL_INT(0, jobs_ran("output-copy-all", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("runs.nothing-to-copy"), s_notice);
}

void test_copy_all_with_no_cell_copies_nothing(void)
{
    s_rows = 2u;
    cli_unity_pool_filled(g_view_owner);
    const int copied = jobs_ran("output-copy-all", EMBED_NULL, 0u);
    cli_unity_pool_emptied();
    TEST_ASSERT_FALSE(copied);
    TEST_ASSERT_EQUAL_STRING("", s_clipboard);
}

void test_a_lines_copy_takes_its_row_and_a_word_that_names_no_row_says_so(void)
{
    s_rows = 2u;
    const char *const one[1] = {"1"};
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("output-copy", one, 1u));
    TEST_ASSERT_EQUAL_STRING("out", s_clipboard);
    static const char *const s_rows_named[3] = {"x", "4294967296", "7"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_EQUAL_INT(0, jobs_ran("output-copy", &s_rows_named[at], 1u));
        TEST_ASSERT_EQUAL_STRING(command_line_message("runs.not-output-line"), s_notice);
    }
    // with no words the command asks for them
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("output-copy", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-output-copy", s_calls);
}

void test_stop_of_the_run_menu_stops_the_run_on_display(void)
{
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("stop", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" job-stop", s_calls);
}

void test_a_jobs_commands_copy_its_path_open_stop_and_start_it(void)
{
    const char *const id[1] = {"build"};
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("job-copy-path", id, 1u));
    TEST_ASSERT_EQUAL_STRING("jobs/build.json", s_clipboard);
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("job-edit", id, 1u));
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("job-stop", id, 1u));
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("job-start", id, 1u));
    TEST_ASSERT_EQUAL_STRING(" job-stop save-all job-start", s_calls);
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING("jobs/build.json", open->path);
    TEST_ASSERT_FALSE(s_chosen_stays);
    // the job chosen already keeps its form
    s_chosen_id = "build";
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("job-start", id, 1u));
    TEST_ASSERT_TRUE(s_chosen_stays);
    // an id that no job has, and no id
    s_job_chosen = 0;
    TEST_ASSERT_EQUAL_INT(0, jobs_ran("job-start", id, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("jobs.unknown-id"), s_notice);
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, jobs_ran("job-start", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-job-start", s_calls);
}
