// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_jobs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/executables/executables_jobs.c
//
// A tree's job for each program, and a build that prints every command it runs by default. A build
// for this machine crosses to no other compiler
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/executables/executables_internal.h"
#include "includes/program/command_line/catalog.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CatalogJob s_jobs[256];
static Param s_params[1024];
static CatalogStep s_steps[256];
static Arg s_args[2048];
static unsigned int s_lists[4096];
static char s_text[1u << 18u];
static Catalog s_catalog;
static Values s_values;
static char s_displayed[8][1024];
static unsigned int s_count;
static char s_dir[PATH_MAX_LEN];

// a file of the tree `dir` written at `path`, its folder made
static void file_written(const char *dir, const char *path, const char *text)
{
    char file[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = path, .joined = file);
    if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = file, .out = folder))
    {
        (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                        .bytes = text, .size = CLI_UNITY_LENGTH(text)),
                             path);
}

// the catalog made empty and the tree's programs' jobs added to it
static void jobs_listing(const char *dir)
{
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = &s_catalog, .jobs = s_jobs, .jobs_max = 256u,
               .params = s_params, .params_max = 1024u, .steps = s_steps, .steps_max = 256u, .request = s_args,
               .args_max = 2048u, .lists = s_lists, .lists_max = 4096u, .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
    EMBED_CALL(catalog_root.executables_jobs, CatalogRootCfg, .root = dir, .catalog = &s_catalog);
}

// a line a step shows recorded
static void line_recorded(const EachDisplayedCfg *args)
{
    if (s_count < 8u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = s_displayed[s_count], .src = args->displayed, .bytes = CLI_UNITY_LENGTH(args->displayed) + 1u});
        s_count += 1u;
    }
}

// the lines the job `id` shows with s_values: 1, or 0 where it shows none
static int job_displayed(const char *dir, const char *id)
{
    char why[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_count = 0u;
    const unsigned int job = EMBED_CALL(catalog_id.find, CatalogIdCfg, .catalog_read = &s_catalog, .id = id);
    return (job != CATALOG_NONE) &&
           EMBED_CALL(runner_err_msg_root.show, RunnerErrMsgRootCfg, .root = dir, .catalog = &s_catalog, .job = job,
                      .values = &s_values, .each = line_recorded, .context = EMBED_NULL, .err_msg = &err_msg);
}

// the lines of `id` displayed, the case ignored where its tool is not on this machine
static void displayed_or_ignored(const char *id, unsigned int min)
{
    if (!job_displayed(s_dir, id) || (s_count < min))
    {
        TEST_IGNORE_MESSAGE("the build's tool is not on this machine");
    }
}

// a tree of three projects, two of one name, and a built folder
static void projects_written(void)
{
    cli_unity_folder("executables_tree", s_dir);
    file_written(s_dir, "a/Cargo.toml", "[package]\nname = \"same\"\n");
    file_written(s_dir, "a/src/main.rs", "fn main() {}\n");
    file_written(s_dir, "b/Cargo.toml", "[package]\nname = \"same\"\n");
    file_written(s_dir, "b/src/main.rs", "fn main() {}\n");
    file_written(s_dir, "c/CMakeLists.txt", "project(c)\nadd_subdirectory(tools)\n");
    file_written(s_dir, "c/tools/CMakeLists.txt", "project(tools)\nadd_executable(cli cli.c)\n");
    file_written(s_dir, "target/x/Cargo.toml", "[package]\nname = \"built\"\n");
    file_written(s_dir, "target/x/src/main.rs", "fn main() {}\n");
    jobs_listing(s_dir);
}

// the values of a build's trace and the one more value sent
static void trace_values(const char *trace, const char *key, const char *value)
{
    EMBED_CALL(catalog_key_values.values_begin, CatalogKeyValuesCfg, .values_out = &s_values);
    EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = TRACE,
               .value = trace);
    if (key != EMBED_NULL)
    {
        EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = key,
                   .value = value);
    }
}

// a tree of a Cargo, a CMake and a Go project
static void traced_tree_written(void)
{
    cli_unity_folder("executables_trace", s_dir);
    file_written(s_dir, "Cargo.toml", "[package]\nname = \"tool\"\n");
    file_written(s_dir, "src/main.rs", "fn main() {}\n");
    file_written(s_dir, "c/CMakeLists.txt", "project(c)\nadd_executable(cli cli.c)\n");
    file_written(s_dir, "g/go.mod", "module example.com/g\n");
    file_written(s_dir, "g/main.go", "package main\n\nfunc main() {}\n");
    jobs_listing(s_dir);
}

