// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_toolchains_path.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/toolchains_path.c
//
// Its cases come from the first suite test_toolchains.
//
// test_toolchains.c: a login shell's PATH is read; the jobs need git, bash and python; a tree uses only the tools its
// files call for; what each search found is stored for the next, and a changed PATH searches again; the manifest reads
// and each id is one tool; the reader adds and removes toolchains and groups; a star matches any run and versions sort
// as numbers; a folder on the PATH is not added twice; a tool in a chosen folder is found there first; and the PATH a
// step runs with begins with the folders put ahead of it
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/toolchains_internal.h"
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
    char home[CLI_PATH_MAX_LEN];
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

// the login shell's PATH read, within its patience and a margin: the folders a search reads are still after it
static void shell_path_read(void)
{
    const unsigned long long last_ms = cli_clock_milliseconds() + 12000ULL;
    while (!cli_toolchains_shell_path_read() && (cli_clock_milliseconds() < last_ms))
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
    char dir[CLI_PATH_MAX_LEN];
    char shell[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder("toolchains_shell", dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "shell", .joined = shell);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = shell,
                                .bytes = s_shell, .size = sizeof(s_shell) - 1u));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_path_file_internal.file_runnable, CliPathFileCtx, .path = shell));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_shell_internal.path_of_shell, CliToolchainsShellCtx, .shell = shell,
                                .path = path, .size = sizeof(path)));
    TEST_ASSERT_EQUAL_STRING("/opt/from/profile:/usr/bin", path);
#endif
}

void test_posix_a_shell_that_prints_nothing_has_no_path(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a login shell is POSIX's");
#else
    static const char s_quiet[] = "#!/bin/sh\nexit 0\n";
    char dir[CLI_PATH_MAX_LEN];
    char quiet[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    cli_unity_folder("toolchains_shell", dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "quiet", .joined = quiet);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = quiet,
                                .bytes = s_quiet, .size = sizeof(s_quiet) - 1u));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_path_file_internal.file_runnable, CliPathFileCtx, .path = quiet));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_toolchains_shell_internal.path_of_shell, CliToolchainsShellCtx, .shell = quiet,
                                 .path = path, .size = sizeof(path)));
#endif
}

void test_the_next_search_reads_what_was_stored(void)
{
    unsigned int count = 0u;
    CliFound found;
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    shell_path_read();
    EMBED_CALL(cli_toolchains_versions.check, CliToolchainsVersionsCfg, .versions = 0, .seen = NULL,
               .context_read = NULL, .out = &out);
    char (*const path)[CLI_PATH_MAX_LEN] = cli_toolchains_path_allocated(&count, g_checks_owner);
    const int cached =
        EMBED_CALL(cli_toolchains_id_internal.found_cache, CliToolchainsIdCtx, .id = "git",
                   .path_callback = (const char (*)[CLI_PATH_MAX_LEN])path, .count = count, .found = &found);
    g_platform_guard->buf_release(path, g_checks_owner);
    TEST_ASSERT_TRUE(cached);
}

void test_the_manifest_reads_and_each_id_is_one_tool_with_a_program_and_an_https_page(void)
{
    static char s_ids[512][CLI_NAME_MAX_LEN];
    CliJson json;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the program's own bytes are toolchains.json's text
    const unsigned int read =
        EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = (const char *)g_cli_toolchains_json, .size = g_cli_toolchains_json_size, .nodes_more = 0u,
                   .text_more = 0ULL, .err_msg = &err_msg, .owner = g_checks_owner);
    const unsigned int tools = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = read, .name = "tools");
    unsigned int count = 0u;
    int once = 1;
    int named = 1;
    int paged = 1;
    for (unsigned int tool = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                        .node = tools, .type = CFG_JSON_ARRAY)
                                 ? json.node[tools].first
                                 : CLI_JSON_NONE;
         (tool != CLI_JSON_NONE) && (count < 512u); tool = json.node[tool].next)
    {
        const char *const id =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = tool, .name = "id"),
                       .length_pointer = NULL);
        const char *const id_text = (id != NULL) ? id : "";
        once = once && (id != NULL);
        for (unsigned int at = 0u; once && (at < count); at += 1u)
        {
            once = !cellul.eq(&(CatenaFinitaCfg){.src = s_ids[at], .other = id_text, .cap = CLI_POOL_BYTES});
        }
        memor.cpy(&(MemoriaCfg){.dst = s_ids[count], .src = id_text, .bytes = CLI_UNITY_LENGTH(id_text) + 1u});
        count += 1u;
        const unsigned int programs = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                 .json_read = &json, .object = tool, .name = "programs");
        named = named &&
                EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                           .node = programs, .type = CFG_JSON_ARRAY) &&
                (json.node[programs].count > 0u);
        const unsigned int install = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = &json, .object = tool, .name = "install");
        paged = paged &&
                EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json, .node = install,
                           .type = CFG_JSON_OBJECT) &&
                (json.node[install].count > 0u);
        for (unsigned int page = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                            .node = install, .type = CFG_JSON_OBJECT)
                                     ? json.node[install].first
                                     : CLI_JSON_NONE;
             page != CLI_JSON_NONE; page = json.node[page].next)
        {
            const char *const address = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                   .json_read = &json, .node = page, .length_pointer = NULL);
            paged = paged && (address != NULL) &&
                    cellul.starts(&(CatenaFinitaCfg){.src = address, .other = "https://", .cap = CLI_POOL_BYTES});
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    TEST_ASSERT_GREATER_THAN_UINT(0u, count);
    TEST_ASSERT_TRUE(once);
    TEST_ASSERT_TRUE(named);
    TEST_ASSERT_TRUE(paged);
}

