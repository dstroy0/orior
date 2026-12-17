// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/toolchains.c
//
// Its cases come from the first suites test_debug, test_format, test_run_file and test_toolchains.
//
// test_debug.c: the checks read a function's bytecode with its lines. The machine's list of processes gives each one
// with the line that it started with. Launch arguments read the program and the folder, and a frame counts its line
// from zero. Breakpoints carry their conditions, counts and messages, and memory comes as base64. A step sets
// debugpy's rules and lldb's patterns, and C, Rust and Python each have a debugger
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/debug/debug_internal.h"
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/debug/profile.h"
#include "ui/cli/src/runs/run_file.h"
#include "ui/cli/src/runs/runner.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/format.h"
#include "ui/cli/src/toolchains/format_internal.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "ui/cli/src/toolchains/toolchains_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether a tool of the manifest debugs `language`, or builds `type`
static int tool_has(const CliJson *json, unsigned int manifest, const char *language, const char *type)
{
    for (unsigned int tool = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                        .node = manifest, .type = CFG_JSON_ARRAY)
                                 ? json->node[manifest].first
                                 : CLI_JSON_NONE;
         tool != CLI_JSON_NONE; tool = json->node[tool].next)
    {
        if (type != NULL)
        {
            if (EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                           .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = json, .object = tool, .name = "builds"),
                           .name = type) != CLI_JSON_NONE)
            {
                return 1;
            }
            continue;
        }
        const unsigned int languages =
            EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                       .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                            .object = tool, .name = "debugger"),
                       .name = "languages");
        for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = languages, .index = at) != CLI_JSON_NONE;
             at += 1u)
        {
            const char *const one =
                EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = languages, .index = at),
                           .length_pointer = NULL);
            if ((one != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = one, .other = language, .cap = CLI_POOL_BYTES}))
            {
                return 1;
            }
        }
    }
    return 0;
}

static void debug_set_up(void)
{
    cli_unity_begun();
}

static void debug_tear_down(void)
{
}

void test_c_rust_and_python_each_have_a_debugger(void)
{
    CliJson json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    const int c_debugger = tool_has(&json, manifest, "c", NULL);
    const int rust_debugger = tool_has(&json, manifest, "rust", NULL);
    const int python_debugger = tool_has(&json, manifest, "python", NULL);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    TEST_ASSERT_TRUE(c_debugger);
    TEST_ASSERT_TRUE(rust_debugger);
    TEST_ASSERT_TRUE(python_debugger);
}

void test_c_and_rust_have_a_build_and_python_does_not(void)
{
    CliJson json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    const int c_build = tool_has(&json, manifest, NULL, "c.c");
    const int rust_build = tool_has(&json, manifest, NULL, "rust");
    const int python_build = tool_has(&json, manifest, NULL, "python");
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    TEST_ASSERT_TRUE(c_build);
    TEST_ASSERT_TRUE(rust_build);
    TEST_ASSERT_FALSE(python_build);
}

// ---- the cases of the first suite test_format ----

static char s_dir[CLI_PATH_MAX_LEN];

static char s_pkg[CLI_PATH_MAX_LEN];

static void format_set_up(void)
{
    cli_unity_begun();
    cli_unity_folder("format_width", s_dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = "pkg", .joined = s_pkg);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_pkg));
    cli_unity_file(s_dir, "pyproject.toml", "[tool.black]\nline-length = 100\n");
    cli_unity_file(s_dir, "Cargo.toml", "[package]\nname = \"x\"\nedition = \"2024\"\n");
}

static void format_tear_down(void)
{
}

void test_each_formatter_names_a_language(void)
{
    static CliJson s_json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &s_json, .nodes_more = 0u, .text_more = 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &s_json,
                                .node = manifest, .type = CFG_JSON_ARRAY));
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = &s_json, .array = manifest, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        const unsigned int tool = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = &s_json, .array = manifest, .index = at);
        const unsigned int formats = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = &s_json, .object = tool, .name = "formats");
        TEST_ASSERT_TRUE((EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &s_json,
                                     .object = tool, .name = "format") == CLI_JSON_NONE) ||
                         (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &s_json,
                                     .node = formats, .type = CFG_JSON_ARRAY) &&
                          (s_json.node[formats].count > 0u)));
    }
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&s_json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// ---- the cases of the first suite test_run_file ----

static void run_file_set_up(void)
{
    cli_unity_begun();
}

static void run_file_tear_down(void)
{
}

