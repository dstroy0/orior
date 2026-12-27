// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_jobs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/query_jobs.c
//
// Its cases come from the first suite test_query_jobs.
//
// test_query_jobs.c: every command of the query is a job of the protocol group, a job's command line is its values, and
// the toolchains find the C compiler where one is installed
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/develop/runner/runner.h"
#include "includes/program/command_line/catalog.h"
#include "ui/cli/src/runs/protocol.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CatalogJob s_jobs[64];

static Param s_params[512];

static CatalogStep s_steps[64];

static Arg s_args[1024];

static unsigned int s_lists[2048];

static char s_text[1u << 17u];

static Catalog s_catalog;

static Values s_values;

static char s_displayed[4][1024];

static unsigned int s_displayed_count;

static char s_root[PATH_MAX_LEN];

// a line a step shows recorded
static void line_recorded(const EachDisplayedCfg *args)
{
    if (s_displayed_count < 4u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_displayed[s_displayed_count],
                                .src = args->displayed,
                                .bytes = CLI_UNITY_LENGTH(args->displayed) + 1ULL});
        s_displayed_count += 1u;
    }
}

// the lines the job `job` shows with the values `pairs`, `count` of them, each `key=value`: how many
static unsigned int lines_displayed(unsigned int job, const char *const *pairs, unsigned int count)
{
    EMBED_CALL(catalog_key_values.values_begin, CatalogKeyValuesCfg, .values_out = &s_values);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char key[NAME_MAX_LEN];
        const char *const equals = cellul.chr(&(CatenaFinitaCfg){.src = pairs[at], .cap = POOL_BYTES, .byte = '='});
        // the `=` lies in the pair, past its start
        const unsigned long long length = (equals != EMBED_NULL) ? (unsigned long long)(equals - pairs[at]) : 0ULL;
        memor.cpy(&(MemoriaCfg){.dst = key, .src = pairs[at], .bytes = length});
        key[length] = '\0';
        EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = key,
                   .value = (equals != EMBED_NULL) ? equals + 1 : "");
    }
    s_displayed_count = 0u;
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(runner_err_msg_root.show, RunnerErrMsgRootCfg, .root = s_root, .catalog = &s_catalog, .job = job,
                     .values = &s_values, .each = line_recorded, .context = EMBED_NULL, .err_msg = &err_msg);
    return s_displayed_count;
}

// the first line the job shows with the values ends in `end`
static void assert_displayed_ends(const char *end, unsigned int job, const char *const *pairs, unsigned int count)
{
    TEST_ASSERT_GREATER_THAN_UINT(0u, lines_displayed(job, pairs, count));
    const unsigned long long size = CLI_UNITY_LENGTH(s_displayed[0]);
    const unsigned long long end_size = CLI_UNITY_LENGTH(end);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(end_size, size);
    TEST_ASSERT_EQUAL_STRING(end, s_displayed[0] + size - end_size);
}

void setUp(void)
{
    static const char *const s_coordinates[9] = {"Lstar.klq", "cu.klm",    "cu.krs",    "sass.klm", "sass.krs",
                                                 "sm_86.khw", "sm_86.kqr", "sm_86.ksc", "c.krs"};
    char table[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("query_jobs", s_root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = QUERY_TABLE, .joined = table);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = table));
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = table, .relative = s_coordinates[at], .joined = path);
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                    .bytes = "", .size = 0ULL));
    }
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 64u,
               .params = s_params, .params_max = 512u, .steps = s_steps, .steps_max = 64u, .request = s_args,
               .args_max = 1024u, .lists = s_lists, .lists_max = 2048u, .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
    EMBED_CALL(catalog_root.query_jobs, CatalogRootCfg, .root = s_root, .catalog = &s_catalog);
}

void tearDown(void)
{
}

void test_the_courses_command_leaves_every_file(void)
{
    static const char *const s_all[1] = {"leave=all"};
    assert_displayed_ends("protocol course --leave all", 0u, s_all, 1u);
}

void test_the_courses_command_starts_where_requested(void)
{
    static const char *const s_from[2] = {"from=costs", "leave=none"};
    assert_displayed_ends("protocol course --from costs --leave none", 0u, s_from, 2u);
}

void test_a_query_with_no_part_names_the_bridge_alone(void)
{
    static const char *const s_bridge[2] = {"from=cu", "to=sass"};
    assert_displayed_ends("protocol query --from cu --to sass", 3u, s_bridge, 2u);
}

void test_the_toolchains_find_the_c_compiler_or_report_error(void)
{
    const QueryPrograms programs = cli_protocol_programs();
    char path[PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int found =
        EMBED_CALL(programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = programs.context,
                   .role = QUERY_ROLE_C, .path = path, .capacity = EMBED_SIZEOF(path), .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    if (found)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
    }
    else
    {
        CLI_TEST_ASSERT_CONTAINS("Toolchains", why);
    }
}

void test_every_program_runs_with_a_path(void)
{
    const QueryPrograms programs = cli_protocol_programs();
    const char *const run_path = programs.run_path(programs.context);
    TEST_ASSERT_NOT_NULL(run_path);
    TEST_ASSERT_NOT_EQUAL('\0', run_path[0]);
}
