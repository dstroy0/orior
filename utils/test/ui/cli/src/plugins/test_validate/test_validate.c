// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_validate.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/validate.c
#include "includes/base/pool/pool.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/plugins/validate_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// Whether the tool plugin is there, the marks of its project as JSON, its barriers, and whether it audits theorems
static int s_tool_found;
static const char *s_marks;
static CliBarrier s_barriers[4];
static unsigned int s_barrier_count;
static int s_audited;
// the file's text, EMBED_NULL for none, and the manifest's text
static const char *s_file;
static const char *s_manifest;
// whether the test finds the toolchain's program, and the files that a folder holds, each between spaces
static int s_program_found;
static const char *s_files_there;
// whether the code fits, and how many times the call read the words and the theorems
static int s_code_fits;
static unsigned int s_words_read;
static unsigned int s_theorems_read;
// The options of the last copy, each "name=value" after a space, whether the copy passes its room, and whether its
// write succeeds. Also the path written and removed last
static char s_options[256];
static int s_copy_past;
static int s_write_ok;
static char s_written[256];
static char s_removed[256];
// whether the test makes the command, whether the check runs, the check where the run grows late, and the
// checks so far
static int s_command_ok;
static int s_check_ok;
static unsigned int s_late_at;
static unsigned int s_checks;
// What each check's prover says, a word for each message. E is an error, and W a warning. A digit is an error that
// the barrier of that place stops. A check past the script says nothing
static const char *s_script[CLI_VALIDATE_CHECKS];
// What the call gave the report: the project, or "-" for none, and the checks that the work wrote
static char s_reported[256];
static char s_checks_text[1u << 17u];
// whether the copy's own changes pass their room, and the setting that the command gives, EMBED_NULL for the usual
static int s_own_past;
static const char *s_setting;

// `text` put after what `out` holds, which has room for `size`, ended
static void appended(char *out, unsigned long long size, const char *text)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = out, .cap = size});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = out + at, .src = text, .cap = size - at});
}

// `text` read as JSON into `json` for `owner`: its root
static unsigned int parsed_into(Json *json, const char *text)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    g_platform_guard->buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = json, .text = text,
                      .size = CLI_UNITY_LENGTH(text), .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg,
                      .owner = g_plugins_owner);
}

static int tool_read_given(const CliValidateIdCtx *args)
{
    if (!s_tool_found)
    {
        return 0;
    }
    Tool *const tool = &args->work->tool;
    memor.set(&(MemoriaCfg){.dst = tool, .val = 0, .bytes = EMBED_SIZEOF(*tool)});
    tool->toolchain = "lean";
    tool->project = parsed_into(&args->work->json, s_marks);
    for (unsigned int at = 0u; at < s_barrier_count; at += 1u)
    {
        tool->barriers[at] = s_barriers[at];
    }
    tool->barrier_count = s_barrier_count;
    tool->audited = s_audited;
    return 1;
}

static unsigned char *file_given(const CommandLinePathCtx *args)
{
    if (s_file == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    *args->size_pointer = CLI_UNITY_LENGTH(s_file);
    char *const cell = g_platform_guard->persistent_buf_alloc(*args->size_pointer + 1ULL, args->owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = s_file, .bytes = *args->size_pointer + 1ULL});
    // Explicit cast gives the cell as the bytes that a read gives
    return (unsigned char *)cell;
}

static unsigned int manifest_given(const ToolchainsJsonNodesMoreCfg *args)
{
    return parsed_into(args->json_out, s_manifest);
}

static void find_given(const ToolchainsJsonCfg *args)
{
    args->found->has_program = s_program_found;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->found->program, .src = "/opt/lean/bin/lean", .cap = 64u});
}

static char (*folders_given(unsigned int *count, const CellOwner *owner)) [PATH_MAX_LEN] {
    *count = 0u;
    return g_platform_guard->temporary_buf_alloc(PATH_MAX_LEN, owner);
}

