// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_jobs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_jobs.c
//
// Its cases come from the first suite test_command_line.
//
// test_command_line.c: the help wraps its lines and keeps every word and the width. It stays within its width and names
// every command. A run exits as its program does. A job goes by its id, the tail of its id or its title, and a run's
// words set values on a job
//
// The output and the errors are stand-ins, which record each line, and so are the terminal and its width. The catalog
// the command line reads is the case's. The search for the tree's tests gives those a case names. The values of a job,
// its runs as they show, and its run are stand-ins. Each passes through to the tree's own where a case asks. The pool's
// temporary cells refuse the one that a case names
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/runner/runner.h"
#include "includes/network/comms/comms.h"
#include "includes/network/comms/interface.h"
#include "includes/program/command_line/command_line_internal.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/tests/testing.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// whether the parts pass through to the tree's own, as the run of a real job does
static int s_real;
// each line written, `o:` for the output and `e:` for the errors, after a `|`
static char s_written[1u << 18u];
static unsigned long long s_longest;

static void written_put(const char *mark, const char *text, unsigned long long size)
{
    s_longest = (size > s_longest) ? size : s_longest;
    VerbaLinea line = {s_written, EMBED_SIZEOF(s_written), CLI_UNITY_LENGTH(s_written)};
    if ((line.at + size + 8u) >= EMBED_SIZEOF(s_written))
    {
        return;
    }
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, mark);
    mmgr_line_put_n(&line, text, size);
    (void)mmgr_line_finish(&line);
}

static void out_given(const CommandLineCommandLineCtx *args)
{
    if (s_real)
    {
        command_line_internal.out(args);
        return;
    }
    written_put("o:", args->text, CLI_UNITY_LENGTH(args->text));
}

static void err_given(const CommandLineCommandLineCtx *args)
{
    if (s_real)
    {
        command_line_internal.err(args);
        return;
    }
    written_put("e:", args->text, CLI_UNITY_LENGTH(args->text));
}

static int contains_given(const CommandLineCommandLineCtx *args)
{
    return command_line_internal.contains_word(args);
}

static void out_line_given(const CommandLineTextSizeCtx *args)
{
    if (s_real)
    {
        command_line_text_size_internal.out_line(args);
        return;
    }
    written_put("o:", args->text, args->size);
}

static void err_line_given(const CommandLineTextSizeCtx *args)
{
    if (s_real)
    {
        command_line_text_size_internal.err_line(args);
        return;
    }
    written_put("e:", args->text, args->size);
}

static void cut_given(const CommandLineTextSizeCtx *args)
{
    command_line_text_size_internal.cut(args);
}

// the catalog the command line reads
static Catalog s_catalog;

static Catalog *catalog_given(const CommandLineWordCtx *args)
{
    (void)args;
    return &s_catalog;
}

// the tests the search finds
static const CliTest *s_tests;
static unsigned int s_test_count;

static void tests_find_given(const CliTestingRootCfg *args)
{
    for (unsigned int at = 0u; at < s_test_count; at += 1u)
    {
        args->each(&(CliTestEachCfg){.context = args->context, .test = &s_tests[at]});
    }
}

// whether a job's values read, its runs show, and its run starts, and the events that its run gives
static int s_values_read;
static int s_shown;
static int s_starts;
// the reason each failure gives, and the first line a job's runs show
static const char *s_reason;
static const char *s_displayed;
static const RunEvent *s_events;
static unsigned int s_event_count;

static int job_values_given(const CommandLineCatalogCtx *args)
{
    if (s_real)
    {
        return command_line_catalog_internal.job_values(args);
    }
    if (!s_values_read)
    {
        mmgr_line_put(args->err_msg, (s_reason != EMBED_NULL) ? s_reason : "no value for name");
    }
    return s_values_read;
}

static int show_given(const RunnerErrMsgRootCfg *args)
{
    if (!s_shown)
    {
        mmgr_line_put(args->err_msg, (s_reason != EMBED_NULL) ? s_reason : "no program");
        return 0;
    }
    args->each(&(EachDisplayedCfg){.context = args->context,
                                   .displayed = (s_displayed != EMBED_NULL) ? s_displayed : "cc -o a a.c"});
    args->each(&(EachDisplayedCfg){.context = args->context, .displayed = "./a"});
    return 1;
}

