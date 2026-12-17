// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_scan.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_scan.c
//
// CMake's executables past imports, aliases and comments, and Meson's written out, each with its
// project
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/catalog.h"
#include "ui/cli/src/programs/executables_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_cmake_lists[] =
    "project(demo C)\n# add_executable(commented main.c)\nadd_executable(${PROJECT_NAME} "
    "main.c)\nADD_EXECUTABLE ( \"tool\"\n  tool.c)\nadd_executable(other "
    "IMPORTED)\nadd_executable(short ALIAS tool)\nadd_executable(${NAME} "
    "x.c)\nadd_library(lib STATIC a.c)\n";

static const char s_meson_build[] = "project('me', 'c')\n# executable('commented', 'x.c')\nhello = executable('hello', "
                                    "'main.c',\n  install : true)\nexecutable(name_var, 'y.c')\nshared_library('lib', "
                                    "'a.c')\n";

static CliNames s_names;

// the names s_names contains, joined by `|`, each `name=value` where `values`, asserted against `required`
static void assert_names(int values, const char *required)
{
    char out[1024];
    VerbaLinea line = {out, sizeof(out), 0ULL};
    for (unsigned int at = 0u; at < s_names.count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, s_names.name[at]);
        if (values)
        {
            mmgr_line_ch(&line, '=');
            mmgr_line_put(&line, s_names.value[at]);
        }
    }
    CLI_TEST_ASSERT_TEXT(required, out, line.at);
}

void setUp(void)
{
    cli_unity_begun();
    s_names.count = 0u;
}

void tearDown(void)
{
}

void test_cmakes_project_is_read(void)
{
    char project[CLI_NAME_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_executables_text_out_internal.cmake_project, CliExecutablesTextOutCtx,
                                .text = s_cmake_lists, .out = project));
    TEST_ASSERT_EQUAL_STRING("demo", project);
}

void test_cmakes_executables_skip_imports_aliases_and_comments(void)
{
    EMBED_CALL(cli_executables_names_text_internal.cmake_targets, CliExecutablesNamesTextCtx, .text = s_cmake_lists,
               .project = "demo", .names = &s_names);
    assert_names(0, "demo|tool");
}

void test_mesons_project_is_read(void)
{
    char project[CLI_NAME_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_executables_text_out_internal.meson_project, CliExecutablesTextOutCtx,
                                .text = s_meson_build, .out = project));
    TEST_ASSERT_EQUAL_STRING("me", project);
}

void test_mesons_executables_are_those_written_out(void)
{
    EMBED_CALL(cli_executables_names_internal.meson_targets, CliExecutablesNamesCtx, .text = s_meson_build,
               .names = &s_names);
    assert_names(0, "hello");
}

// `name` with the value `value` put after the names in s_names
static void appended(const char *name, const char *value)
{
    EMBED_CALL(cli_executables_name_names_internal.names_append, CliExecutablesNameNamesCtx, .names = &s_names,
               .name = name, .length = CLI_UNITY_LENGTH(name), .value = value);
}

void test_a_name_whose_entry_passes_a_paths_room_goes_unlisted_and_one_that_fits_is_listed(void)
{
    static char s_entry[CLI_PATH_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = &s_names, .val = 0, .bytes = sizeof(s_names)});
    memor.set(&(MemoriaCfg){.dst = s_entry, .val = 'e', .bytes = CLI_PATH_MAX_LEN});
    appended("long", s_entry);
    TEST_ASSERT_EQUAL_UINT(0u, s_names.count);
    s_entry[CLI_PATH_MAX_LEN - 1u] = '\0';
    appended("fits", s_entry);
    appended("bare", NULL);
    TEST_ASSERT_EQUAL_UINT(2u, s_names.count);
    TEST_ASSERT_EQUAL_STRING("fits", s_names.name[0]);
    TEST_ASSERT_EQUAL_STRING(s_entry, s_names.value[0]);
    TEST_ASSERT_EQUAL_STRING("bare", s_names.name[1]);
    TEST_ASSERT_EQUAL_STRING("", s_names.value[1]);
}