static void full_given(const JupyterRootCtx *args)
{
    VerbaLinea line = {args->joined, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, (args->relative != EMBED_NULL) ? args->relative : "");
    (void)mmgr_line_finish(&line);
}

static int is_file_given(const QueryPathSecondsCtx *args)
{
    char between[PATH_MAX_LEN + 2u];
    VerbaLinea line = {between, EMBED_SIZEOF(between), 0ULL};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, args->path);
    mmgr_line_ch(&line, ' ');
    (void)mmgr_line_finish(&line);
    return cellul.find(&(CatenaFinitaCfg){
               .src = s_files_there, .cap = POOL_BYTES, .other = between, .other_cap = POOL_BYTES}) != EMBED_NULL;
}

static int remove_given(const QueryPathSecondsCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_removed, .src = args->path, .cap = EMBED_SIZEOF(s_removed)});
    return 1;
}

static int code_given(const CliValidateTextCtx *args)
{
    (void)args;
    return s_code_fits;
}

static void words_given(CliValidateWorkState *work)
{
    (void)work;
    s_words_read += 1u;
}

static void theorems_given(CliValidateWorkState *work)
{
    (void)work;
    s_theorems_read += 1u;
}

static unsigned long long copy_given(const CliValidateTextSizeCtx *args)
{
    s_options[0] = '\0';
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char value[24];
        VerbaLinea line = {value, EMBED_SIZEOF(value), 0ULL};
        mmgr_line_decimal(&line, args->values[at], 1u);
        (void)mmgr_line_finish(&line);
        appended(s_options, EMBED_SIZEOF(s_options), " ");
        appended(s_options, EMBED_SIZEOF(s_options), args->names[at]);
        appended(s_options, EMBED_SIZEOF(s_options), "=");
        appended(s_options, EMBED_SIZEOF(s_options), value);
    }
    mmgr_line_put(args->changed, "own");
    for (unsigned int at = 0u; s_own_past && (at <= CLI_VALIDATE_OWN); at += 1u)
    {
        mmgr_line_ch(args->changed, 'o');
    }
    memor.cpy(&(MemoriaCfg){.dst = args->work->copy, .src = args->text, .bytes = args->size});
    return s_copy_past ? (CLI_VALIDATE_COPY + 1ULL) : args->size;
}

static int write_given(const QueryPathBytesSizeCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_written, .src = args->path, .cap = EMBED_SIZEOF(s_written)});
    return s_write_ok;
}

static int command_given(const CliValidateProgramCtx *args)
{
    if (!s_command_ok)
    {
        mmgr_line_put(args->err_msg, "no command");
        return 0;
    }
    Words *const words = args->words;
    words->count = 0u;
    words->used = 0u;
    words->full = 0;
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
               .word_text = args->program);
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
               .word_text = (s_setting != EMBED_NULL) ? s_setting : "-q");
    EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words, .word_text = "--json");
    *args->from = 1u;
    *args->settings = 2u;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->dir, .src = "/w", .cap = PATH_MAX_LEN});
    return 1;
}

static int check_given(const CliValidateErrMsgCtx *args)
{
    if (!s_check_ok)
    {
        mmgr_line_put(args->err_msg, "the prover did not run");
        return 0;
    }
    s_checks += 1u;
    *args->seconds = 1.5;
    args->work->late = (s_late_at != 0u) && (s_checks == s_late_at);
    return 1;
}

static void messages_given(const CliValidateSizeCtx *args)
{
    CliProverMessages *const messages = args->messages;
    messages->count = 0u;
    const char *const script = (s_checks <= CLI_VALIDATE_CHECKS) ? s_script[s_checks - 1u] : EMBED_NULL;
    for (unsigned int at = 0u; (script != EMBED_NULL) && (script[at] != '\0'); at += 1u)
    {
        if (script[at] == ' ')
        {
            continue;
        }
        CliProverMessage *const message = &messages->message[messages->count];
        memor.set(&(MemoriaCfg){.dst = message, .val = 0, .bytes = EMBED_SIZEOF(*message)});
        message->severity = (script[at] == 'W') ? 2u : 1u;
        // the barrier that stops the error, one past its place, 0 for none
        message->line = ((script[at] >= '0') && (script[at] <= '9')) ? (unsigned int)(script[at] - '0') + 1u : 0u;
        messages->count += 1u;
    }
}

