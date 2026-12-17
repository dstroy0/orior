// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_tracked.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_tracked.c
//
// Its cases come from the first suite test_files.
//
// test_files.c: a paste copies or moves and writes over nothing. A file and a folder go to a tree on another machine
// a part at a time. A file and a folder that come in arrive whole, and each file reports its end. A tree in a folder
// that its repository ignores lists its files from the disk. Git tracks a file in a folder that starts after git's
// view, and not one in an ignored folder
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/files_search_hits.h"
#include "ui/cli/src/text/base64.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char *const s_init[2] = {"init", "-q"};

static char s_out[1u << 16u];

static char s_root[CLI_PATH_MAX_LEN];

static char s_error[1024];

// a file of the tree `root` written at `name`, `size` bytes of `bytes`
static void bytes_written(const char *root, const char *name, const void *bytes, unsigned long long size)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = bytes, .size = size),
                             name);
}

// the folder `name` of the tree `root` made with every folder above it, its path in `path`
static void folder_created(const char *root, const char *name, char *path)
{
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = name, .joined = path);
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

// a repository with an ignored folder, and folders made after git reads its view, at s_root
static void tracked_tree_written(void)
{
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    VerbaLinea out = {s_out, sizeof(s_out), 0ULL};
    cli_unity_folder("files_tracked", s_root);
    folder_created(s_root, "made", path);
    bytes_written(s_root, ".gitignore", "out/\n", 5ULL);
    bytes_written(s_root, "a.txt", "one", 3ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = s_root,
                                .request = s_init, .count = 2u, .out = &out, .err_msg = &err_msg));
    cli_tree_forgotten();
    (void)EMBED_CALL(cli_files_root_path.track, CliFilesRootPathCfg, .root = s_root, .path = "a.txt");
    bytes_written(s_root, "made/new.txt", "two", 3ULL);
    folder_created(s_root, "made/deeper", path);
    bytes_written(s_root, "made/deeper/more.txt", "three", 5ULL);
    folder_created(s_root, "out/deep", path);
    bytes_written(s_root, "out/deep/x.o", "four", 4ULL);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    cli_tree_forgotten();
}

void test_a_file_git_would_track_is_tracked(void)
{
    tracked_tree_written();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_path.track, CliFilesRootPathCfg, .root = s_root, .path = "a.txt"));
}

void test_a_file_in_a_folder_created_since_is_tracked(void)
{
    tracked_tree_written();
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_files_root_path.track, CliFilesRootPathCfg, .root = s_root, .path = "made/new.txt"));
}

void test_a_file_a_folder_further_down_is_tracked(void)
{
    tracked_tree_written();
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_files_root_path.track, CliFilesRootPathCfg, .root = s_root, .path = "made/deeper/more.txt"));
}

void test_a_file_under_a_folder_git_ignores_is_not_tracked(void)
{
    tracked_tree_written();
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_files_root_path.track, CliFilesRootPathCfg, .root = s_root, .path = "out/deep/x.o"));
}
