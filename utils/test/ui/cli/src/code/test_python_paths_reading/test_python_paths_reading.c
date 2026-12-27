// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_python_paths_reading.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/python_paths_reading.c
//
// Its cases come from the first suite test_python_paths.
//
// test_python_paths.c: the folders a script puts on its path are read, expressions parse as Python writes them, and a
// path's parent reads in both Windows and POSIX forms
#include "ui/cli/src/code/python_paths_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_dir[PATH_MAX_LEN];

static char s_file[PATH_MAX_LEN];

// the reading that each test reads a script into
static CliPy s_py;

void setUp(void)
{
    static const char *const s_folders[6] = {"src/python/pkg",    "examples/art/measure", "examples/proofing",
                                             "tools/plugins/one", "tools/plugins/two",    "shared"};
    cli_unity_begun();
    cli_unity_folder("python_paths", s_dir);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        char folder[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = s_folders[at], .joined = folder);
        TEST_ASSERT_TRUE(
            EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = "examples/art/measure/a.py",
               .joined = s_file);
}

void tearDown(void)
{
}

void test_a_call_parses_with_its_three_arguments(void)
{
    static const char s_call[] = "os.path.join(ROOT, 'a', \"b\")";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_python_paths_size_internal.py_read_state_alloc, CliPythonPathsSizeCtx, .py = &s_py,
                                .size = EMBED_SIZEOF(s_call)));
    const unsigned int expr = EMBED_CALL(cli_python_paths_text_internal.py_parse, CliPythonPathsTextCtx, .py = &s_py,
                                         .text = s_call, .length = EMBED_SIZEOF(s_call) - 1u);
    TEST_ASSERT_NOT_EQUAL(CLI_PY_NONE, expr);
    TEST_ASSERT_EQUAL_INT(CLI_EXPR_CALL, s_py.expr[expr].type);
    TEST_ASSERT_EQUAL_UINT(3u, s_py.expr[expr].count);
    cli_py_read_state_free(&s_py);
}

void test_an_f_string_does_not_parse(void)
{
    static const char s_text[] = "f\"{ROOT}/x\"";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_python_paths_size_internal.py_read_state_alloc, CliPythonPathsSizeCtx, .py = &s_py,
                                .size = EMBED_SIZEOF(s_text)));
    TEST_ASSERT_EQUAL_UINT(CLI_PY_NONE, EMBED_CALL(cli_python_paths_text_internal.py_parse, CliPythonPathsTextCtx,
                                                   .py = &s_py, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u));
    cli_py_read_state_free(&s_py);
}

void test_a_tuple_parses_with_its_two_items(void)
{
    static const char s_text[] = "(HERE, PROOFING)";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_python_paths_size_internal.py_read_state_alloc, CliPythonPathsSizeCtx, .py = &s_py,
                                .size = EMBED_SIZEOF(s_text)));
    const unsigned int expr = EMBED_CALL(cli_python_paths_text_internal.py_parse, CliPythonPathsTextCtx, .py = &s_py,
                                         .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u);
    TEST_ASSERT_NOT_EQUAL(CLI_PY_NONE, expr);
    TEST_ASSERT_EQUAL_INT(CLI_EXPR_MANY, s_py.expr[expr].type);
    TEST_ASSERT_EQUAL_UINT(2u, s_py.expr[expr].count);
    cli_py_read_state_free(&s_py);
}