static int barrier_given(const CliValidateMessagesCtx *args)
{
    return (int)args->message->line - 1;
}

static void report_given(const CliValidateProjectCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_reported,
                                         .src = (args->project != EMBED_NULL) ? args->project : "-",
                                         .cap = EMBED_SIZEOF(s_reported)});
    VerbaLinea checks = {s_checks_text, EMBED_SIZEOF(s_checks_text), 0ULL};
    mmgr_line_put_n(&checks, args->work->checks, args->work->checks_size);
    (void)mmgr_line_finish(&checks);
    mmgr_line_put(args->report, "reported");
}

static unsigned long long process_given(void)
{
    return 42ULL;
}

static const CliValidateIdNs s_test_tool = {.tool_read = tool_read_given};
static const PathNs s_test_file = {.file_alloc = file_given};
static const ToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};
static const ToolchainsJsonNs s_test_find = {.find = find_given};
static const RootNs s_test_root = {.full = full_given};
static const QueryPathSecondsNs s_test_paths = {.remove = remove_given, .is_file = is_file_given};
static const CliValidateTextNs s_test_code = {.code_get = code_given};
static const CliValidateTextSizeNs s_test_copy = {.copy_get = copy_given};
static const QueryPathBytesSizeNs s_test_write = {.file_write = write_given};
static const CliValidateProgramNs s_test_command = {.command_for = command_given};
static const CliValidateErrMsgNs s_test_check = {.check = check_given};
static const CliValidateSizeNs s_test_messages = {.messages_get = messages_given};
static const CliValidateMessagesNs s_test_barrier = {.barrier_get = barrier_given};
static const CliValidateProjectNs s_test_report = {.report = report_given};

// the source compiled here, with the test's tool, files, manifest, toolchain, root, paths, code, copy, write, command,
// check, messages, barriers, report and process
#define cli_validate_id_internal s_test_tool
#define path_internal s_test_file
#define toolchains_json_nodes_more s_test_manifest
#define toolchains_json s_test_find
#define toolchains_path_allocated folders_given
#define root_internal s_test_root
#define query_path_seconds_internal s_test_paths
#define cli_validate_text_internal s_test_code
#define cli_validate_words_get words_given
#define cli_validate_theorems_in theorems_given
#define cli_validate_text_size_internal s_test_copy
#define query_path_bytes_size_internal s_test_write
#define cli_validate_program_internal s_test_command
#define cli_validate_err_msg_internal s_test_check
#define cli_validate_size_internal s_test_messages
#define cli_validate_messages_internal s_test_barrier
#define cli_validate_project_internal s_test_report
#define process_own process_given
#include "ui/cli/src/plugins/validate.c"
#undef cli_validate_id_internal
#undef path_internal
#undef toolchains_json_nodes_more
#undef toolchains_json
#undef toolchains_path_allocated
#undef root_internal
#undef query_path_seconds_internal
#undef cli_validate_text_internal
#undef cli_validate_words_get
#undef cli_validate_theorems_in
#undef cli_validate_text_size_internal
#undef query_path_bytes_size_internal
#undef cli_validate_program_internal
#undef cli_validate_err_msg_internal
#undef cli_validate_size_internal
#undef cli_validate_messages_internal
#undef cli_validate_project_internal
#undef process_own

// what the validation reported and what it says of why it failed
static char s_report_text[1024];
static VerbaLinea s_report = {s_report_text, EMBED_SIZEOF(s_report_text), 0ULL};
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};

// the file /p/src/Main.lean validated with the tool lean4: whether it was
static int validated(void)
{
    return EMBED_CALL(cli_on_validate, CliValidatePathCfg, .id_read = "lean4", .path = "/p/src/Main.lean",
                      .report = &s_report, .err_msg = &s_err);
}

