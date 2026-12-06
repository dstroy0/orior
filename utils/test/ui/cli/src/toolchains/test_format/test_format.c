// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_format.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/format.c
//
// Its cases come from the first suite test_format.
//
// test_format.c: formatting: each formatter names a language, a width is read from each formatter's own settings, and a
// file's language is the window's. A formatter whose program passes the room of a name formats nothing
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/text/json_tree.h"
#include "ui/cli/src/toolchains/format.h"
#include "ui/cli/src/toolchains/format_internal.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the manifest that the call reads, as JSON. NULL reads orior's own
static const char *s_manifest;

static unsigned int manifest_given(const CliToolchainsJsonNodesMoreCfg *args)
{
    if (s_manifest == NULL)
    {
        return EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                          .json_out = args->json_out, .nodes_more = args->nodes_more, .text_more = args->text_more);
    }
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = args->json_out,
                      .text = s_manifest, .size = CLI_UNITY_LENGTH(s_manifest), .err_msg = &err_msg,
                      .owner = g_cli_toolchains_owner);
}

static const CliToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};

#define cli_toolchains_json_nodes_more s_test_manifest
#include "ui/cli/src/toolchains/format.c"
#undef cli_toolchains_json_nodes_more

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

void test_a_formatter_whose_program_passes_the_room_of_a_name_formats_nothing(void)
{
    static char s_long[4u * CLI_NAME_MAX_LEN];
    VerbaLinea line = {s_long, sizeof(s_long), 0ULL};
    mmgr_line_put(&line, "[{\"id\":\"fits\",\"formats\":[\"fits\"],\"format\":{\"program\":\"");
    for (unsigned int at = 0u; (at + 1u) < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'f');
    }
    mmgr_line_put(&line, "\"}},{\"id\":\"long\",\"formats\":[\"long\"],\"format\":{\"program\":\"");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'l');
    }
    mmgr_line_put(&line, "\"}}]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    s_manifest = s_long;
    char program[CLI_NAME_MAX_LEN + 1u];
    program[CLI_NAME_MAX_LEN] = 'z';
    const int fits =
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = "fits", .program = program);
    const unsigned long long fit_length = cellul.len(&(CatenaFinitaCfg){.src = program, .cap = CLI_NAME_MAX_LEN});
    const int long_one =
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = "long", .program = program);
    s_manifest = NULL;
    TEST_ASSERT_TRUE(fits);
    TEST_ASSERT_EQUAL_UINT64(CLI_NAME_MAX_LEN - 1u, fit_length);
    TEST_ASSERT_FALSE(long_one);
    TEST_ASSERT_EQUAL_CHAR('z', program[CLI_NAME_MAX_LEN]);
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
