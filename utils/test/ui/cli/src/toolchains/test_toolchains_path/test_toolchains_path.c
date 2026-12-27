// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains_path.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/toolchains/toolchains_path.c
//
// A login shell gives its PATH. A search stores what it found, and the next one reads it while the PATH stays the same.
// The manifest gives each tool one id. The reader adds toolchains and groups, and removes them.
//
// A star matches a run of any characters, and versions sort as numbers. A folder goes on the PATH once, and a tool in a
// chosen folder comes first. The PATH of a step begins with the folders that the reader put ahead of it
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/toolchains/toolchains_internal.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#if defined(_WIN32)
#define TOOLCHAINS_SEPARATOR ";"
#define TOOLCHAINS_GHDL "ghdl.exe"
#else
#define TOOLCHAINS_SEPARATOR ":"
#define TOOLCHAINS_GHDL "ghdl"
#endif

static char s_out[1u << 18u];

static int s_home_set;

void setUp(void)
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

void tearDown(void)
{
}

// The login shell's PATH read, within its patience and a margin: the folders a search reads are still after it. The
// first read of the folders asks the shell, and no wait has an end to wait for before that
static void shell_path_read(void)
{
    unsigned int count = 0u;
    g_platform_guard->buf_release(toolchains_path_allocated(&count, g_checks_owner), g_checks_owner);
    const unsigned long long last_ms = clock_milliseconds() + 12000ULL;
    while (!toolchains_shell_path_read() && (clock_milliseconds() < last_ms))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
    }
}

void test_posix_a_login_shells_path_is_read(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a login shell is POSIX's");
#else
    static const char s_shell[] = "#!/bin/sh\nprintf '%s' /opt/from/profile:/usr/bin\n";
    char dir[PATH_MAX_LEN];
    char shell[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_folder("toolchains_shell", dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "shell", .joined = shell);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = shell,
                                .bytes = s_shell, .size = EMBED_SIZEOF(s_shell) - 1u));
    TEST_ASSERT_TRUE(EMBED_CALL(path_file_internal.file_runnable, PathFileCtx, .path = shell));
    TEST_ASSERT_TRUE(EMBED_CALL(toolchains_shell_internal.path_of_shell, ToolchainsShellCtx, .shell = shell,
                                .path = path, .size = EMBED_SIZEOF(path)));
    TEST_ASSERT_EQUAL_STRING("/opt/from/profile:/usr/bin", path);
#endif
}

void test_posix_a_shell_that_prints_nothing_has_no_path(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a login shell is POSIX's");
#else
    static const char s_quiet[] = "#!/bin/sh\nexit 0\n";
    char dir[PATH_MAX_LEN];
    char quiet[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_folder("toolchains_shell", dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "quiet", .joined = quiet);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = quiet,
                                .bytes = s_quiet, .size = EMBED_SIZEOF(s_quiet) - 1u));
    TEST_ASSERT_TRUE(EMBED_CALL(path_file_internal.file_runnable, PathFileCtx, .path = quiet));
    TEST_ASSERT_FALSE(EMBED_CALL(toolchains_shell_internal.path_of_shell, ToolchainsShellCtx, .shell = quiet,
                                 .path = path, .size = EMBED_SIZEOF(path)));
#endif
}

void test_the_next_search_reads_what_was_stored(void)
{
    unsigned int count = 0u;
    Found found;
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    shell_path_read();
    EMBED_CALL(toolchains_versions.check, ToolchainsVersionsCfg, .versions = 0, .seen = EMBED_NULL,
               .context_read = EMBED_NULL, .out = &out);
    char (*const path)[PATH_MAX_LEN] = toolchains_path_allocated(&count, g_checks_owner);
    const int cached = EMBED_CALL(toolchains_id_internal.found_cache, ToolchainsIdCtx, .id = "git",
                                  .path_callback = (const char (*)[PATH_MAX_LEN])path, .count = count, .found = &found);
    g_platform_guard->buf_release(path, g_checks_owner);
    TEST_ASSERT_TRUE(cached);
}

