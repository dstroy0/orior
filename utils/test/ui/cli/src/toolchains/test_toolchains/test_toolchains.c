// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/toolchains/toolchains.c
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/runner/runner.h"
#include "includes/develop/toolchains/toolchains.h"
#include "includes/develop/toolchains/toolchains_internal.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/text.h"
#if !defined(_WIN32)
#include "includes/platform/posix/posix_kernel.h"
#endif
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/debug/profile.h"
#include "ui/cli/src/runs/run_file.h"
#include "ui/cli/src/tests/test_runs.h"
#include "ui/cli/src/toolchains/format.h"
#include "ui/cli/src/toolchains/format_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether a tool of the manifest debugs `language`, or builds `type`
static int tool_has(const Json *json, unsigned int manifest, const char *language, const char *type)
{
    for (unsigned int tool = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = manifest, .type = CFG_JSON_ARRAY)
                                 ? json->node[manifest].first
                                 : JSON_NONE;
         tool != JSON_NONE; tool = json->node[tool].next)
    {
        if (type != EMBED_NULL)
        {
            if (EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                           .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = tool, .name = "builds"),
                           .name = type) != JSON_NONE)
            {
                return 1;
            }
            continue;
        }
        const unsigned int languages =
            EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                       .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = tool, .name = "debugger"),
                       .name = "languages");
        for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = languages, .index = at) != JSON_NONE;
             at += 1u)
        {
            const char *const one =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = languages, .index = at),
                           .length_pointer = EMBED_NULL);
            if ((one != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = one, .other = language, .cap = POOL_BYTES}))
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
    Json json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    const int c_debugger = tool_has(&json, manifest, "c", EMBED_NULL);
    const int rust_debugger = tool_has(&json, manifest, "rust", EMBED_NULL);
    const int python_debugger = tool_has(&json, manifest, "python", EMBED_NULL);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    TEST_ASSERT_TRUE(c_debugger);
    TEST_ASSERT_TRUE(rust_debugger);
    TEST_ASSERT_TRUE(python_debugger);
}

void test_c_and_rust_have_a_build_and_python_does_not(void)
{
    Json json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    const int c_build = tool_has(&json, manifest, EMBED_NULL, "c.c");
    const int rust_build = tool_has(&json, manifest, EMBED_NULL, "rust");
    const int python_build = tool_has(&json, manifest, EMBED_NULL, "python");
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    TEST_ASSERT_TRUE(c_build);
    TEST_ASSERT_TRUE(rust_build);
    TEST_ASSERT_FALSE(python_build);
}

// ---- the cases of the first suite test_format ----

static char s_dir[PATH_MAX_LEN];

static char s_pkg[PATH_MAX_LEN];

static void format_set_up(void)
{
    cli_unity_begun();
    cli_unity_folder("format_width", s_dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = "pkg", .joined = s_pkg);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_pkg));
    cli_unity_file(s_dir, "pyproject.toml", "[tool.black]\nline-length = 100\n");
    cli_unity_file(s_dir, "Cargo.toml", "[package]\nname = \"x\"\nedition = \"2024\"\n");
}

static void format_tear_down(void)
{
}

void test_each_formatter_names_a_language(void)
{
    static Json s_json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &s_json, .nodes_more = 0u, .text_more = 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &s_json,
                                .node = manifest, .type = CFG_JSON_ARRAY));
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &s_json,
                                          .array = manifest, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int tool = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                             .json_read = &s_json, .array = manifest, .index = at);
        const unsigned int formats = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                                .object = tool, .name = "formats");
        TEST_ASSERT_TRUE((EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                     .object = tool, .name = "format") == JSON_NONE) ||
                         (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &s_json,
                                     .node = formats, .type = CFG_JSON_ARRAY) &&
                          (s_json.node[formats].count > 0u)));
    }
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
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
    static Json s_json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &s_json, .nodes_more = 0u, .text_more = 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &s_json,
                                .node = manifest, .type = CFG_JSON_ARRAY));
    for (unsigned int tool = s_json.node[manifest].first; tool != JSON_NONE; tool = s_json.node[tool].next)
    {
        const unsigned int runs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json,
                                             .object = tool, .name = "runs");
        const unsigned int first = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &s_json,
                                              .node = runs, .type = CFG_JSON_OBJECT)
                                       ? s_json.node[runs].first
                                       : JSON_NONE;
        for (unsigned int run = first; run != JSON_NONE; run = s_json.node[run].next)
        {
            const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                .json_read = &s_json, .node = run, .length_pointer = EMBED_NULL);
            int open = 0;
            // the running depth of the braces, each brace reached from the one before it
            const char *at = (text != EMBED_NULL) ? text : "";
            for (at += cellul.span_not(&(CatenaFinitaCfg){.src = at, .cap = POOL_BYTES, .other = "{}"}); *at != '\0';
                 at += 1 + cellul.span_not(&(CatenaFinitaCfg){.src = at + 1, .cap = POOL_BYTES, .other = "{}"}))
            {
                open += (*at == '{') ? 1 : -1;
            }
            TEST_ASSERT_EQUAL_INT_MESSAGE(0, open, text);
        }
    }
    g_platform_guard->buf_release(s_json.node, mmgr_owner_of_buf(platform_pool_series(), s_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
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
    char home[PATH_MAX_LEN];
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
    Json json;
    char needed[256];
    VerbaLinea line = {needed, EMBED_SIZEOF(needed), 0ULL};
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    for (unsigned int tool = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                        .node = manifest, .type = CFG_JSON_ARRAY)
                                 ? json.node[manifest].first
                                 : JSON_NONE;
         tool != JSON_NONE; tool = json.node[tool].next)
    {
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = tool, .name = "needed"),
                       .type = CFG_JSON_TRUE))
        {
            const char *const id =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = tool, .name = "id"),
                           .length_pointer = EMBED_NULL);
            mmgr_line_put(&line, (line.at > 0ULL) ? "|" : "");
            mmgr_line_put(&line, (id != EMBED_NULL) ? id : "");
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    CLI_TEST_ASSERT_TEXT("git|bash|python", needed, line.at);
}