void test_the_run_paths_folders_fill_the_processs_cell_at_their_count(void)
{
    // the folders are as many as the PATH's entries that are no empty text, each at its place in the cell
    static char s_path[1u << 17u];
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = s_path, .size = sizeof(s_path));
    unsigned int expected = 0u;
    char first[CLI_PATH_MAX_LEN] = {0};
    const char *from = s_path;
    for (const char *at = s_path;; at += 1)
    {
        if ((at[0] == TOOLCHAINS_SEPARATOR[0]) || (at[0] == '\0'))
        {
            if ((at > from) && ((unsigned long long)(at - from) < CLI_PATH_MAX_LEN))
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
    const CliToolchainsFolders folders = cli_toolchains_run_folders();
    TEST_ASSERT_EQUAL_UINT(expected, folders.count);
    TEST_ASSERT_TRUE((expected == 0u) || (folders.cell != NULL));
    if (expected != 0u)
    {
        char read[CLI_PATH_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = folders.cell, .offset = 0u, .dst = read, .bytes = CLI_PATH_MAX_LEN});
        TEST_ASSERT_EQUAL_STRING(first, read);
    }
    // a second reading fills the same cell: the process holds one
    const CliToolchainsFolders again = cli_toolchains_run_folders();
    TEST_ASSERT_EQUAL_UINT(folders.count, again.count);
    TEST_ASSERT_TRUE(folders.cell == again.cell);
}

void test_the_systems_folders_fill_the_processs_cell(void)
{
    const CliToolchainsFolders folders = cli_toolchains_system_folders();
    TEST_ASSERT_TRUE((folders.count == 0u) || (folders.cell != NULL));
    for (unsigned int at = 0u; at < folders.count; at += 1u)
    {
        char read[CLI_PATH_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = folders.cell, .offset = (embed_word)at * CLI_PATH_MAX_LEN, .dst = read, .bytes = CLI_PATH_MAX_LEN});
        TEST_ASSERT_TRUE(read[0] != '\0');
    }
}

void test_a_folder_is_added_at_the_paths_end(void)
{
    char out[256];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_folder.join, CliToolchainsFolderCfg,
                                .path_read = "a" TOOLCHAINS_SEPARATOR "b" TOOLCHAINS_SEPARATOR, .folder_read = "c",
                                .out_capacity = out, .size = sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("a" TOOLCHAINS_SEPARATOR "b" TOOLCHAINS_SEPARATOR "c", out);
}

void test_a_folder_already_on_the_path_is_not_added_twice(void)
{
    char out[256];
    TEST_ASSERT_FALSE(EMBED_CALL(cli_toolchains_folder.join, CliToolchainsFolderCfg,
                                 .path_read = "a" TOOLCHAINS_SEPARATOR "c", .folder_read = "c", .out_capacity = out,
                                 .size = sizeof(out)));
}

void test_an_empty_path_contains_the_folder_added(void)
{
    char out[256];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_toolchains_folder.join, CliToolchainsFolderCfg, .path_read = "", .folder_read = "c",
                                .out_capacity = out, .size = sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("c", out);
}

void test_windows_a_path_folder_matches_regardless_of_case_and_trailing_separator(void)
{
#if defined(_WIN32)
    char out[256];
    TEST_ASSERT_FALSE(EMBED_CALL(cli_toolchains_folder.join, CliToolchainsFolderCfg, .path_read = "C:\\Tools\\",
                                 .folder_read = "c:\\tools", .out_capacity = out, .size = sizeof(out)));
#else
    TEST_IGNORE_MESSAGE("a path's case is ignored on Windows");
#endif
}

