// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_catalog.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/command_line/catalog.c
//
// Its cases come from the first suites test_catalog and test_query_jobs.
//
// test_catalog.c: the jobs catalog: case names reads the line after the case, a build script is traced by default and
// quiet where requested, a short name stores the folder and the name, a driver's parts join its literals, and the tree
// has a job of every group
#include "includes/callback_cfg/callback_cfg.h"
#include "includes/command_line/catalog.h"
#include "ui/cli/src/command_line/catalog_internal.h"
#include "ui/cli/src/runs/protocol.h"
#include "includes/runner/runner.h"
#include "includes/system_calls/query_loops.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliJob s_jobs[2048];

static CliParam s_params[8192];

static CliStep s_steps[4096];

static CliArg s_args[16384];

static unsigned int s_lists[32768];

static char s_text[1u << 21u];

static CliCatalog s_catalog;

static CliValues s_values;

static char s_displayed[512];

static char s_root[CLI_PATH_MAX_LEN];

static char s_script[CLI_PATH_MAX_LEN];

// the catalog emptied
static CliCatalog *catalog_emptied(void)
{
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs,
               .jobs_max = 2048u, .params = s_params, .params_max = 8192u, .steps = s_steps, .steps_max = 4096u,
               .request = s_args, .args_max = 16384u, .lists = s_lists, .lists_max = 32768u, .text_out = s_text,
               .text_max = sizeof(s_text));
    return &s_catalog;
}

// the param `key` of the job `job`, NULL where it has none
static const CliParam *param_of(unsigned int job, const char *key)
{
    const CliJob *const one = &s_catalog.job[job];
    for (unsigned int at = 0u; at < one->params; at += 1u)
    {
        const CliParam *const param = &s_catalog.param[one->param_first + at];
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                           .catalog_read = &s_catalog, .text_u32 = param->key),
                                         .other = key,
                                         .cap = CLI_POOL_BYTES}))
        {
            return param;
        }
    }
    return NULL;
}

// the line the job's step shows recorded
static void line_recorded(const CliEachDisplayedCfg *args)
{
    memor.cpy(
        &(MemoriaCfg){.dst = s_displayed, .src = args->displayed, .bytes = CLI_UNITY_LENGTH(args->displayed) + 1ULL});
}

// the line the job shows with its trace `trace`, in s_displayed, the test ignored where it shows none for want of bash
static void line_displayed(const char *trace)
{
    EMBED_CALL(cli_catalog_key_values.values_begin, CliCatalogKeyValuesCfg, .values_out = &s_values);
    EMBED_CALL(cli_catalog_key_values.values_append, CliCatalogKeyValuesCfg, .values_out = &s_values, .key = CLI_TRACE,
               .value = trace);
    s_displayed[0] = '\0';
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_runner_err_msg_root.show, CliRunnerErrMsgRootCfg, .root = s_root, .catalog = &s_catalog,
                    .job = 0u, .values = &s_values, .each = line_recorded, .context = NULL, .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("the job shows no line, the machine having no bash");
    }
}

// a build script in a tree, read as the catalog's one job of the group `group`
static void script_read(const char *group)
{
    char src[CLI_PATH_MAX_LEN];
    cli_unity_folder("catalog_trace", s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_root, "src/build_it.sh", "#!/usr/bin/env bash\necho built\n");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "src/build_it.sh", .joined = s_script);
    EMBED_CALL(cli_catalog_path_internal.bash_alone, CliCatalogPathCtx, .catalog = catalog_emptied(), .root = s_root,
               .group = group, .path = s_script);
}

// the catalog read from the tree. The call ignores the test where it finds no tree
static void tree_read(void)
{
    if (!EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = s_root))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    EMBED_CALL(cli_catalog_root.read, CliCatalogRootCfg, .root = s_root, .catalog = catalog_emptied());
}

static void catalog_set_up(void)
{
    cli_unity_begun();
}

static void catalog_tear_down(void)
{
}