void test_a_star_matches_the_run_after_it(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(toolchains_pattern_internal.matches, ToolchainsPatternCtx, .pattern = "Python3*",
                                .name = "Python314"));
}

void test_a_star_matches_a_run_with_dots(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(toolchains_pattern_internal.matches, ToolchainsPatternCtx, .pattern = "R-*", .name = "R-4.6.1"));
}

void test_the_end_after_a_star_must_match(void)
{
    TEST_ASSERT_FALSE(
        EMBED_CALL(toolchains_pattern_internal.matches, ToolchainsPatternCtx, .pattern = "v*x", .name = "v13.3"));
}

void test_versions_sort_as_numbers(void)
{
    TEST_ASSERT_GREATER_THAN_INT(
        0, EMBED_CALL(toolchains_a_internal.natural, ToolchainsACtx, .a = "Python314", .b = "Python312"));
    TEST_ASSERT_GREATER_THAN_INT(
        0, EMBED_CALL(toolchains_a_internal.natural, ToolchainsACtx, .a = "Python312", .b = "Python39"));
}

void test_a_tool_in_a_chosen_folder_is_found_there_first(void)
{
    char dir[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    char program[PATH_MAX_LEN];
    char why[1024];
    char required[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder("toolchains_chosen", dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = TOOLCHAINS_GHDL, .joined = file);
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file, .bytes = "",
                     .size = 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(toolchains_id.choose, ToolchainsIdCfg, .id = "ghdl", .folder_read = dir,
                                .program = program, .err_msg = &err_msg));
    Json json;
    err_msg.at = 0ULL;
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &json,
                   .manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                          .json_out = &json, .nodes_more = 0u, .text_more = 0ULL),
                   .id = "ghdl", .err_msg = &err_msg);
    Found found;
    EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &json, .tool = tool, .path_callback = EMBED_NULL,
               .count = 0u, .found = &found);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    TEST_ASSERT_NOT_EQUAL(JSON_NONE, tool);
    TEST_ASSERT_EQUAL_STRING("chosen", found.state);
    EMBED_CALL(toolchains_dir_key.key_get, ToolchainsDirKeyCfg, .dir = file, .key = required);
    EMBED_CALL(toolchains_dir_key.key_get, ToolchainsDirKeyCfg, .dir = found.program, .key = key);
    TEST_ASSERT_TRUE(found.has_program);
    TEST_ASSERT_EQUAL_STRING(required, key);
    err_msg.at = 0ULL;
    (void)EMBED_CALL(toolchains_id_err_msg.forget, ToolchainsIdErrMsgCfg, .id = "ghdl", .err_msg = &err_msg);
}

