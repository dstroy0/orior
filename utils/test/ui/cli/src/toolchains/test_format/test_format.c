// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_format.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/format.c
//
// Its cases come from the first suite test_format.
//
// test_format.c: formatting: each formatter names a language, a width is read from each formatter's own settings, and a
// file's language is the window's
#include "ui/cli/src/toolchains/format.h"
#include "ui/cli/src/toolchains/format_internal.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_dir[CLI_PATH_MAX_LEN];

static char s_pkg[CLI_PATH_MAX_LEN];

// the language `path` opens in, the empty string where none does
static const char *language_of(const char *path)
{
    static char s_id[CLI_NAME_MAX_LEN];
    return EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = path, .id = s_id) ? s_id : "";
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("format_width", s_dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = "pkg", .joined = s_pkg);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_pkg));
    cli_unity_file(s_dir, "pyproject.toml", "[tool.black]\nline-length = 100\n");
    cli_unity_file(s_dir, "Cargo.toml", "[package]\nname = \"x\"\nedition = \"2024\"\n");
}

void tearDown(void)
{
}

void test_python_is_formatted_by_black(void)
{
    char program[CLI_NAME_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = "python", .program = program));
    TEST_ASSERT_EQUAL_STRING("black", program);
}

void test_c_is_formatted_by_clang_format(void)
{
    char program[CLI_NAME_MAX_LEN];
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = "c", .program = program));
    TEST_ASSERT_EQUAL_STRING("clang-format", program);
}

void test_tex_has_no_formatter(void)
{
    char program[CLI_NAME_MAX_LEN];
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = "tex", .program = program));
}

void test_a_crates_edition_is_read(void)
{
    char edition[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_pkg, .relative = "a.rs", .joined = path);
    CliFormatWorkState *const work = cli_format_work_taken();
    TEST_ASSERT_NOT_NULL(work);
    EMBED_CALL(cli_format_internal.edition_get, CliFormatCtx, .work = work, .path = path, .edition = edition);
    cli_format_work_given(work);
    TEST_ASSERT_EQUAL_STRING("2024", edition);
}

void test_a_python_file_is_python(void)
{
    TEST_ASSERT_EQUAL_STRING("python", language_of("a/b.py"));
}

void test_an_extensions_case_does_not_matter(void)
{
    TEST_ASSERT_EQUAL_STRING("c", language_of("k.CU"));
}

void test_of_two_languages_the_first_by_id_wins(void)
{
    TEST_ASSERT_EQUAL_STRING("matlab", language_of("smooth.m"));
}

void test_a_file_with_no_extension_has_no_language(void)
{
    TEST_ASSERT_EQUAL_STRING("", language_of("none"));
}