void test_the_manifest_reads_and_each_id_is_one_tool_with_a_program_and_an_https_page(void)
{
    static char s_ids[512][NAME_MAX_LEN];
    Json json;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // the program's own bytes are toolchains.json's text
    const unsigned int read =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = (const char *)bundled_toolchains_json(), .size = bundled_toolchains_json_size(),
                   .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_checks_owner);
    const unsigned int tools = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = read, .name = "tools");
    unsigned int count = 0u;
    int once = 1;
    int named = 1;
    int paged = 1;
    for (unsigned int tool = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                        .node = tools, .type = CFG_JSON_ARRAY)
                                 ? json.node[tools].first
                                 : JSON_NONE;
         (tool != JSON_NONE) && (count < 512u); tool = json.node[tool].next)
    {
        const char *const id = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                          .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = &json, .object = tool, .name = "id"),
                                          .length_pointer = EMBED_NULL);
        const char *const id_text = (id != EMBED_NULL) ? id : "";
        once = once && (id != EMBED_NULL);
        for (unsigned int at = 0u; once && (at < count); at += 1u)
        {
            once = !cellul.eq(&(CatenaFinitaCfg){.src = s_ids[at], .other = id_text, .cap = POOL_BYTES});
        }
        memor.cpy(&(MemoriaCfg){.dst = s_ids[count], .src = id_text, .bytes = CLI_UNITY_LENGTH(id_text) + 1u});
        count += 1u;
        const unsigned int programs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                 .object = tool, .name = "programs");
        named = named &&
                EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = programs,
                           .type = CFG_JSON_ARRAY) &&
                (json.node[programs].count > 0u);
        const unsigned int install = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                .object = tool, .name = "install");
        paged = paged &&
                EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = install,
                           .type = CFG_JSON_OBJECT) &&
                (json.node[install].count > 0u);
        for (unsigned int page = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                            .node = install, .type = CFG_JSON_OBJECT)
                                     ? json.node[install].first
                                     : JSON_NONE;
             page != JSON_NONE; page = json.node[page].next)
        {
            const char *const address = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                   .json_read = &json, .node = page, .length_pointer = EMBED_NULL);
            paged = paged && (address != EMBED_NULL) &&
                    cellul.starts(&(CatenaFinitaCfg){.src = address, .other = "https://", .cap = POOL_BYTES});
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    TEST_ASSERT_GREATER_THAN_UINT(0u, count);
    TEST_ASSERT_TRUE(once);
    TEST_ASSERT_TRUE(named);
    TEST_ASSERT_TRUE(paged);
}

void test_the_run_paths_folders_fill_the_processs_cell_at_their_count(void)
{
    // the folders are as many as the PATH's entries that are no empty text, each at its place in the cell
    static char s_path[1u << 17u];
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = s_path, .size = EMBED_SIZEOF(s_path));
    unsigned int expected = 0u;
    char first[PATH_MAX_LEN] = {0};
    const char *from = s_path;
    for (const char *at = s_path;; at += 1)
    {
        if ((at[0] == TOOLCHAINS_SEPARATOR[0]) || (at[0] == '\0'))
        {
            if ((at > from) && ((unsigned long long)(at - from) < PATH_MAX_LEN))
            {
                if (expected == 0u)
                {
                    memor.cpy(&(MemoriaCfg){.dst = first, .src = from, .bytes = (embed_word)(at - from)});
                }
                expected += 1u;
            }
            if (at[0] == '\0')
            {
                break;
            }
            from = at + 1;
        }
    }
    const ToolchainsFolders folders = toolchains_run_folders();
    TEST_ASSERT_EQUAL_UINT(expected, folders.count);
    TEST_ASSERT_TRUE((expected == 0u) || (folders.cell != EMBED_NULL));
    if (expected != 0u)
    {
        char read[PATH_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = folders.cell, .offset = 0u, .dst = read, .bytes = PATH_MAX_LEN});
        TEST_ASSERT_EQUAL_STRING(first, read);
    }
    // a second reading fills the same cell: the process holds one
    const ToolchainsFolders again = toolchains_run_folders();
    TEST_ASSERT_EQUAL_UINT(folders.count, again.count);
    TEST_ASSERT_TRUE(folders.cell == again.cell);
}

void test_the_systems_folders_fill_the_processs_cell(void)
{
    const ToolchainsFolders folders = toolchains_system_folders();
    TEST_ASSERT_TRUE((folders.count == 0u) || (folders.cell != EMBED_NULL));
    for (unsigned int at = 0u; at < folders.count; at += 1u)
    {
        char read[PATH_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = folders.cell, .offset = (embed_word)at * PATH_MAX_LEN, .dst = read, .bytes = PATH_MAX_LEN});
        TEST_ASSERT_TRUE(read[0] != '\0');
    }
}

void test_a_folder_is_added_at_the_paths_end(void)
{
    char out[256];
    TEST_ASSERT_TRUE(EMBED_CALL(toolchains_folder.join, ToolchainsFolderCfg,
                                .path_read = "a" TOOLCHAINS_SEPARATOR "b" TOOLCHAINS_SEPARATOR, .folder_read = "c",
                                .out_capacity = out, .size = EMBED_SIZEOF(out)));
    TEST_ASSERT_EQUAL_STRING("a" TOOLCHAINS_SEPARATOR "b" TOOLCHAINS_SEPARATOR "c", out);
}

void test_a_folder_already_on_the_path_is_not_added_twice(void)
{
    char out[256];
    TEST_ASSERT_FALSE(EMBED_CALL(toolchains_folder.join, ToolchainsFolderCfg, .path_read = "a" TOOLCHAINS_SEPARATOR "c",
                                 .folder_read = "c", .out_capacity = out, .size = EMBED_SIZEOF(out)));
}