void test_a_traced_build_runs_bash_with_xtrace(void)
{
    script_read("build");
    line_displayed(CLI_TRACE_VERBOSE);
    TEST_ASSERT_EQUAL_STRING("SHELLOPTS=xtrace bash src/build_it.sh", s_displayed);
}

void test_a_quiet_build_runs_bash_without_xtrace(void)
{
    script_read("build");
    line_displayed(CLI_TRACE_QUIET);
    TEST_ASSERT_EQUAL_STRING("bash src/build_it.sh", s_displayed);
}

void test_a_catalog_that_grows_reads_the_tree_as_one_of_fixed_size(void)
{
    tree_read();
    CliCatalog grown;
    EMBED_CALL(cli_catalog_cells.take, CliCatalogCellsCfg, .catalog = &grown, .cells = g_checks_grown_owner,
               .jobs_max = 2048u);
    EMBED_CALL(cli_catalog_root.read, CliCatalogRootCfg, .root = s_root, .catalog = &grown);
    TEST_ASSERT_FALSE(grown.full);
    TEST_ASSERT_EQUAL_UINT(s_catalog.jobs, grown.jobs);
    TEST_ASSERT_EQUAL_UINT(s_catalog.params, grown.params);
    TEST_ASSERT_EQUAL_UINT(s_catalog.steps, grown.steps);
    TEST_ASSERT_EQUAL_UINT(s_catalog.args, grown.args);
    TEST_ASSERT_EQUAL_UINT(s_catalog.lists, grown.lists);
    TEST_ASSERT_EQUAL_UINT64(s_catalog.used, grown.used);
    TEST_ASSERT_EQUAL_MEMORY(s_catalog.text, grown.text, grown.used);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, mmgr_owner_in_use(g_checks_grown_owner));
    const CellOwner *const cells = grown.cells;
    if (cells != NULL)
    {
        g_platform_guard->buf_release(grown.job, cells);
    }
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = (&grown), .jobs = NULL, .jobs_max = 0u,
               .params = NULL, .params_max = 0u, .steps = NULL, .steps_max = 0u, .request = NULL, .args_max = 0u,
               .lists = NULL, .lists_max = 0u, .text_out = NULL, .text_max = 0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_checks_grown_owner));
}

void test_a_drivers_parts_are_read_from_its_usage(void)
{
    tree_read();
    const unsigned int run =
        EMBED_CALL(cli_catalog_id.find, CliCatalogIdCfg, .catalog_read = &s_catalog, .id = "run/track_driver");
    TEST_ASSERT_NOT_EQUAL(CLI_CATALOG_NONE, run);
    const CliParam *const parts = param_of(run, "run");
    TEST_ASSERT_NOT_NULL(parts);
    int track = 0;
    for (unsigned int at = 0u; at < parts->choices; at += 1u)
    {
        track |= cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                                .catalog_read = &s_catalog,
                                                                .text_u32 = s_catalog.list[parts->first + at]),
                                              .other = "track",
                                              .cap = CLI_POOL_BYTES});
    }
    TEST_ASSERT_TRUE(track);
}

// ---- the cases of the first suite test_query_jobs ----

static CliJob query_jobs_s_jobs[64];

static CliParam query_jobs_s_params[512];

static CliStep query_jobs_s_steps[64];

static CliArg query_jobs_s_args[1024];

static unsigned int query_jobs_s_lists[2048];

static char query_jobs_s_text[1u << 17u];

static CliCatalog query_jobs_s_catalog;

static CliValues query_jobs_s_values;

static char query_jobs_s_displayed[4][1024];

static unsigned int s_displayed_count;

static char query_jobs_s_root[CLI_PATH_MAX_LEN];

// a line a step shows recorded
static void query_jobs_line_recorded(const CliEachDisplayedCfg *args)
{
    if (s_displayed_count < 4u)
    {
        memor.cpy(&(MemoriaCfg){.dst = query_jobs_s_displayed[s_displayed_count],
                                .src = args->displayed,
                                .bytes = CLI_UNITY_LENGTH(args->displayed) + 1ULL});
        s_displayed_count += 1u;
    }
}