static int runs_start_given(const RunnerErrMsgCfg *args)
{
    if (s_real)
    {
        return runner_err_msg.runs_start(args);
    }
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, (s_reason != EMBED_NULL) ? s_reason : "no runner");
        return 0;
    }
    for (unsigned int at = 0u; at < s_event_count; at += 1u)
    {
        args->sink.emit(&(EachEventCfg){.context = args->sink.context, .event = &s_events[at]});
    }
    *args->run_number_pointer = 9ULL;
    return 1;
}

static void runs_wait_given(const RunnerErrMsgRunNumberCfg *args)
{
    if (s_real)
    {
        runner_err_msg_run_number.runs_wait(args);
    }
}

// the terminal's width, and whether the output is a terminal
static unsigned int s_width;
static int s_terminal;

static unsigned int width_given(void)
{
    return s_width;
}

static int terminal_given(void)
{
    return s_terminal;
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

static const CommandLineNsTable s_test_out = {.out = out_given, .err = err_given, .contains_word = contains_given};
static const CommandLineTextSizeNs s_test_lines = {
    .out_line = out_line_given, .err_line = err_line_given, .cut = cut_given};
static const CommandLineWordNs s_test_word = {.catalog = catalog_given};
static const CliTestingRootNs s_test_find = {.tests_find = tests_find_given};
static const CommandLineCatalogNs s_test_values = {.job_values = job_values_given};
static const RunnerErrMsgRootNs s_test_show = {.show = show_given};
static const RunnerErrMsgNs s_test_start = {.runs_start = runs_start_given};
static const RunnerErrMsgRunNumberNs s_test_wait = {.runs_wait = runs_wait_given};

#define command_line_internal s_test_out
#define command_line_text_size_internal s_test_lines
#define command_line_word_internal s_test_word
#define cli_testing_root s_test_find
#define command_line_catalog_internal s_test_values
#define runner_err_msg_root s_test_show
#define runner_err_msg s_test_start
#define runner_err_msg_run_number s_test_wait
#define command_line_width width_given
#define output_terminal terminal_given
#define g_platform_guard s_test_guard
#include "ui/cli/src/command_line/command_line_jobs.c"
#undef command_line_internal
#undef command_line_text_size_internal
#undef command_line_word_internal
#undef cli_testing_root
#undef command_line_catalog_internal
#undef runner_err_msg_root
#undef runner_err_msg
#undef runner_err_msg_run_number
#undef command_line_width
#undef output_terminal
#undef g_platform_guard

// ---- the catalog ----

#define JOBS_MAX (LINE_JOBS + 2u)

static CatalogJob s_jobs[JOBS_MAX];
static Param s_params[16];
static CatalogStep s_steps[16];
static Arg s_args[16];
static unsigned int s_lists[64];
static char s_text[1u << 20u];

static void catalog_begun(void)
{
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = JOBS_MAX,
               .params = s_params, .params_max = 16u, .steps = s_steps, .steps_max = 16u, .request = s_args,
               .args_max = 16u, .lists = s_lists, .lists_max = 64u, .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
}

static unsigned int job_add(const char *id, const char *title, const char *about)
{
    return EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = &s_catalog, .id = id, .group = "build",
                      .title = title, .file = "build.sh", .about = about, .opens = "");
}

static const char *said(void)
{
    return s_written;
}

void setUp(void)
{
    cli_unity_begun();
    s_real = 0;
    s_written[0] = '\0';
    s_longest = 0ULL;
    s_tests = EMBED_NULL;
    s_test_count = 0u;
    s_values_read = 1;
    s_shown = 1;
    s_starts = 1;
    s_events = EMBED_NULL;
    s_event_count = 0u;
    s_reason = EMBED_NULL;
    s_displayed = EMBED_NULL;
    s_width = 100u;
    s_terminal = 0;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    catalog_begun();
}

void tearDown(void)
{
}

// ---- command_line_tests_list ----

static const CliTest s_two[2] = {{"tests/test_a.py::test_one", "tests/test_a.py", EMBED_NULL, "test_one", 3u},
                                 {"tests/test_a.py::Checks::test_two", "tests/test_a.py", "Checks", "test_two", 9u}};

static int tests_listed(const char *const *words, unsigned int count)
{
    return EMBED_CALL(command_line_tests_list, CommandLineRootCtx, .root = "/tree", .words = words, .count = count);
}