// the text of why the validation failed, ended
static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

// a barrier `name` that `lift` lifts, from `start`, that grows by `grow` to `ceiling`
static CliBarrier barrier(const char *name, const char *lift, unsigned long long start, unsigned long long grow,
                          unsigned long long ceiling)
{
    CliBarrier one;
    memor.set(&(MemoriaCfg){.dst = &one, .val = 0, .bytes = EMBED_SIZEOF(one)});
    one.name = name;
    one.lift = lift;
    one.start = start;
    one.grow = grow;
    one.ceiling = ceiling;
    return one;
}

void setUp(void)
{
    cli_unity_begun();
    s_tool_found = 1;
    s_marks = "[\"lakefile.lean\",\"lean-toolchain\"]";
    s_barriers[0] = barrier("heartbeats", "-DmaxHeartbeats=200000", 200000ULL, 4ULL, 1600000ULL);
    s_barrier_count = 1u;
    s_audited = 0;
    s_file = "theorem t : True := trivial\n";
    s_manifest = "[{\"id\":\"rust\",\"name\":\"Rust\"},{\"name\":\"no id\"},{\"id\":\"lean\",\"name\":\"Lean\"}]";
    s_program_found = 1;
    s_files_there = " /p/lakefile.lean ";
    s_code_fits = 1;
    s_words_read = 0u;
    s_theorems_read = 0u;
    s_options[0] = '\0';
    s_copy_past = 0;
    s_write_ok = 1;
    s_written[0] = '\0';
    s_removed[0] = '\0';
    s_command_ok = 1;
    s_check_ok = 1;
    s_late_at = 0u;
    s_checks = 0u;
    for (unsigned int at = 0u; at < CLI_VALIDATE_CHECKS; at += 1u)
    {
        s_script[at] = EMBED_NULL;
    }
    s_own_past = 0;
    s_setting = EMBED_NULL;
    s_reported[0] = '\0';
    s_report.at = 0ULL;
    s_report_text[0] = '\0';
    s_err.at = 0ULL;
    s_why[0] = '\0';
    s_checks_text[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_clean_file_is_checked_once_in_a_copy_beside_it_and_reported_with_its_project(void)
{
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_UINT(1u, s_checks);
    TEST_ASSERT_EQUAL_STRING("/p/src/.Main.validate.42.lean", s_written);
    TEST_ASSERT_EQUAL_STRING("/p/src/.Main.validate.42.lean", s_removed);
    TEST_ASSERT_EQUAL_STRING("/p", s_reported);
    TEST_ASSERT_EQUAL_STRING("", s_options);
    TEST_ASSERT_EQUAL_UINT(1u, s_words_read);
    TEST_ASSERT_EQUAL_UINT(0u, s_theorems_read);
    (void)mmgr_line_finish(&s_report);
    TEST_ASSERT_EQUAL_STRING("reported", s_report_text);
}

void test_a_barrier_that_stops_the_check_grows_until_its_ceiling_and_each_check_is_written(void)
{
    s_script[0] = "0 W";
    s_script[1] = "0";
    s_script[2] = "0";
    s_script[3] = "0";
    s_audited = 1;
    TEST_ASSERT_TRUE(validated());
    // 200000 grown four times a step to 800000, then 1600000 at the ceiling, then stuck there
    TEST_ASSERT_EQUAL_UINT(3u, s_checks);
    TEST_ASSERT_EQUAL_STRING(" maxHeartbeats=1600000", s_options);
    TEST_ASSERT_EQUAL_UINT(1u, s_theorems_read);
}

void test_the_checks_written_name_the_settings_the_errors_and_each_barrier_once(void)
{
    s_barriers[1] = barrier("heartbeats", "-DmaxHeartbeats=200000", 200000ULL, 1ULL, 1600000ULL);
    s_barriers[2] = barrier("depth", "-DmaxRecDepth", 512ULL, 3ULL, 512ULL);
    s_barrier_count = 3u;
    s_script[0] = "0 1 2 E W";
    s_late_at = 1u;
    CliValidateWorkState *const work = cli_validate_work_taken();
    TEST_ASSERT_NOT_NULL(work);
    g_platform_guard->buf_release(work, g_plugins_owner);
    TEST_ASSERT_TRUE(validated());
    // the run grew late at its first check, and so it ends there
    TEST_ASSERT_EQUAL_UINT(1u, s_checks);
    TEST_ASSERT_EQUAL_STRING(
        "{\"settings\":[\"-q\",\"--json\"],\"seconds\":1.5,\"errors\":4,\"barriers\":[\"heartbeats\",\"depth\"]}",
        s_checks_text);
}

void test_the_options_set_each_name_once_in_order_and_pass_over_lifts_that_are_not_defines(void)
{
    s_barriers[0] = barrier("zeta", "-Dzeta=1", 2ULL, 2ULL, 100ULL);
    s_barriers[1] = barrier("alpha", "-Dalpha", 3ULL, 2ULL, 100ULL);
    s_barriers[2] = barrier("again", "-Dzeta=9", 5ULL, 3ULL, 100ULL);
    s_barriers[3] = barrier("plain", "--no-define", 7ULL, 2ULL, 100ULL);
    s_barrier_count = 4u;
    s_script[0] = "0 1 2 3";
    s_script[1] = "E";
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_UINT(2u, s_checks);
    // the barriers in the order of their names: again, alpha, plain, zeta. A later zeta takes the place of an earlier
    TEST_ASSERT_EQUAL_STRING(" alpha=6 zeta=4", s_options);
}

void test_a_lift_whose_name_passes_a_names_room_is_passed_over(void)
{
    static char lift[NAME_MAX_LEN + 8u];
    VerbaLinea line = {lift, EMBED_SIZEOF(lift), 0ULL};
    mmgr_line_put(&line, "-D");
    for (unsigned int at = 0u; at < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    (void)mmgr_line_finish(&line);
    s_barriers[0] = barrier("long", lift, 2ULL, 2ULL, 100ULL);
    s_script[0] = "0";
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_STRING("", s_options);
}

void test_a_barrier_at_its_start_past_its_ceiling_is_stuck_and_the_checks_end(void)
{
    s_barriers[0] = barrier("depth", "-DmaxRecDepth=1", 600ULL, 2ULL, 512ULL);
    s_script[0] = "0";
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_UINT(1u, s_checks);
}

void test_a_step_that_would_wrap_saturates_at_the_ceiling(void)
{
    s_barriers[0] = barrier("huge", "-Dhuge", ~0ULL / 2ULL, 4ULL, ~0ULL);
    s_script[0] = "0";
    s_script[1] = "E";
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_STRING(" huge=18446744073709551615", s_options);
}

void test_a_file_with_no_tool_plugin_says_so(void)
{
    s_tool_found = 0;
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("no tool plugin is lean4", why_read());
}

void test_a_file_that_cannot_be_read_or_is_not_utf8_says_so(void)
{
    s_file = EMBED_NULL;
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("/p/src/Main.lean: cannot read it", why_read());
    s_err.at = 0ULL;
    s_file = "\xff\xfe";
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("/p/src/Main.lean: cannot read it", why_read());
}

void test_a_toolchain_the_manifest_does_not_hold_says_so(void)
{
    s_manifest = "[{\"id\":\"rust\"}]";
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("the toolchain manifest has no lean", why_read());
}

void test_a_toolchain_whose_program_is_not_found_names_it(void)
{
    s_program_found = 0;
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("Lean: not found. Use File > Toolchains to install it or to set its folder", why_read());
    s_err.at = 0ULL;
    s_manifest = "[{\"id\":\"lean\"}]";
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("lean: not found. Use File > Toolchains to install it or to set its folder", why_read());
}

void test_a_file_past_the_code_that_impero_holds_says_so(void)
{
    s_code_fits = 0;
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("/p/src/Main.lean is larger than impero supports", why_read());
}

void test_a_copy_past_its_room_or_not_written_says_so_and_is_removed(void)
{
    s_copy_past = 1;
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("/p/src/.Main.validate.42.lean: cannot write it", why_read());
    TEST_ASSERT_EQUAL_STRING("/p/src/.Main.validate.42.lean", s_removed);
    s_err.at = 0ULL;
    s_copy_past = 0;
    s_write_ok = 0;
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("/p/src/.Main.validate.42.lean: cannot write it", why_read());
}

void test_a_command_not_made_or_a_check_that_does_not_run_fails(void)
{
    s_command_ok = 0;
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("no command", why_read());
    s_err.at = 0ULL;
    s_command_ok = 1;
    s_check_ok = 0;
    TEST_ASSERT_FALSE(validated());
    TEST_ASSERT_EQUAL_STRING("the prover did not run", why_read());
}

void test_a_file_with_no_project_above_it_reports_none(void)
{
    s_files_there = "";
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_STRING("-", s_reported);
    // a project marked by its second mark, nearer the file
    s_files_there = " /p/src/lean-toolchain ";
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_STRING("/p/src", s_reported);
}

void test_a_file_named_with_no_folder_or_stem_is_copied_where_it_is(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_on_validate, CliValidatePathCfg, .id_read = "lean4", .path = "Main",
                                .report = &s_report, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(".Main.validate.42.lean", s_written);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_on_validate, CliValidatePathCfg, .id_read = "lean4", .path = "/p/.hidden",
                                .report = &s_report, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("/p/..hidden.validate.42.lean", s_written);
}

void test_an_empty_file_counts_no_lines(void)
{
    s_file = "";
    TEST_ASSERT_TRUE(validated());
    s_file = "a\nb";
    TEST_ASSERT_TRUE(validated());
}

void test_a_validation_with_no_room_for_its_work_says_so(void)
{
    cli_unity_pool_filled(g_plugins_owner);
    TEST_ASSERT_FALSE(validated());
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING(command_line_message("validate.not-enough-memory-validate"), why_read());
}

void test_more_checks_than_the_run_allows_end_it(void)
{
    s_barriers[0] = barrier("slow", "-Dslow", 1ULL, 2ULL, ~0ULL);
    for (unsigned int at = 0u; at < CLI_VALIDATE_CHECKS; at += 1u)
    {
        s_script[at] = "0";
    }
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_UINT(CLI_VALIDATE_CHECKS, s_checks);
}

void test_a_barrier_from_zero_grows_to_zero_and_the_checks_end(void)
{
    s_barriers[0] = barrier("none", "-Dnone", 0ULL, 2ULL, 100ULL);
    s_script[0] = "0";
    s_script[1] = "0";
    s_script[2] = "0";
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_UINT(2u, s_checks);
}

void test_own_changes_past_their_room_count_none(void)
{
    s_own_past = 1;
    TEST_ASSERT_TRUE(validated());
}

void test_checks_past_their_text_keep_those_that_fit(void)
{
    static char setting[(CLI_VALIDATE_CHECKS_TEXT / 2u) + 8u];
    memor.set(&(MemoriaCfg){.dst = setting, .val = 's', .bytes = CLI_VALIDATE_CHECKS_TEXT / 2u});
    setting[CLI_VALIDATE_CHECKS_TEXT / 2u] = '\0';
    s_setting = setting;
    s_barriers[0] = barrier("slow", "-Dslow", 1ULL, 2ULL, ~0ULL);
    s_script[0] = "0";
    s_script[1] = "0";
    s_script[2] = "E";
    TEST_ASSERT_TRUE(validated());
    TEST_ASSERT_EQUAL_UINT(3u, s_checks);
    TEST_ASSERT_TRUE(CLI_UNITY_LENGTH(s_checks_text) < CLI_VALIDATE_CHECKS_TEXT);
}