void test_an_empty_path_contains_the_folder_added(void)
{
    char out[256];
    TEST_ASSERT_TRUE(EMBED_CALL(toolchains_folder.join, ToolchainsFolderCfg, .path_read = "", .folder_read = "c",
                                .out_capacity = out, .size = EMBED_SIZEOF(out)));
    TEST_ASSERT_EQUAL_STRING("c", out);
}

void test_windows_a_path_folder_matches_regardless_of_case_and_trailing_separator(void)
{
#if defined(_WIN32)
    char out[256];
    TEST_ASSERT_FALSE(EMBED_CALL(toolchains_folder.join, ToolchainsFolderCfg, .path_read = "C:\\Tools\\",
                                 .folder_read = "c:\\tools", .out_capacity = out, .size = EMBED_SIZEOF(out)));
#else
    TEST_IGNORE_MESSAGE("a path's case is ignored on Windows");
#endif
}

void test_the_path_a_step_runs_with_begins_with_the_folders_append_ahead_each_once(void)
{
    char ahead[2][PATH_MAX_LEN];
    cli_unity_folder("toolchains_ahead", ahead[0]);
    memor.cpy(&(MemoriaCfg){.dst = ahead[1], .src = ahead[0], .bytes = EMBED_SIZEOF(ahead[0])});
    char *const path = g_platform_guard->temporary_buf_alloc(PATH_TEXT, g_checks_owner);
    TEST_ASSERT_NOT_NULL(path);
    EMBED_CALL(toolchains_count_path.run_path_with, ToolchainsCountPathCfg,
               .ahead = (const char (*)[PATH_MAX_LEN])ahead, .count = 2u, .path = path, .size = PATH_TEXT);
    const unsigned long long length = CLI_UNITY_LENGTH(ahead[0]);
    const int first = cellul.starts(&(CatenaFinitaCfg){.src = path, .other = ahead[0], .cap = POOL_BYTES}) &&
                      (path[length] == TOOLCHAINS_SEPARATOR[0]);
    const int once =
        cellul.find(&(CatenaFinitaCfg){
            .src = path + length, .cap = POOL_BYTES, .other = ahead[0], .other_cap = POOL_BYTES}) == EMBED_NULL;
    const int goes_on = path[length + 1u] != '\0';
    g_platform_guard->buf_release(path, g_checks_owner);
    TEST_ASSERT_TRUE(first);
    TEST_ASSERT_TRUE(once);
    TEST_ASSERT_TRUE(goes_on);
}

void test_a_path_list_grows_in_its_cell_and_is_given_back_and_the_paths_folders_are_counted(void)
{
    static char s_folders[256][PATH_MAX_LEN];
    char read[PATH_MAX_LEN];
    char dir[PATH_MAX_LEN];
    char pattern[PATH_MAX_LEN];
    ToolchainsPaths paths = {EMBED_NULL, 0u, 0u};
    TEST_ASSERT_TRUE(toolchains_paths_add(&(ToolchainsPathsCfg){.paths = &paths, .path = "/first"}));
    TEST_ASSERT_TRUE(toolchains_paths_add(&(ToolchainsPathsCfg){.paths = &paths, .path = "/second"}));
    TEST_ASSERT_EQUAL_UINT(2u, paths.count);
    TEST_ASSERT_NOT_NULL(paths.cell);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = paths.cell, .offset = PATH_MAX_LEN, .dst = read, .bytes = PATH_MAX_LEN});
    TEST_ASSERT_EQUAL_STRING("/second", read);
    toolchains_paths_release(&(ToolchainsPathsCfg){.paths = &paths});
    TEST_ASSERT_NULL(paths.cell);
    TEST_ASSERT_EQUAL_UINT(0u, paths.count);
    // the versions a pattern names, each a folder, newest first
    cli_unity_folder("toolchains_versions", dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "v1.2", .joined = read);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = read));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "v1.10", .joined = read);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = read));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "v*", .joined = pattern);
    TEST_ASSERT_EQUAL_UINT(
        2u, EMBED_CALL(toolchains_count.folders_get, ToolchainsCountCfg, .pattern = pattern, .paths = &paths));
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = paths.cell, .offset = 0u, .dst = read, .bytes = PATH_MAX_LEN});
    TEST_ASSERT_TRUE(EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = read, .size = CLI_UNITY_LENGTH(read),
                                .suffix = "v1.10"));
    toolchains_paths_release(&(ToolchainsPathsCfg){.paths = &paths});
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(
        1u, EMBED_CALL(toolchains_count.path_folders, ToolchainsCountCfg, .folders = s_folders, .capacity = 256u));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(
        1u, EMBED_CALL(toolchains_count.system_path, ToolchainsCountCfg, .folders = s_folders, .capacity = 256u));
    (void)EMBED_CALL(toolchains_count.tree_tools, ToolchainsCountCfg, .folders = s_folders, .capacity = 256u);
    EMBED_CALL(toolchains_environment_table.set_environment, ToolchainsEnvironmentCfg, .environment = EMBED_NULL);
}
