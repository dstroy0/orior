// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_python_paths_eval.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/python_paths_eval.c
//
// Its cases come from the first suite test_python_paths.
//
// test_python_paths.c: the folders a script puts on its path are read, expressions parse as Python writes them, and a
// path's parent reads in both Windows and POSIX forms
#include "ui/cli/src/code/python_paths_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_dir[CLI_PATH_MAX_LEN];

static char s_file[CLI_PATH_MAX_LEN];

// the parent of `path` is `required`
static void assert_parent(const char *required, const char *path)
{
    char up[CLI_PATH_MAX_LEN];
    VerbaLinea line = {up, sizeof(up), 0ULL};
    EMBED_CALL(cli_python_paths_out_internal.py_parent, CliPythonPathsOutCtx, .path = path, .out = &line);
    CLI_TEST_ASSERT_TEXT(required, up, line.at);
}

void setUp(void)
{
    static const char *const s_folders[6] = {"src/python/pkg",    "examples/art/measure", "examples/proofing",
                                             "tools/plugins/one", "tools/plugins/two",    "shared"};
    cli_unity_begun();
    cli_unity_folder("python_paths", s_dir);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        char folder[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = s_folders[at], .joined = folder);
        TEST_ASSERT_TRUE(
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = "examples/art/measure/a.py",
               .joined = s_file);
}

void tearDown(void)
{
}

void test_the_parent_of_a_windows_path(void)
{
    assert_parent("D:\\a", "D:\\a\\b");
}

void test_the_parent_of_a_folder_on_a_windows_drive_is_the_drive(void)
{
    // a drive is the top of a whole path on Windows alone (cli_path_top), and elsewhere `D:` is a folder
#if defined(_WIN32)
    assert_parent("D:\\", "D:\\a");
#else
    assert_parent("D:", "D:\\a");
#endif
}

void test_the_parent_of_a_posix_path(void)
{
    assert_parent("/a", "/a/b");
}
