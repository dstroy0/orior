// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_validate_run.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/validate_run.c
//
// The run of the prover is a stand-in, which records what it gets and gives what a case names. So is the search for
// a program beside the toolchain's, which finds the one a case names. The pool's temporary cells refuse the one that
// a case names. The tool's words come from JSON that each case gives
#include "includes/base/pool/pool.h"
#include "includes/develop/toolchains/toolchains.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/command_line/command_line_base_calls.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/plugins/validate_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// What the run got: its words, its folder or `-`, its setting's name, and its time, each after a `|`
static char s_ran[1024];
// whether the prover starts, what it writes to its output and its errors, and whether it ran past its time
static int s_starts;
static const char *s_out;
static unsigned long long s_out_size;
static const char *s_err;
static unsigned long long s_err_size;
static int s_stopped;
// whether a program beside the toolchain's is there, and the folder and name that the search got
static int s_beside;
static char s_searched[512];

static void ran_put(VerbaLinea *line, const char *text)
{
    mmgr_line_ch(line, '|');
    mmgr_line_put(line, (text == EMBED_NULL) ? "-" : text);
}

// `size` bytes of `text` in a cell of the runs' own, as the run stores what it reads
static char *run_cell(const char *text, unsigned long long size)
{
    char *const cell = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_runs_owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = size});
    cell[size] = '\0';
    return cell;
}

static int within_given(const WordsCtx *args)
{
    VerbaLinea line = {s_ran, EMBED_SIZEOF(s_ran), 0ULL};
    for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    ran_put(&line, args->folder);
    ran_put(&line, (args->count == 1u) ? args->settings[0].name : "?");
    mmgr_line_ch(&line, '|');
    mmgr_line_decimal(&line, args->milliseconds_u64, 1u);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, "no such file");
        return 0;
    }
    args->run_result->out = run_cell(s_out, s_out_size);
    args->run_result->out_size = s_out_size;
    args->run_result->err = run_cell(s_err, s_err_size);
    args->run_result->err_size = s_err_size;
    args->run_result->stopped = s_stopped;
    return 1;
}

static int program_in_given(const ToolchainsDirCfg *args)
{
    VerbaLinea line = {s_searched, EMBED_SIZEOF(s_searched), 0ULL};
    mmgr_line_put(&line, args->dir);
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, args->names[0]);
    (void)mmgr_line_finish(&line);
    if (!s_beside)
    {
        return 0;
    }
    VerbaLinea path = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&path, args->dir);
    mmgr_line_ch(&path, '/');
    mmgr_line_put(&path, args->names[0]);
    return mmgr_line_finish(&path) != 0ULL;
}

// the temporary cell at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const WordsNs s_test_words = {.run_result_free = runner_run_result_free, .run_result_within = within_given};
static const ToolchainsDirNs s_test_dir = {.program_in = program_in_given};

#define words_internal s_test_words
#define toolchains_dir s_test_dir
#define g_platform_guard s_test_guard
#include "ui/cli/src/plugins/validate_run.c"
#undef words_internal
#undef toolchains_dir
#undef g_platform_guard

// ---- the work ----

static CliValidateWorkState *s_work;
// the words that the call made, where the settings go among them and how many, and the folder it runs in
static Words s_words;
static unsigned int s_from;
static unsigned int s_settings;
static char s_dir[PATH_MAX_LEN];
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err_msg;

// The tool's words: `args` outside a project and `inside` within one, each a JSON array. Its program is lean, and it
// waits 30 seconds
static void tool_set(const char *args, const char *inside)
{
    static char s_text[512];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put(&line, "{\"args\": ");
    mmgr_line_put(&line, args);
    mmgr_line_put(&line, ", \"in\": ");
    mmgr_line_put(&line, inside);
    mmgr_line_ch(&line, '}');
    const unsigned long long size = mmgr_line_finish(&line);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, size);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = &s_work->json, .text = s_text, .size = size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_plugins_owner);
    TEST_ASSERT_NOT_EQUAL_UINT(JSON_NONE, root);
    Tool *const tool = &s_work->tool;
    tool->name = "Lean";
    tool->program = "lean";
    tool->patience = 30ULL;
    tool->args = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_work->json, .object = root,
                            .name = "args");
    tool->in_project = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_work->json,
                                  .object = root, .name = "in");
}

static int command_made(const char *program, const char *file, const char *project)
{
    return EMBED_CALL(cli_validate_command_for, CliValidateProgramCtx, .work = s_work, .program = program, .file = file,
                      .project = project, .words = &s_words, .from = &s_from, .settings = &s_settings, .dir = s_dir,
                      .err_msg = &s_err_msg);
}

