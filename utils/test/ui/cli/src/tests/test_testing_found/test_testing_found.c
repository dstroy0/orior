// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_testing_found.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/testing_found.c
//
// Its cases come from the first suite test_testing.
//
// test_testing.c: tests are found as pytest and unittest find them, a tree's configuration sets pytest's rules, and a
// tree is searched for its tests
#include "includes/text/text.h"
#include "ui/cli/src/tests/testing.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_text[] =
    "import unittest\n\n\ndef test_one():\n    def test_inner():\n        pass\n\n\ndef helper():\n    pass\n\n\n"
    "class TestThing:\n    def test_two(self):\n        pass\n\n    def other(self):\n        pass\n\n\n"
    "class TestBuilt:\n    def __init__(self):\n        pass\n\n    def test_skipped(self):\n        pass\n\n\n"
    "class Checks(unittest.TestCase):\n    def test_three(self):\n        pass\n\n    def setUp(self):\n"
    "        pass\n";

static CliTestRules s_rules;

static char s_ids[4096];

static VerbaLinea s_found = {s_ids, EMBED_SIZEOF(s_ids), 0ULL};

static unsigned int s_count;

static unsigned int s_second_line;

// a found test appended to the others, `|` between them
static void found_recorded(const CliTestEachCfg *args)
{
    mmgr_line_put(&s_found, (s_found.at > 0ULL) ? "|" : "");
    mmgr_line_put(&s_found, args->test->id);
    s_second_line = (s_count == 1u) ? args->test->line : s_second_line;
    s_count += 1u;
}

// the found tests cleared
static void found_cleared(void)
{
    s_found.at = 0ULL;
    s_count = 0u;
}

// the file `name` of the folder written with `text`, its folder made
static void tree_file(const char *dir, const char *name, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = name, .joined = path);
    char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = path, .length_value = CLI_UNITY_LENGTH(path), .byte = '/');
    if (slash != EMBED_NULL)
    {
        slash[0] = '\0';
        TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path));
        slash[0] = '/';
    }
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = text, .size = CLI_UNITY_LENGTH(text)));
}

// a tree of a test, a test beside the code and a test in an environment, in the folder `dir`
static void tree_written(char *dir)
{
    cli_unity_folder("testing", dir);
    tree_file(dir, "tests/test_a.py", "def test_a():\n    pass\n");
    tree_file(dir, "pkg/b_test.py", "def test_b():\n    pass\n");
    tree_file(dir, "pkg/main.py", "def test_not():\n    pass\n");
    tree_file(dir, ".venv/lib/test_x.py", "def test_x():\n    pass\n");
}

void setUp(void)
{
    cli_unity_begun();
    found_cleared();
    EMBED_CALL(cli_testing_rules.test_rules_own, CliTestingRulesCfg, .rules = &s_rules);
}

void tearDown(void)
{
}

void test_tests_are_found_as_pytest_and_unittest_find_them(void)
{
    EMBED_CALL(cli_testing_rules_text.tests_in, CliTestingRulesTextCfg, .file = "tests/test_a.py", .text = s_text,
               .size = EMBED_SIZEOF(s_text) - 1u, .rules_read = &s_rules, .each = found_recorded,
               .context = EMBED_NULL);
    CLI_TEST_ASSERT_TEXT(
        "tests/test_a.py::test_one|tests/test_a.py::TestThing::test_two|tests/test_a.py::Checks::test_three", s_ids,
        s_found.at);
}

void test_a_found_test_reports_the_line_of_its_name(void)
{
    EMBED_CALL(cli_testing_rules_text.tests_in, CliTestingRulesTextCfg, .file = "tests/test_a.py", .text = s_text,
               .size = EMBED_SIZEOF(s_text) - 1u, .rules_read = &s_rules, .each = found_recorded,
               .context = EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(13u, s_second_line);
}

void test_a_trees_tests_are_found_and_its_environment_is_skipped(void)
{
    char dir[PATH_MAX_LEN];
    tree_written(dir);
    EMBED_CALL(cli_testing_root.tests_find, CliTestingRootCfg, .root = dir, .each = found_recorded,
               .context = EMBED_NULL);
    CLI_TEST_ASSERT_TEXT("pkg/b_test.py::test_b|tests/test_a.py::test_a", s_ids, s_found.at);
}

void test_only_the_folders_a_trees_rules_name_are_searched(void)
{
    char dir[PATH_MAX_LEN];
    tree_written(dir);
    tree_file(dir, "pytest.ini", "[pytest]\ntestpaths = tests\n");
    EMBED_CALL(cli_testing_root.tests_find, CliTestingRootCfg, .root = dir, .each = found_recorded,
               .context = EMBED_NULL);
    CLI_TEST_ASSERT_TEXT("tests/test_a.py::test_a", s_ids, s_found.at);
}