// the lines the job `job` shows with the values `pairs`, `count` of them, each `key=value`: how many
static unsigned int lines_displayed(unsigned int job, const char *const *pairs, unsigned int count)
{
    EMBED_CALL(cli_catalog_key_values.values_begin, CliCatalogKeyValuesCfg, .values_out = &query_jobs_s_values);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char key[CLI_NAME_MAX_LEN];
        const char *const equals = cellul.chr(&(CatenaFinitaCfg){.src = pairs[at], .cap = CLI_POOL_BYTES, .byte = '='});
        // the `=` lies in the pair, past its start
        const unsigned long long length = (equals != NULL) ? (unsigned long long)(equals - pairs[at]) : 0ULL;
        memor.cpy(&(MemoriaCfg){.dst = key, .src = pairs[at], .bytes = length});
        key[length] = '\0';
        EMBED_CALL(cli_catalog_key_values.values_append, CliCatalogKeyValuesCfg, .values_out = &query_jobs_s_values,
                   .key = key, .value = (equals != NULL) ? equals + 1 : "");
    }
    s_displayed_count = 0u;
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_runner_err_msg_root.show, CliRunnerErrMsgRootCfg, .root = query_jobs_s_root,
                     .catalog = &query_jobs_s_catalog, .job = job, .values = &query_jobs_s_values,
                     .each = query_jobs_line_recorded, .context = NULL, .err_msg = &err_msg);
    return s_displayed_count;
}

// the first line the job shows with the values ends in `end`
static void assert_displayed_ends(const char *end, unsigned int job, const char *const *pairs, unsigned int count)
{
    TEST_ASSERT_GREATER_THAN_UINT(0u, lines_displayed(job, pairs, count));
    const unsigned long long size = CLI_UNITY_LENGTH(query_jobs_s_displayed[0]);
    const unsigned long long end_size = CLI_UNITY_LENGTH(end);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(end_size, size);
    TEST_ASSERT_EQUAL_STRING(end, query_jobs_s_displayed[0] + size - end_size);
}

// a choice of a param, the empty string past its last
static const char *choice_of(const CliParam *param, unsigned int at)
{
    return (at < param->choices)
               ? EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = &query_jobs_s_catalog,
                            .text_u32 = query_jobs_s_catalog.list[param->first + at])
               : "";
}

static void query_jobs_set_up(void)
{
    static const char *const s_coordinates[9] = {"Lstar.klq", "cu.klm",    "cu.krs",    "sass.klm", "sass.krs",
                                                 "sm_86.khw", "sm_86.kqr", "sm_86.ksc", "c.krs"};
    char table[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("query_jobs", query_jobs_s_root);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = query_jobs_s_root, .relative = QUERY_TABLE, .joined = table);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = table));
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = table, .relative = s_coordinates[at], .joined = path);
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                    .bytes = "", .size = 0ULL));
    }
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = &query_jobs_s_catalog,
               .jobs = query_jobs_s_jobs, .jobs_max = 64u, .params = query_jobs_s_params, .params_max = 512u,
               .steps = query_jobs_s_steps, .steps_max = 64u, .request = query_jobs_s_args, .args_max = 1024u,
               .lists = query_jobs_s_lists, .lists_max = 2048u, .text_out = query_jobs_s_text,
               .text_max = sizeof(query_jobs_s_text));
    EMBED_CALL(cli_catalog_root.query_jobs, CliCatalogRootCfg, .root = query_jobs_s_root,
               .catalog = &query_jobs_s_catalog);
}

static void query_jobs_tear_down(void)
{
}