// the words made, joined by spaces
static const char *words_joined(void)
{
    static char s_joined[1024];
    VerbaLinea line = {s_joined, EMBED_SIZEOF(s_joined), 0ULL};
    for (unsigned int at = 0u; at < s_words.count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, s_words.word_text[at]);
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    return s_joined;
}

static double s_seconds;

static int checked(const char *dir)
{
    return EMBED_CALL(cli_validate_check, CliValidateErrMsgCtx, .work = s_work, .words_read = &s_words, .dir_read = dir,
                      .seconds = &s_seconds, .err_msg = &s_err_msg);
}

// the prover's output and errors, `out_size` and `err_size` bytes
static void prover_says(const char *out, unsigned long long out_size, const char *err, unsigned long long err_size)
{
    s_starts = 1;
    s_out = out;
    s_out_size = out_size;
    s_err = err;
    s_err_size = err_size;
}

static void output_is(const char *expected)
{
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(expected), s_work->output_size);
    TEST_ASSERT_EQUAL_MEMORY(expected, s_work->output, s_work->output_size);
}

static const char *said(void)
{
    (void)mmgr_line_finish(&s_err_msg);
    return s_why;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_starts = 0;
    s_stopped = 0;
    s_beside = 1;
    s_ran[0] = '\0';
    s_searched[0] = '\0';
    s_dir[0] = 'x';
    s_dir[1] = '\0';
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    s_why[0] = '\0';
    s_words = (Words){0};
    s_work = cli_validate_work_taken();
    TEST_ASSERT_NOT_NULL(s_work);
    s_work->tool = (Tool){0};
    for (unsigned int at = 0u; at < CLI_VALIDATE_BARRIERS; at += 1u)
    {
        s_work->has_grown[at] = 0;
    }
}

void tearDown(void)
{
    g_platform_guard->buf_release(s_work->json.node, mmgr_owner_of_buf(platform_pool_series(), s_work->json.node));
    g_platform_guard->buf_release(s_work->output, g_plugins_owner);
    g_platform_guard->buf_release(s_work, g_plugins_owner);
}

// ---- cli_validate_command_for ----

void test_the_words_run_the_toolchains_program_on_the_file(void)
{
    tool_set("[\"--json\", \"{file}\", \"--x\"]", "[\"lake\", \"{file}\"]");
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "/w/a.lean", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("/opt/lean/bin/lean --json /w/a.lean --x", words_joined());
    TEST_ASSERT_EQUAL_UINT(2u, s_from);
    TEST_ASSERT_EQUAL_UINT(0u, s_settings);
    TEST_ASSERT_EQUAL_STRING("/w", s_dir);
    TEST_ASSERT_EQUAL_STRING("", s_searched);
}

void test_the_grown_limits_go_just_before_the_file_by_their_names(void)
{
    tool_set("[\"--json\", \"{file}\", \"--x\"]", "[]");
    s_work->tool.barriers[0] = (CliBarrier){.name = "maxRecDepth", .lift = "-DmaxRecDepth={value}"};
    s_work->tool.barriers[1] = (CliBarrier){.name = "other", .lift = "-Dother={value}"};
    s_work->tool.barriers[2] = (CliBarrier){.name = "maxHeartbeats", .lift = "-DmaxHeartbeats={value}"};
    s_work->tool.barrier_count = 3u;
    s_work->has_grown[0] = 1;
    s_work->grown[0] = 2048ULL;
    s_work->has_grown[2] = 1;
    s_work->grown[2] = 400000ULL;
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "/w/a.lean", "/w"));
    TEST_ASSERT_EQUAL_STRING("/opt/lean/bin/lean --json -DmaxHeartbeats=400000 -DmaxRecDepth=2048 /w/a.lean --x",
                             words_joined());
    TEST_ASSERT_EQUAL_UINT(2u, s_from);
    TEST_ASSERT_EQUAL_UINT(2u, s_settings);
    TEST_ASSERT_EQUAL_STRING("/w", s_dir);
}

void test_within_a_project_the_words_run_its_program_beside_the_toolchains(void)
{
    tool_set("[\"{file}\"]", "[\"lake\", \"env\", \"lean\", \"{file}\"]");
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "/w/proj/a.lean", "/w/proj"));
    TEST_ASSERT_EQUAL_STRING("/opt/lean/bin/lake env lean /w/proj/a.lean", words_joined());
    TEST_ASSERT_EQUAL_UINT(3u, s_from);
    TEST_ASSERT_EQUAL_STRING("/w/proj", s_dir);
    TEST_ASSERT_EQUAL_STRING("/opt/lean/bin|lake", s_searched);
}