void test_a_tools_program_is_found_in_a_folder_and_a_maps_member_is_this_systems_or_any(void)
{
    static const char s_tool[] = "{\"programs\": [\"none-here\", \"prog\"], \"map\": {\"windows\": \"w\", \"linux\": "
                                 "\"l\", \"macos\": \"m\", \"any\": \"a\"}, \"only\": {\"any\": \"fallback\"}}";
    char dir[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned int root = JSON_NONE;
    cli_unity_folder("toolchains_programs", dir);
    // a program on Windows carries an executable's extension, elsewhere its bare name
    cli_unity_file(dir, "prog", "x");
    cli_unity_file(dir, "prog.exe", "x");
    const Json *const json = cli_unity_parsed(s_tool, EMBED_SIZEOF(s_tool) - 1u, &root);
    TEST_ASSERT_TRUE(EMBED_CALL(toolchains_json_dir.tool_program_in, ToolchainsJsonDirCfg, .json = json, .dir = dir,
                                .tool = root, .path = path));
    CLI_TEST_ASSERT_CONTAINS("prog", path);
    const unsigned int map =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = root, .name = "map");
    const unsigned int chosen =
        EMBED_CALL(toolchains_json_map.for_system, ToolchainsJsonMapCfg, .json = json, .map = map);
    TEST_ASSERT_NOT_EQUAL(JSON_NONE, chosen);
    // the member of this system's own key comes before the "any" member
    TEST_ASSERT_FALSE(
        cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                       .json_read = json, .node = chosen, .length_pointer = EMBED_NULL),
                                     .other = "a",
                                     .cap = 4ULL}));
    const unsigned int only =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = root, .name = "only");
    const unsigned int any =
        EMBED_CALL(toolchains_json_map.for_system, ToolchainsJsonMapCfg, .json = json, .map = only);
    TEST_ASSERT_EQUAL_STRING("fallback", EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                    .json_read = json, .node = any, .length_pointer = EMBED_NULL));
    TEST_ASSERT_FALSE(
        EMBED_CALL(toolchains_id_path.chosen_program, ToolchainsIdPathCfg, .id = "no-such-tool", .path = path));
}

// the program `name` looked for in the folder `dir`, beside `found`: whether the lookup found it, with its path in
// `path`
static int program_beside(const char *dir, const char *found, const char *name, char *path)
{
    return EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = dir, .found = found, .names = &name,
                      .count = 1u, .path = path);
}

void test_a_program_beside_the_file_that_a_tools_link_leads_to_is_found(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a link on Windows needs the right to make one");
#else
    char version[PATH_MAX_LEN];
    char bin[PATH_MAX_LEN];
    cli_unity_folder("toolchains_version", version);
    cli_unity_folder("toolchains_bin", bin);
    cli_unity_file(version, "tool", "x");
    cli_unity_file(version, "beside", "x");
    cli_unity_file(bin, "own", "x");
    char target[PATH_MAX_LEN];
    char link[PATH_MAX_LEN];
    char own[PATH_MAX_LEN];
    // the link leads to its file by a path from its own folder, as a package of a system writes it
    VerbaLinea to = {target, EMBED_SIZEOF(target), 0ULL};
    mmgr_line_put(&to, "../toolchains_version/tool");
    (void)mmgr_line_finish(&to);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = bin, .relative = "tool", .joined = link);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = bin, .relative = "own", .joined = own);
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink(target, link));
    char path[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(program_beside(bin, link, "beside", path));
    CLI_TEST_ASSERT_CONTAINS("toolchains_version/beside", path);
    // the folder of the link comes first
    TEST_ASSERT_TRUE(program_beside(bin, link, "own", path));
    TEST_ASSERT_EQUAL_STRING(own, path);
    TEST_ASSERT_FALSE_MESSAGE(program_beside(bin, link, "no-such-program", path), "a program in neither folder");
    TEST_ASSERT_FALSE_MESSAGE(program_beside(bin, EMBED_NULL, "beside", path), "no program found to follow");
    TEST_ASSERT_FALSE_MESSAGE(program_beside(bin, own, "beside", path), "a program found that is no link");
#endif
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_debug[] = {"test_c_and_rust_have_a_build_and_python_does_not",
                                              "test_c_rust_and_python_each_have_a_debugger", EMBED_NULL};
static const char *const s_fixture_format[] = {"test_each_formatter_names_a_language", EMBED_NULL};
static const char *const s_fixture_run_file[] = {"test_every_run_line_of_the_manifest_closes_its_placeholders",
                                                 EMBED_NULL};
static const char *const s_fixture_toolchains[] = {
    "test_the_jobs_need_git_bash_and_python",
    "test_a_star_matches_the_run_after_it",
    "test_a_star_matches_a_run_with_dots",
    "test_the_end_after_a_star_must_match",
    "test_versions_sort_as_numbers",
    "test_a_tool_in_a_chosen_folder_is_found_there_first",
    "test_a_tools_program_is_found_in_a_folder_and_a_maps_member_is_this_systems_or_any",
    "test_a_program_beside_the_file_that_a_tools_link_leads_to_is_found",
    EMBED_NULL};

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