void test_the_tests_list_each_by_its_id_and_line(void)
{
    static const char *const s_words[1] = {"--quiet"};
    s_tests = s_two;
    s_test_count = 2u;
    TEST_ASSERT_EQUAL_INT(0, tests_listed(s_words, 1u));
    TEST_ASSERT_EQUAL_STRING("|o:tests/test_a.py::test_one  line 4|o:tests/test_a.py::Checks::test_two  line 10",
                             said());
}

void test_a_tree_with_no_test_says_so(void)
{
    TEST_ASSERT_EQUAL_INT(NO_CODE, tests_listed(EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("|e:the project contains no test that pytest or unittest finds", said());
}

void test_the_tests_list_as_json(void)
{
    static const char *const s_words[2] = {"x", "--json"};
    s_tests = s_two;
    s_test_count = 2u;
    TEST_ASSERT_EQUAL_INT(0, tests_listed(s_words, 2u));
    CLI_TEST_ASSERT_CONTAINS("|o:[\n  {\n    \"id\": \"tests/test_a.py::test_one\"", said());
    CLI_TEST_ASSERT_CONTAINS("\"class\": \"Checks\"", said());
    s_written[0] = '\0';
    s_test_count = 0u;
    TEST_ASSERT_EQUAL_INT(0, tests_listed(s_words + 1, 1u));
    TEST_ASSERT_EQUAL_STRING("|o:[]", said());
}

void test_no_cell_for_the_json_list_says_so(void)
{
    static const char *const s_words[1] = {"--json"};
    s_refused = 1u;
    TEST_ASSERT_EQUAL_INT(NO_CODE, tests_listed(s_words, 1u));
    TEST_ASSERT_EQUAL_STRING("|e:not enough memory for the list of tests", said());
}

// ---- command_line_jobs_list ----

static int jobs_listed(const char *word)
{
    return EMBED_CALL(command_line_jobs_list, CommandLineWordCtx, .word_text = word, .root = "/tree");
}

void test_the_jobs_list_each_padded_to_the_longest_id_with_its_whole_about(void)
{
    (void)job_add("build/a", "A", "builds a");
    (void)job_add("test/longer", "B", "tests b");
    TEST_ASSERT_EQUAL_INT(0, jobs_listed(EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("|o:build/a      builds a|o:test/longer  tests b", said());
}

void test_a_word_lists_the_jobs_whose_id_title_or_about_contains_it(void)
{
    (void)job_add("build/a", "Alpha", "builds a");
    (void)job_add("test/b", "Beta", "runs checks");
    (void)job_add("deploy/c", "Gamma", "sends");
    TEST_ASSERT_EQUAL_INT(0, jobs_listed("Beta"));
    TEST_ASSERT_EQUAL_STRING("|o:test/b  runs checks", said());
    s_written[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, jobs_listed("checks"));
    TEST_ASSERT_EQUAL_STRING("|o:test/b  runs checks", said());
    s_written[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, jobs_listed("build"));
    TEST_ASSERT_EQUAL_STRING("|o:build/a  builds a", said());
    s_written[0] = '\0';
    TEST_ASSERT_EQUAL_INT(NO_CODE, jobs_listed("nothing"));
    TEST_ASSERT_EQUAL_STRING("|e:no job contains that word", said());
}

void test_at_a_terminal_an_about_is_cut_to_the_width_or_left_out(void)
{
    (void)job_add("a", "A", "a long about that runs well past the width of the terminal that the reader has");
    s_terminal = 1;
    s_width = 30u;
    TEST_ASSERT_EQUAL_INT(0, jobs_listed(EMBED_NULL));
    TEST_ASSERT_TRUE(s_longest <= 30u);
    CLI_TEST_ASSERT_CONTAINS("|o:a  a long about", said());
    s_written[0] = '\0';
    s_width = 10u;
    TEST_ASSERT_EQUAL_INT(0, jobs_listed(EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("|o:a", said());
}

void test_an_id_past_forty_eight_characters_pads_the_others_to_forty_eight(void)
{
    (void)job_add("a", "A", "first");
    (void)job_add("an/id/of/far/more/than/forty/eight/characters/in/all", "B", "second");
    TEST_ASSERT_EQUAL_INT(0, jobs_listed(EMBED_NULL));
    CLI_TEST_ASSERT_CONTAINS("|o:a                                                 first", said());
}

void test_a_line_past_its_room_is_written_empty(void)
{
    static char s_about[(1u << 16u) + 16u];
    memor.set(&(MemoriaCfg){.dst = s_about, .val = 'w', .bytes = 1u << 16u});
    s_about[1u << 16u] = '\0';
    (void)job_add("a", "A", s_about);
    TEST_ASSERT_EQUAL_INT(0, jobs_listed(EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("|o:", said());
}

void test_the_jobs_list_stops_at_its_max(void)
{
    for (unsigned int at = 0u; at < (LINE_JOBS + 1u); at += 1u)
    {
        char id[16];
        VerbaLinea line = {id, EMBED_SIZEOF(id), 0ULL};
        mmgr_line_put(&line, "j");
        mmgr_line_decimal(&line, at, 4u);
        (void)mmgr_line_finish(&line);
        (void)job_add(id, "J", "");
    }
    TEST_ASSERT_EQUAL_INT(0, jobs_listed(EMBED_NULL));
    TEST_ASSERT_NULL(
        cellul.find(&(CatenaFinitaCfg){.src = said(), .cap = POOL_BYTES, .other = "j4096", .other_cap = POOL_BYTES}));
    CLI_TEST_ASSERT_CONTAINS("|o:j4095", said());
}

void test_no_cell_for_the_jobs_list_lists_none(void)
{
    (void)job_add("a", "A", "");
    s_refused = 1u;
    TEST_ASSERT_EQUAL_INT(0, jobs_listed(EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("", said());
}

// ---- command_line_job_show ----

static void shown(unsigned int job)
{
    EMBED_CALL(command_line_job_show, CommandLineRootCtx, .root = "/tree", .catalog = &s_catalog, .job = job);
}

void test_a_job_shows_its_title_file_about_values_and_runs(void)
{
    const unsigned int job = job_add("build/app", "App", "builds the app");
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = &s_catalog, .key = "mode", .type = "choice",
               .required = 1);
    EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = &s_catalog, .choice = "debug");
    EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = &s_catalog, .choice = "release");
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = &s_catalog, .key = "name", .type = "text",
               .required = 0);
    shown(job);
    TEST_ASSERT_EQUAL_STRING(
        "|o:build/app|o:  title  App|o:  file   build.sh|o:|o:  builds the app|o:|o:values|o:  "
        "mode  choice  required  default debug|o:      debug, release|o:  name  text|o:|o:runs|o:  "
        "$ cc -o a a.c|o:  $ ./a",
        said());
}

void test_a_job_with_no_about_or_values_shows_its_runs(void)
{
    const unsigned int job = job_add("a", "A", "");
    shown(job);
    TEST_ASSERT_EQUAL_STRING("|o:a|o:  title  A|o:  file   build.sh|o:|o:runs|o:  $ cc -o a a.c|o:  $ ./a", said());
}

void test_runs_that_do_not_show_say_why(void)
{
    const unsigned int job = job_add("a", "A", "");
    s_shown = 0;
    shown(job);
    CLI_TEST_ASSERT_CONTAINS("|o:runs|o:  no program", said());
    s_written[0] = '\0';
    s_values_read = 0;
    shown(job);
    CLI_TEST_ASSERT_CONTAINS("|o:runs|o:  no value for name", said());
    s_written[0] = '\0';
    s_taken = 0u;
    s_refused = 1u;
    shown(job);
    CLI_TEST_ASSERT_CONTAINS("|o:runs|o:  the cells cannot meet the values a job is displayed with", said());
}

// ---- command_line_job_run ----

static int job_ran(unsigned int job)
{
    return EMBED_CALL(command_line_job_run, CommandLineRootCtx, .root = "/tree", .catalog = &s_catalog, .job = job,
                      .words = EMBED_NULL, .count = 0u);
}

void test_a_run_prints_its_lines_and_its_end_and_exits_with_its_code(void)
{
    static const char s_views[2][PATH_MAX_LEN] = {"out/a.html", "out/b.html"};
    static const RunEvent s_run_events[6] = {
        {RUN_EVENT_START, 9ULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0, 0LL, 0, EMBED_NULL, 0u, EMBED_NULL, 0.0},
        {RUN_EVENT_LINE, 9ULL, EMBED_NULL, "command", "cc -o a a.c", 0, 0LL, 0, EMBED_NULL, 0u, EMBED_NULL, 1.0},
        {RUN_EVENT_LINE, 9ULL, EMBED_NULL, "stdout", "built", 0, 0LL, 0, EMBED_NULL, 0u, EMBED_NULL, 2.0},
        {RUN_EVENT_LINE, 9ULL, EMBED_NULL, "stderr", "a warning", 0, 0LL, 0, EMBED_NULL, 0u, EMBED_NULL, 3.0},
        {RUN_EVENT_LINE + 99u, 9ULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 1, 3LL, 0, s_views, 2u, "out/a", 4.0},
    };
    const unsigned int job = job_add("a", "A", "");
    s_events = s_run_events;
    s_event_count = 5u;
    TEST_ASSERT_EQUAL_INT(3, job_ran(job));
    TEST_ASSERT_EQUAL_STRING("|e:$ cc -o a a.c|o:built|e:a warning|e:page out/a.html|e:page out/b.html|e:made out/a",
                             said());
}

void test_a_run_that_ends_with_no_code_or_does_not_end_exits_with_none(void)
{
    static const RunEvent s_run_events[1] = {
        {RUN_EVENT_LINE + 99u, 9ULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0, 0LL, 1, EMBED_NULL, 0u, EMBED_NULL, 4.0}};
    const unsigned int job = job_add("a", "A", "");
    s_events = s_run_events;
    s_event_count = 1u;
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_ran(job));
    s_event_count = 0u;
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_ran(job));
}

void test_a_run_whose_values_or_start_fail_says_why(void)
{
    const unsigned int job = job_add("a", "A", "");
    s_values_read = 0;
    TEST_ASSERT_EQUAL_INT(WRONG, job_ran(job));
    TEST_ASSERT_EQUAL_STRING("|e:no value for name", said());
    s_written[0] = '\0';
    s_values_read = 1;
    s_taken = 0u;
    s_refused = 1u;
    TEST_ASSERT_EQUAL_INT(WRONG, job_ran(job));
    TEST_ASSERT_EQUAL_STRING("|e:the cells cannot meet the values a job is run with", said());
    s_written[0] = '\0';
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(WRONG, job_ran(job));
    TEST_ASSERT_EQUAL_STRING("|e:no runner", said());
}

// ---- the lines past their room ----

// a text of `size` bytes of `byte`, in a cell of the case's
static const char *long_text(char byte, unsigned long long size)
{
    static char s_long[(1u << 17u) + 8u];
    TEST_ASSERT_TRUE(size < EMBED_SIZEOF(s_long));
    memor.set(&(MemoriaCfg){.dst = s_long, .val = byte, .bytes = size});
    s_long[size] = '\0';
    return s_long;
}

void test_a_test_whose_id_passes_its_line_is_written_empty(void)
{
    const CliTest one = {long_text('t', PATH_MAX_LEN * 2u), "a.py", EMBED_NULL, "t", 0u};
    s_tests = &one;
    s_test_count = 1u;
    static const char *const s_words[2] = {"--json", "--json"};
    TEST_ASSERT_EQUAL_INT(0, tests_listed(s_words + 1, 0u));
    TEST_ASSERT_EQUAL_STRING("|o:", said());
    s_written[0] = '\0';
    // the call reads the second word past the first that asks for JSON
    s_test_count = 0u;
    TEST_ASSERT_EQUAL_INT(0, tests_listed(s_words, 2u));
}

void test_tests_past_the_room_of_the_list_are_not_read(void)
{
    // 45000 tests of 100 bytes' ids pass the 4 MiB of the list, which no longer reads as JSON
    static CliTest s_many[45000];
    const char *const id = long_text('i', 100u);
    for (unsigned int at = 0u; at < 45000u; at += 1u)
    {
        s_many[at] = (CliTest){id, "a.py", EMBED_NULL, "t", at};
    }
    s_tests = s_many;
    s_test_count = 45000u;
    static const char *const s_words[1] = {"--json"};
    TEST_ASSERT_EQUAL_INT(0, tests_listed(s_words, 1u));
    TEST_ASSERT_EQUAL_STRING("|o:", said());
}

void test_a_terminal_narrower_than_the_ids_shows_no_about(void)
{
    (void)job_add("an_id", "A", "about");
    s_terminal = 1;
    s_width = 3u;
    TEST_ASSERT_EQUAL_INT(0, jobs_listed(EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("|o:an_id", said());
}

void test_a_shown_line_past_its_room_is_written_empty(void)
{
    const unsigned int job = job_add("a", "A", "");
    s_displayed = long_text('d', 1u << 16u);
    shown(job);
    CLI_TEST_ASSERT_CONTAINS("|o:runs|o:|o:  $ ./a", said());
}

void test_a_value_or_its_choices_past_their_room_are_written_empty(void)
{
    const unsigned int job = job_add("a", "A", "");
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = &s_catalog, .key = long_text('k', 1u << 16u),
               .type = "text", .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = &s_catalog, .key = "pick", .type = "choice",
               .required = 0);
    const char *const choice = long_text('c', 4096u);
    for (unsigned int at = 0u; at < 20u; at += 1u)
    {
        EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = &s_catalog, .choice = choice);
    }
    TEST_ASSERT_FALSE(s_catalog.full);
    shown(job);
    CLI_TEST_ASSERT_CONTAINS("|o:values|o:|o:  pick  choice  default ", said());
}

void test_a_reason_past_its_room_is_written_empty(void)
{
    const unsigned int job = job_add("a", "A", "");
    s_reason = long_text('r', 8192u);
    s_shown = 0;
    shown(job);
    CLI_TEST_ASSERT_CONTAINS("|o:runs|o:  ", said());
    s_written[0] = '\0';
    s_values_read = 0;
    TEST_ASSERT_EQUAL_INT(WRONG, job_ran(job));
    TEST_ASSERT_EQUAL_STRING("|e:", said());
    s_written[0] = '\0';
    s_values_read = 1;
    s_starts = 0;
    TEST_ASSERT_EQUAL_INT(WRONG, job_ran(job));
    TEST_ASSERT_EQUAL_STRING("|e:", said());
}

void test_a_run_line_past_its_room_is_written_empty(void)
{
    static RunEvent s_run_events[1] = {
        {RUN_EVENT_LINE, 9ULL, EMBED_NULL, "command", EMBED_NULL, 0, 0LL, 0, EMBED_NULL, 0u, EMBED_NULL, 1.0}};
    s_run_events[0].text = long_text('l', 1u << 16u);
    const unsigned int job = job_add("a", "A", "");
    s_events = s_run_events;
    s_event_count = 1u;
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_ran(job));
    TEST_ASSERT_EQUAL_STRING("|e:", said());
}

// a job run for real, what it answered recorded, once for the process
static int s_run_result;
static int s_run_python;
static int s_run_code;

static void run_result(void)
{
    static CatalogJob s_run_jobs[4];
    static Param s_run_params[4];
    static CatalogStep s_run_steps[4];
    static Arg s_run_args[4];
    static unsigned int s_run_lists[16];
    static char s_run_text[4096];
    static Catalog s_run_catalog;
    char python[PATH_MAX_LEN];
    char root[PATH_MAX_LEN];
    char script[PATH_MAX_LEN];
    if (s_run_result)
    {
        return;
    }
    s_run_result = 1;
    s_run_python = EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python);
    if (!s_run_python)
    {
        return;
    }
    cli_unity_folder("channel", root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = "print.py", .joined = script);
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = script,
                     .bytes = "print('done')\n", .size = 14ULL);
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_run_catalog, .jobs = s_run_jobs, .jobs_max = 4u,
               .params = s_run_params, .params_max = 4u, .steps = s_run_steps, .steps_max = 4u, .request = s_run_args,
               .args_max = 4u, .lists = s_run_lists, .lists_max = 16u, .text_out = s_run_text, .text_max = 4096u);
    const unsigned int job =
        EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = &s_run_catalog, .id = "test/print",
                   .group = "test", .title = "print", .file = "print.py", .about = "", .opens = "");
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = &s_run_catalog, .program = PROGRAM_PYTHON,
               .text = "print.py", .tool_program = EMBED_NULL, .system = 0);
    s_real = 1;
    s_run_code = EMBED_CALL(command_line_job_run, CommandLineRootCtx, .root = root, .catalog = &s_run_catalog,
                            .job = job, .words = EMBED_NULL, .count = 0u);
}

void test_a_run_at_the_terminal_exits_0(void)
{
    run_result();
    if (!s_run_python)
    {
        TEST_IGNORE_MESSAGE("no Python on this machine");
    }
    TEST_ASSERT_EQUAL_INT(0, s_run_code);
}
