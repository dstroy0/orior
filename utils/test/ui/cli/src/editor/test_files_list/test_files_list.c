// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_list.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_list.c
//
// Its cases come from the first suite test_files.
//
// test_files.c: a paste copies or moves and writes over nothing. A file and a folder go to a tree on another machine
// a part at a time. A file and a folder that come in arrive whole, and each file reports its end. A tree in a folder
// that its repository ignores lists its files from the disk. Git tracks a file in a folder that starts after git's
// view, and not one in an ignored folder
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "includes/program/command_line/commands.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/files_search_hits.h"
#include "ui/cli/src/text/base64.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_error[1024];

// a file of the tree `root` written at `name`, `size` bytes of `bytes`
static void bytes_written(const char *root, const char *name, const void *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = bytes, .size = size),
                             name);
}

// the folder `name` of the tree `root` made with every folder above it, its path in `path`
static void folder_created(const char *root, const char *name, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    for (char *at = path + CLI_UNITY_LENGTH(root) + 1u; at[0] != '\0'; at += 1)
    {
        if (at[0] == '/')
        {
            at[0] = '\0';
            (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            at[0] = '/';
        }
    }
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    tree_forgotten();
}

void test_the_explorer_lists_the_tree_builds_a_rows_menu_and_reports_a_stale_mark_once(void)
{
    static char s_explorer_root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_folder("files_explorer", s_explorer_root);
    folder_created(s_explorer_root, "sub", path);
    bytes_written(s_explorer_root, "a.txt", "x", 1ULL);
    bytes_written(s_explorer_root, "sub/b.txt", "y", 1ULL);
    tree_forgotten();
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    cli_files_explorer_show(&(CliFilesExplorerCfg){.root = s_explorer_root});
    TEST_ASSERT_EQUAL_UINT(2u, cli_files_explorer_rows());
    TEST_ASSERT_TRUE(cli_files_explorer_menu(&(CliFilesExplorerCfg){.at = 0u}));
    TEST_ASSERT_TRUE(cli_files_explorer_menu(&(CliFilesExplorerCfg){.at = 9u}));
    (void)cli_files_explorer_changed();
    TEST_ASSERT_FALSE(cli_files_explorer_changed());
    cli_files_explorer_stale();
    cli_files_explorer_stale();
    TEST_ASSERT_TRUE(cli_files_explorer_changed());
    TEST_ASSERT_FALSE(cli_files_explorer_changed());
    cli_files_explorer_end();
    TEST_ASSERT_EQUAL_UINT(0u, cli_files_explorer_rows());
    TEST_ASSERT_FALSE(cli_files_explorer_menu(&(CliFilesExplorerCfg){.at = 0u}));
}
