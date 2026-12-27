// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_write.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_write.c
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

static char s_root[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    tree_forgotten();
}

void test_a_file_written_where_a_folder_exists_is_refused_with_the_systems_reason(void)
{
    char folder[PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder("files_refused", s_root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "taken", .joined = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_files_root_err_msg_text.write, FilesRootErrMsgTextCfg, .root = s_root,
                                 .file = "taken", .text = "x", .length = 1ULL, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("(OS error ", why);
}