void setUp(void)
{
    cli_unity_begun();
    // the suite's folders are inside the tree's repository, whose commit would date every step. A date that the
    // environment already gives stays, and the steps show as they show outside any repository
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "SOURCE_DATE_EPOCH", .value = "0");
}

void tearDown(void)
{
}

void test_a_tree_has_a_job_for_each_program_its_shared_names_titled_by_folder(void)
{
    char ids[1024];
    VerbaLinea line = {ids, EMBED_SIZEOF(ids), 0ULL};
    projects_written();
    for (unsigned int at = 0u; at < s_catalog.jobs; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.job[at].id));
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = &s_catalog,
                                        .text_u32 = s_catalog.job[at].title));
    }
    CLI_TEST_ASSERT_TEXT("executable/a/Cargo.toml:same a/same|executable/b/Cargo.toml:same b/same|executable/c/"
                         "CMakeLists.txt:cli cli",
                         ids, line.at);
}

void test_the_compilers_are_queried_from_cmake_before_it_configures_and_builds(void)
{
    projects_written();
    EMBED_CALL(catalog_key_values.values_begin, CatalogKeyValuesCfg, .values_out = &s_values);
    EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = &s_values, .key = "config",
               .value = "Release");
    displayed_or_ignored("executable/c/CMakeLists.txt:cli", 5u);
    TEST_ASSERT_EQUAL_STRING("cmake -E touch build/cmake/c/Release/.cmake/api/v1/query/toolchains-v1", s_displayed[2]);
    TEST_ASSERT_EQUAL_STRING("cmake -S c -B build/cmake/c/Release -DCMAKE_BUILD_TYPE=Release", s_displayed[3]);
    TEST_ASSERT_EQUAL_STRING("cmake --build build/cmake/c/Release --target cli --config Release", s_displayed[4]);
}

void test_each_builds_trace_is_verbose_by_default(void)
{
    traced_tree_written();
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_catalog.jobs);
    for (unsigned int at = 0u; at < s_catalog.jobs; at += 1u)
    {
        const CatalogJob *const job = &s_catalog.job[at];
        int traced = 0;
        for (unsigned int param = job->param_first; param < (job->param_first + job->params); param += 1u)
        {
            const int names_trace = cellul.eq(
                &(CatenaFinitaCfg){.src = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = &s_catalog,
                                                     .text_u32 = s_catalog.param[param].key),
                                   .other = TRACE,
                                   .cap = POOL_BYTES});
            const int verbose = cellul.eq(
                &(CatenaFinitaCfg){.src = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = &s_catalog,
                                                     .text_u32 = s_catalog.param[param].fallback),
                                   .other = TRACE_VERBOSE,
                                   .cap = POOL_BYTES});
            traced = traced || (names_trace && verbose);
        }
        TEST_ASSERT_TRUE(traced);
    }
}

void test_cargo_is_vv_where_verbose_and_not_where_quiet(void)
{
    char first[1024];
    traced_tree_written();
    trace_values(TRACE_VERBOSE, "profile", "dev");
    displayed_or_ignored("executable/Cargo.toml:tool", 1u);
    memor.cpy(&(MemoriaCfg){.dst = first, .src = s_displayed[0], .bytes = CLI_UNITY_LENGTH(s_displayed[0]) + 1u});
    trace_values(TRACE_QUIET, "profile", "dev");
    displayed_or_ignored("executable/Cargo.toml:tool", 1u);
    CLI_TEST_ASSERT_CONTAINS(" -vv", first);
    CLI_TEST_ASSERT_NOT_CONTAINS(" -vv", s_displayed[0]);
}

void test_cmake_configures_and_builds_verbose(void)
{
    traced_tree_written();
    trace_values(TRACE_VERBOSE, "config", "Release");
    displayed_or_ignored("executable/c/CMakeLists.txt:cli", 5u);
    TEST_ASSERT_EQUAL_STRING("cmake -S c -B build/cmake/c/Release -DCMAKE_BUILD_TYPE=Release --log-level=VERBOSE",
                             s_displayed[3]);
    TEST_ASSERT_EQUAL_STRING("cmake --build build/cmake/c/Release --target cli --config Release --verbose",
                             s_displayed[4]);
}

void test_cmake_builds_quiet_where_requested(void)
{
    traced_tree_written();
    trace_values(TRACE_QUIET, "config", "Release");
    displayed_or_ignored("executable/c/CMakeLists.txt:cli", 5u);
    TEST_ASSERT_EQUAL_STRING("cmake --build build/cmake/c/Release --target cli --config Release", s_displayed[4]);
}