void test_every_run_line_of_the_manifest_closes_its_placeholders(void)
{
    static CliJson s_json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &s_json, .nodes_more = 0u, .text_more = 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &s_json,
                                .node = manifest, .type = CFG_JSON_ARRAY));
    for (unsigned int tool = s_json.node[manifest].first; tool != CLI_JSON_NONE; tool = s_json.node[tool].next)
    {
        const unsigned int runs = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                             .json_read = &s_json, .object = tool, .name = "runs");
        const unsigned int first = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                              .json_read = &s_json, .node = runs, .type = CFG_JSON_OBJECT)
                                       ? s_json.node[runs].first
                                       : CLI_JSON_NONE;
        for (unsigned int run = first; run != CLI_JSON_NONE; run = s_json.node[run].next)
        {
            const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                .json_read = &s_json, .node = run, .length_pointer = NULL);
            int open = 0;
            // the running depth of the braces, each brace reached from the one before it
            const char *at = (text != NULL) ? text : "";
            for (at += cellul.span_not(&(CatenaFinitaCfg){.src = at, .cap = CLI_POOL_BYTES, .other = "{}"});
                 *at != '\0';
                 at += 1 + cellul.span_not(&(CatenaFinitaCfg){.src = at + 1, .cap = CLI_POOL_BYTES, .other = "{}"}))
            {
                open += (*at == '{') ? 1 : -1;
            }
            TEST_ASSERT_EQUAL_INT_MESSAGE(0, open, text);
        }
    }
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&s_json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// ---- the cases of the first suite test_toolchains ----

#if defined(_WIN32)
#define TOOLCHAINS_SEPARATOR ";"
#define TOOLCHAINS_GHDL "ghdl.exe"
#else
#define TOOLCHAINS_SEPARATOR ":"
#define TOOLCHAINS_GHDL "ghdl"
#endif

static int s_home_set;

static void toolchains_set_up(void)
{
    char home[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    if (!s_home_set)
    {
        s_home_set = 1;
        cli_unity_folder("toolchains_home", home);
        (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home);
    }
}

static void toolchains_tear_down(void)
{
}

void test_the_jobs_need_git_bash_and_python(void)
{
    CliJson json;
    char needed[256];
    VerbaLinea line = {needed, sizeof(needed), 0ULL};
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    for (unsigned int tool = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                        .node = manifest, .type = CFG_JSON_ARRAY)
                                 ? json.node[manifest].first
                                 : CLI_JSON_NONE;
         tool != CLI_JSON_NONE; tool = json.node[tool].next)
    {
        if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = tool, .name = "needed"),
                       .type = CFG_JSON_TRUE))
        {
            const char *const id =
                EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                           .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &json, .object = tool, .name = "id"),
                           .length_pointer = NULL);
            mmgr_line_put(&line, (line.at > 0ULL) ? "|" : "");
            mmgr_line_put(&line, (id != NULL) ? id : "");
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    CLI_TEST_ASSERT_TEXT("git|bash|python", needed, line.at);
}

void test_a_star_matches_the_run_after_it(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_pattern_internal.matches, CliToolchainsPatternCtx, .pattern = "Python3*",
                                .name = "Python314"));
}

void test_a_star_matches_a_run_with_dots(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_pattern_internal.matches, CliToolchainsPatternCtx, .pattern = "R-*",
                                .name = "R-4.6.1"));
}

void test_the_end_after_a_star_must_match(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_toolchains_pattern_internal.matches, CliToolchainsPatternCtx, .pattern = "v*x",
                                 .name = "v13.3"));
}

void test_versions_sort_as_numbers(void)
{
    TEST_ASSERT_GREATER_THAN_INT(
        0, EMBED_CALL(cli_toolchains_a_internal.natural, CliToolchainsACtx, .a = "Python314", .b = "Python312"));
    TEST_ASSERT_GREATER_THAN_INT(
        0, EMBED_CALL(cli_toolchains_a_internal.natural, CliToolchainsACtx, .a = "Python312", .b = "Python39"));
}