void test_the_path_a_step_runs_with_begins_with_the_folders_append_ahead_each_once(void)
{
    char ahead[2][CLI_PATH_MAX_LEN];
    cli_unity_folder("toolchains_ahead", ahead[0]);
    memor.cpy(&(MemoriaCfg){.dst = ahead[1], .src = ahead[0], .bytes = sizeof(ahead[0])});
    char *const path = g_platform_guard->persistent_buf_alloc(CLI_PATH_TEXT, g_checks_owner);
    TEST_ASSERT_NOT_NULL(path);
    EMBED_CALL(cli_toolchains_count_path.run_path_with, CliToolchainsCountPathCfg,
               .ahead = (const char (*)[CLI_PATH_MAX_LEN])ahead, .count = 2u, .path = path, .size = CLI_PATH_TEXT);
    const unsigned long long length = CLI_UNITY_LENGTH(ahead[0]);
    const int first = cellul.starts(&(CatenaFinitaCfg){.src = path, .other = ahead[0], .cap = CLI_POOL_BYTES}) &&
                      (path[length] == TOOLCHAINS_SEPARATOR[0]);
    const int once =
        cellul.find(&(CatenaFinitaCfg){
            .src = path + length, .cap = CLI_POOL_BYTES, .other = ahead[0], .other_cap = CLI_POOL_BYTES}) == NULL;
    const int goes_on = path[length + 1u] != '\0';
    g_platform_guard->buf_release(path, g_checks_owner);
    TEST_ASSERT_TRUE(first);
    TEST_ASSERT_TRUE(once);
    TEST_ASSERT_TRUE(goes_on);
}

void test_a_path_list_grows_in_its_cell_and_is_given_back_and_the_paths_folders_are_counted(void)
{
    static char s_folders[256][CLI_PATH_MAX_LEN];
    char read[CLI_PATH_MAX_LEN];
    char dir[CLI_PATH_MAX_LEN];
    char pattern[CLI_PATH_MAX_LEN];
    CliToolchainsPaths paths = {NULL, 0u, 0u};
    TEST_ASSERT_TRUE(cli_toolchains_paths_add(&(CliToolchainsPathsCfg){.paths = &paths, .path = "/first"}));
    TEST_ASSERT_TRUE(cli_toolchains_paths_add(&(CliToolchainsPathsCfg){.paths = &paths, .path = "/second"}));
    TEST_ASSERT_EQUAL_UINT(2u, paths.count);
    TEST_ASSERT_NOT_NULL(paths.cell);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = paths.cell, .offset = CLI_PATH_MAX_LEN, .dst = read, .bytes = CLI_PATH_MAX_LEN});
    TEST_ASSERT_EQUAL_STRING("/second", read);
    cli_toolchains_paths_release(&(CliToolchainsPathsCfg){.paths = &paths});
    TEST_ASSERT_NULL(paths.cell);
    TEST_ASSERT_EQUAL_UINT(0u, paths.count);
    // the versions a pattern names, each a folder, newest first
    cli_unity_folder("toolchains_versions", dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "v1.2", .joined = read);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = read));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "v1.10", .joined = read);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = read));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "v*", .joined = pattern);
    TEST_ASSERT_EQUAL_UINT(
        2u, EMBED_CALL(cli_toolchains_count.folders_get, CliToolchainsCountCfg, .pattern = pattern, .paths = &paths));
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = paths.cell, .offset = 0u, .dst = read, .bytes = CLI_PATH_MAX_LEN});
    TEST_ASSERT_TRUE(EMBED_CALL(cli_text_size_suffix.ends, CliTextSizeSuffixCfg, .text = read,
                                .size = CLI_UNITY_LENGTH(read), .suffix = "v1.10"));
    cli_toolchains_paths_release(&(CliToolchainsPathsCfg){.paths = &paths});
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, EMBED_CALL(cli_toolchains_count.path_folders, CliToolchainsCountCfg,
                                                     .folders = s_folders, .capacity = 256u));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, EMBED_CALL(cli_toolchains_count.system_path, CliToolchainsCountCfg,
                                                     .folders = s_folders, .capacity = 256u));
    (void)EMBED_CALL(cli_toolchains_count.tree_tools, CliToolchainsCountCfg, .folders = s_folders, .capacity = 256u);
    EMBED_CALL(cli_toolchains_environment_table.set_environment, CliToolchainsEnvironmentCfg, .environment = NULL);
}