void test_a_project_program_not_beside_the_toolchains_is_refused(void)
{
    tool_set("[\"{file}\"]", "[\"lake\", \"{file}\"]");
    s_beside = 0;
    TEST_ASSERT_FALSE(command_made("/opt/lean/bin/lean", "/w/a.lean", "/w"));
    TEST_ASSERT_EQUAL_STRING("Lean has no lake beside /opt/lean/bin/lean", said());
}

void test_a_toolchains_program_with_no_folder_has_nothing_beside_it(void)
{
    tool_set("[\"{file}\"]", "[\"lake\", \"{file}\"]");
    TEST_ASSERT_FALSE(command_made("lean", "/w/a.lean", "/w"));
    TEST_ASSERT_EQUAL_STRING("Lean has no lake beside lean", said());
    TEST_ASSERT_EQUAL_STRING("", s_searched);
}

void test_a_file_with_no_folder_runs_in_none_and_words_without_it_take_the_settings_last(void)
{
    tool_set("[\"--version\"]", "[]");
    s_work->tool.barriers[0] = (CliBarrier){.name = "maxRecDepth", .lift = "-DmaxRecDepth={value}"};
    s_work->tool.barrier_count = 1u;
    s_work->has_grown[0] = 1;
    s_work->grown[0] = 7ULL;
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "a.lean", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("/opt/lean/bin/lean --version -DmaxRecDepth=7", words_joined());
    TEST_ASSERT_EQUAL_UINT(2u, s_from);
    TEST_ASSERT_EQUAL_STRING("", s_dir);
}

void test_no_cell_for_the_command_makes_none(void)
{
    tool_set("[\"{file}\"]", "[]");
    s_refused = 1u;
    TEST_ASSERT_FALSE(command_made("/opt/lean/bin/lean", "/w/a.lean", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, s_words.count);
}

// ---- cli_validate_check ----

void test_a_check_keeps_the_output_and_then_the_errors(void)
{
    tool_set("[\"{file}\"]", "[]");
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "/w/a.lean", EMBED_NULL));
    prover_says("ok\n", 3ULL, "  warn\n", 7ULL);
    TEST_ASSERT_TRUE(checked("/w"));
    output_is("ok\n\n  warn\n");
    TEST_ASSERT_FALSE(s_work->late);
    TEST_ASSERT_TRUE(s_seconds >= 0.0);
    TEST_ASSERT_EQUAL_STRING("/opt/lean/bin/lean /w/a.lean|/w|PATH|30000", s_ran);
}

void test_errors_of_only_spaces_are_left_out_and_a_late_check_is_marked(void)
{
    tool_set("[\"{file}\"]", "[]");
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "/w/a.lean", EMBED_NULL));
    prover_says("first", 5ULL, "", 0ULL);
    TEST_ASSERT_TRUE(checked(""));
    output_is("first");
    TEST_ASSERT_EQUAL_STRING("/opt/lean/bin/lean /w/a.lean|-|PATH|30000", s_ran);
    prover_says("done", 4ULL, " \t\r\n\f\v", 6ULL);
    s_stopped = 1;
    TEST_ASSERT_TRUE(checked(""));
    output_is("done");
    TEST_ASSERT_TRUE(s_work->late);
}

void test_an_output_that_is_not_utf8_reads_as_nothing(void)
{
    tool_set("[\"{file}\"]", "[]");
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "/w/a.lean", EMBED_NULL));
    prover_says("\xff\xfe", 2ULL, "bad\n", 4ULL);
    TEST_ASSERT_TRUE(checked("/w"));
    output_is("\nbad\n");
    prover_says("fine", 4ULL, "\xc3", 1ULL);
    TEST_ASSERT_TRUE(checked("/w"));
    output_is("fine");
}

void test_a_prover_that_does_not_start_says_why(void)
{
    tool_set("[\"{file}\"]", "[]");
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "/w/a.lean", EMBED_NULL));
    TEST_ASSERT_FALSE(checked("/w"));
    TEST_ASSERT_EQUAL_STRING("the prover did not start: no such file", said());
}

void test_no_cell_for_the_output_keeps_none(void)
{
    tool_set("[\"{file}\"]", "[]");
    TEST_ASSERT_TRUE(command_made("/opt/lean/bin/lean", "/w/a.lean", EMBED_NULL));
    prover_says("ok", 2ULL, "", 0ULL);
    s_refused = s_taken + 1u;
    TEST_ASSERT_FALSE(checked("/w"));
    TEST_ASSERT_NULL(s_work->output);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_work->output_size);
    TEST_ASSERT_EQUAL_STRING("cannot store the output of the check", said());
}
