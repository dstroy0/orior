// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_paste.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_paste.c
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

static unsigned char s_read[(3u << 20u) + 1u];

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

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    cli_tree_forgotten();
}

void test_a_free_name_is_numbered_a_file_is_written_in_parts_and_a_save_goes_beside_the_file(void)
{
    char path[CLI_PATH_MAX_LEN];
    char full[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    cli_unity_folder("files_free", s_root);
    bytes_written(s_root, "a.txt", "x", 1ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_err_msg.free_in, CliFilesRootErrMsgCfg, .root = s_root, .into = "",
                                .name = "a.txt", .path_out = path, .err_msg = &err_msg));
    TEST_ASSERT_TRUE_MESSAGE(cellul.starts(&(CatenaFinitaCfg){.src = path, .other = "a", .cap = CLI_PATH_MAX_LEN}),
                             path);
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = path, .other = "a.txt", .cap = CLI_PATH_MAX_LEN}));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_err_msg.free_in, CliFilesRootErrMsgCfg, .root = s_root, .into = "",
                                .name = "new.txt", .path_out = path, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("new.txt", path);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_root_err_msg.free_in, CliFilesRootErrMsgCfg, .root = s_root, .into = "none",
                                 .name = "a.txt", .path_out = path, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_path.write_part, CliFilesRootPathCfg, .root = s_root, .path = "p.txt",
                                .at = 0ULL, .data = "hel", .size = 3ULL, .last = 0, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_path.write_part, CliFilesRootPathCfg, .root = s_root, .path = "p.txt",
                                .at = 3ULL, .data = "lo", .size = 2ULL, .last = 1, .err_msg = &err_msg));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "p.txt", .joined = full);
    const unsigned long long size = qry_member_file_read(full, s_read, sizeof(s_read) - 1u);
    TEST_ASSERT_EQUAL_UINT64(5ULL, size);
    TEST_ASSERT_EQUAL_MEMORY("hello", s_read, 5u);
    char adjacent[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_path_err_msg.saving_adjacent, CliFilesPathErrMsgCfg,
                                .path = "D:/trees/t/x.txt", .file = "x.txt", .adjacent = adjacent,
                                .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_STRING("D:/trees/t/.x.txt.saving", adjacent);
}