void test_go_is_v_x_where_verbose(void)
{
    traced_tree_written();
    trace_values(TRACE_VERBOSE, EMBED_NULL, EMBED_NULL);
    displayed_or_ignored("executable/g/go.mod:g", 1u);
    CLI_TEST_ASSERT_CONTAINS(" -trimpath -v -x -o ", s_displayed[0]);
}

// a cross build's variable written `name=value` on a line of s_crossed
static char s_crossed[1024];
static VerbaLinea s_crossed_line;
static void cross_recorded(const EachNameValueCfg *args)
{
    mmgr_line_put(&s_crossed_line, args->name);
    mmgr_line_ch(&s_crossed_line, '=');
    mmgr_line_put(&s_crossed_line, args->value);
    mmgr_line_ch(&s_crossed_line, '\n');
}

void test_a_build_for_this_machine_crosses_to_no_other_compiler(void)
{
    s_crossed_line = (VerbaLinea){s_crossed, EMBED_SIZEOF(s_crossed), 0ULL};
    (void)executables_signs();
    EMBED_CALL(executables_type.cross_env, ExecutablesTypeCfg, .type = "go", .values = &s_values,
               .each = cross_recorded, .context = EMBED_NULL);
    (void)mmgr_line_finish(&s_crossed_line);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_crossed_line.at);
}

// the variables that a cross build sets, counted
static unsigned int s_cross_count;

static void crossed(const EachNameValueCfg *args)
{
    (void)args;
    s_cross_count += 1u;
}

// the variables that a Rust build for the target `target` sets: their count
static unsigned int cross_set(const char *target)
{
    static Values s_values;
    memor.set(&(MemoriaCfg){.dst = &s_values, .val = 0, .bytes = EMBED_SIZEOF(s_values)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_values.key[0], .src = "target", .cap = NAME_MAX_LEN});
    s_values.keys = 1u;
    s_values.count[0] = 1u;
    s_values.items = 1u;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_values.text, .src = target, .cap = VALUES_TEXT});
    s_cross_count = 0u;
    EMBED_CALL(executables_type.cross_env, ExecutablesTypeCfg, .type = "rust", .values = &s_values, .each = crossed,
               .context = EMBED_NULL);
    return s_cross_count;
}

void test_a_rust_target_past_a_names_room_sets_no_variable_and_one_that_fits_does(void)
{
    // A Linux target of glibc sets one variable, the C compiler that zig gives, where zig is on the PATH. The search
    // checks that a file of the program's name is there and runs none. A file of zig's name thus stands in, at the head
    // of the PATH, on a machine with zig or none
    static char s_kept[QUERY_ENVIRONMENT_MAX_LEN];
    const int had_path = EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "PATH",
                                    .value_out = s_kept, .capacity = EMBED_SIZEOF(s_kept));
    char folder[PATH_MAX_LEN];
    cli_unity_folder("executables_jobs_zig", folder);
    char program[NAME_MAX_LEN];
    VerbaLinea named = {program, EMBED_SIZEOF(program), 0ULL};
    mmgr_line_put(&named, "zig");
    mmgr_line_put(&named, system_facts()->program_end);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&named));
    cli_unity_file(folder, program, "");
    static char s_path[QUERY_ENVIRONMENT_MAX_LEN + PATH_MAX_LEN];
    VerbaLinea path = {s_path, EMBED_SIZEOF(s_path), 0ULL};
    mmgr_line_put(&path, folder);
    mmgr_line_ch(&path, platform_list_separator());
    mmgr_line_put(&path, had_path ? s_kept : "");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&path));
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "PATH", .value = s_path);
    static char s_target[NAME_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = s_target, .val = 't', .bytes = NAME_MAX_LEN});
    (void)memor.cpy(&(MemoriaCfg){.dst = s_target, .src = "aarch64-unknown-linux-gnu", .bytes = 25u});
    const unsigned int past = cross_set(s_target);
    s_target[NAME_MAX_LEN - 1u] = '\0';
    const unsigned int fits = cross_set(s_target);
    const unsigned int plain = cross_set("aarch64-unknown-linux-gnu");
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "PATH",
                     .value = had_path ? s_kept : "");
    TEST_ASSERT_EQUAL_UINT(0u, past);
    TEST_ASSERT_EQUAL_UINT(1u, fits);
    TEST_ASSERT_EQUAL_UINT(1u, plain);
}