void test_a_tool_in_a_chosen_folder_is_found_there_first(void)
{
    char dir[CLI_PATH_MAX_LEN];
    char file[CLI_PATH_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    char why[1024];
    char required[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_folder("toolchains_chosen", dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = TOOLCHAINS_GHDL, .joined = file);
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file, .bytes = "",
                     .size = 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_id.choose, CliToolchainsIdCfg, .id = "ghdl", .folder_read = dir,
                                .program = program, .err_msg = &err_msg));
    CliJson json;
    err_msg.at = 0ULL;
    const unsigned int tool =
        EMBED_CALL(cli_toolchains_json_manifest.tool, CliToolchainsJsonManifestCfg, .json_out = &json,
                   .manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                          .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = "ghdl", .err_msg = &err_msg);
    CliFound found;
    EMBED_CALL(cli_toolchains_json.find, CliToolchainsJsonCfg, .json = &json, .tool = tool, .path_callback = NULL,
               .count = 0u, .found = &found);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, tool);
    TEST_ASSERT_EQUAL_STRING("chosen", found.state);
    EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = file, .key = required);
    EMBED_CALL(cli_toolchains_dir_key.key_get, CliToolchainsDirKeyCfg, .dir = found.program, .key = key);
    TEST_ASSERT_TRUE(found.has_program);
    TEST_ASSERT_EQUAL_STRING(required, key);
    err_msg.at = 0ULL;
    (void)EMBED_CALL(cli_toolchains_id_err_msg.forget, CliToolchainsIdErrMsgCfg, .id = "ghdl", .err_msg = &err_msg);
}

void test_a_tools_program_is_found_in_a_folder_and_a_maps_member_is_this_systems_or_any(void)
{
    static const char s_tool[] = "{\"programs\": [\"none-here\", \"prog\"], \"map\": {\"windows\": \"w\", \"linux\": "
                                 "\"l\", \"macos\": \"m\", \"any\": \"a\"}, \"only\": {\"any\": \"fallback\"}}";
    char dir[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned int root = CLI_JSON_NONE;
    cli_unity_folder("toolchains_programs", dir);
    // a program on Windows carries an executable's extension, elsewhere its bare name
    cli_unity_file(dir, "prog", "x");
    cli_unity_file(dir, "prog.exe", "x");
    const CliJson *const json = cli_unity_parsed(s_tool, sizeof(s_tool) - 1u, &root);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_json_dir.tool_program_in, CliToolchainsJsonDirCfg, .json = json,
                                .dir = dir, .tool = root, .path = path));
    CLI_TEST_ASSERT_CONTAINS("prog", path);
    const unsigned int map = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                        .object = root, .name = "map");
    const unsigned int chosen =
        EMBED_CALL(cli_toolchains_json_map.for_system, CliToolchainsJsonMapCfg, .json = json, .map = map);
    TEST_ASSERT_NOT_EQUAL(CLI_JSON_NONE, chosen);
    // the member of this system's own key comes before the "any" member
    TEST_ASSERT_FALSE(
        cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                       .json_read = json, .node = chosen, .length_pointer = NULL),
                                     .other = "a",
                                     .cap = 4ULL}));
    const unsigned int only = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                         .object = root, .name = "only");
    const unsigned int any =
        EMBED_CALL(cli_toolchains_json_map.for_system, CliToolchainsJsonMapCfg, .json = json, .map = only);
    TEST_ASSERT_EQUAL_STRING("fallback", EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                    .json_read = json, .node = any, .length_pointer = NULL));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_toolchains_id_path.chosen_program, CliToolchainsIdPathCfg, .id = "no-such-tool", .path = path));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_debug[] = {"test_c_and_rust_have_a_build_and_python_does_not",
                                              "test_c_rust_and_python_each_have_a_debugger", NULL};
static const char *const s_fixture_format[] = {"test_each_formatter_names_a_language", NULL};
static const char *const s_fixture_run_file[] = {"test_every_run_line_of_the_manifest_closes_its_placeholders", NULL};
static const char *const s_fixture_toolchains[] = {
    "test_the_jobs_need_git_bash_and_python",
    "test_a_star_matches_the_run_after_it",
    "test_a_star_matches_a_run_with_dots",
    "test_the_end_after_a_star_must_match",
    "test_versions_sort_as_numbers",
    "test_a_tool_in_a_chosen_folder_is_found_there_first",
    "test_a_tools_program_is_found_in_a_folder_and_a_maps_member_is_this_systems_or_any",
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
    if (fixture_holds(s_fixture_debug))
    {
        debug_set_up();
    }
    if (fixture_holds(s_fixture_format))
    {
        format_set_up();
    }
    if (fixture_holds(s_fixture_run_file))
    {
        run_file_set_up();
    }
    if (fixture_holds(s_fixture_toolchains))
    {
        toolchains_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_debug))
    {
        debug_tear_down();
    }
    if (fixture_holds(s_fixture_format))
    {
        format_tear_down();
    }
    if (fixture_holds(s_fixture_run_file))
    {
        run_file_tear_down();
    }
    if (fixture_holds(s_fixture_toolchains))
    {
        toolchains_tear_down();
    }
}