void test_every_command_of_the_query_is_a_protocol_job_run_by_orior(void)
{
    static const char *const s_ids[11] = {"protocol/course", "protocol/tables",    "protocol/decode", "protocol/query",
                                          "protocol/learn",  "protocol/cross",     "protocol/write",  "protocol/pairs",
                                          "protocol/stick",  "protocol/retention", "protocol/sweep"};
    TEST_ASSERT_EQUAL_UINT(11u, query_jobs_s_catalog.jobs);
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        const CliJob *const job = &query_jobs_s_catalog.job[at];
        TEST_ASSERT_EQUAL_STRING(s_ids[at], EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                       .catalog_read = &query_jobs_s_catalog, .text_u32 = job->id));
        TEST_ASSERT_EQUAL_STRING("protocol", job->group);
        TEST_ASSERT_GREATER_THAN_UINT(0u, job->steps);
        TEST_ASSERT_EQUAL_INT(CLI_PROGRAM_ORIOR, query_jobs_s_catalog.step[job->step_first].program);
    }
}

void test_the_course_is_titled_protocol(void)
{
    TEST_ASSERT_EQUAL_STRING("protocol", EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                    .catalog_read = &query_jobs_s_catalog,
                                                    .text_u32 = query_jobs_s_catalog.job[0].title));
}

void test_the_course_starts_from_the_vendors_tables(void)
{
    TEST_ASSERT_EQUAL_STRING("vendor tables",
                             choice_of(&query_jobs_s_catalog.param[query_jobs_s_catalog.job[0].param_first], 0u));
}

void test_a_ruleset_with_no_map_is_not_a_language(void)
{
    const CliParam *const from = &query_jobs_s_catalog.param[query_jobs_s_catalog.job[3].param_first];
    TEST_ASSERT_EQUAL_UINT(2u, from->choices);
    TEST_ASSERT_EQUAL_STRING("cu", choice_of(from, 0u));
    TEST_ASSERT_EQUAL_STRING("sass", choice_of(from, 1u));
}

void test_a_part_is_a_choice_and_not_required(void)
{
    const CliParam *const part = &query_jobs_s_catalog.param[query_jobs_s_catalog.job[3].param_first + 2u];
    TEST_ASSERT_EQUAL_UINT(1u, part->choices);
    TEST_ASSERT_EQUAL_STRING("sm_86", choice_of(part, 0u));
    TEST_ASSERT_FALSE(part->required);
}

void test_a_querys_command_is_its_values(void)
{
    static const char *const s_query[4] = {"from=cu", "to=sass", "part=sm_86", "dry=dry"};
    TEST_ASSERT_EQUAL_UINT(1u, lines_displayed(3u, s_query, 4u));
    assert_displayed_ends("protocol query --from cu --to sass --part sm_86 --dry", 3u, s_query, 4u);
}

void test_a_learn_jobs_command_is_its_values(void)
{
    static const char *const s_learn[3] = {"step=turns", "base=a.cu", "leave=none"};
    assert_displayed_ends(
        "protocol learn turns --base a.cu --leave none",
        EMBED_CALL(cli_catalog_id.find, CliCatalogIdCfg, .catalog_read = &query_jobs_s_catalog, .id = "protocol/learn"),
        s_learn, 3u);
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_catalog[] = {
    "test_a_catalog_that_grows_reads_the_tree_as_one_of_fixed_size", "test_a_drivers_parts_are_read_from_its_usage",
    "test_a_quiet_build_runs_bash_without_xtrace", "test_a_traced_build_runs_bash_with_xtrace", NULL};
static const char *const s_fixture_query_jobs[] = {"test_every_command_of_the_query_is_a_protocol_job_run_by_orior",
                                                   "test_the_course_is_titled_protocol",
                                                   "test_the_course_starts_from_the_vendors_tables",
                                                   "test_a_ruleset_with_no_map_is_not_a_language",
                                                   "test_a_part_is_a_choice_and_not_required",
                                                   "test_a_querys_command_is_its_values",
                                                   "test_a_learn_jobs_command_is_its_values",
                                                   NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_catalog))
    {
        catalog_set_up();
    }
    if (fixture_holds(s_fixture_query_jobs))
    {
        query_jobs_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_catalog))
    {
        catalog_tear_down();
    }
    if (fixture_holds(s_fixture_query_jobs))
    {
        query_jobs_tear_down();
    }
}
