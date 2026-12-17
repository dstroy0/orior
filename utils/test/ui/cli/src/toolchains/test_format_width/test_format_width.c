// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_format_width.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/format_width.c
//
// Its cases come from the first suite test_format.
//
// test_format.c: formatting: each formatter names a language, a width is read from each formatter's own settings, and a
// file's language is the window's
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/format.h"
#include "ui/cli/src/toolchains/format_internal.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The tool of a language, as the case's JSON gives it where the case gives one. Else it is the manifest's own
static const char *s_tool;

static unsigned int tool_given(const CliFormatLanguageCtx *args)
{
    if (s_tool == NULL)
    {
        return cli_format_language_internal.tool(args);
    }
    return EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                      .json = &args->work->json, .text = s_tool, .size = CLI_UNITY_LENGTH(s_tool), .nodes_more = 0u,
                      .text_more = 0ULL, .err_msg = args->err_msg, .owner = g_cli_toolchains_owner);
}

static const CliFormatLanguageNsTable s_test_tool = {.tool = tool_given};

// the source compiled here, with the case's tool
#define cli_format_language_internal s_test_tool
#include "ui/cli/src/toolchains/format_width.c"
#undef cli_format_language_internal

static char s_dir[CLI_PATH_MAX_LEN];

static char s_pkg[CLI_PATH_MAX_LEN];

// the number `key` of `text`, within `table` where it is not NULL, -1 where it has none
static long long number_in(const char *text, const char *table, const char *key)
{
    unsigned int number = 0u;
    return EMBED_CALL(cli_format_text_internal.number_in, CliFormatTextCtx, .text = text, .table = table, .key = key,
                      .number = &number)
               ? (long long)number
               : -1LL;
}

// the width the formatter of `language` limits the file `name` of the package to, -1 where it gives none
static long long width_of(const char *name, const char *language)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_pkg, .relative = name, .joined = path);
    unsigned int width = 0u;
    return EMBED_CALL(cli_format_path_language.width, CliFormatPathLanguageCfg, .path = path, .language = language,
                      .width = &width)
               ? (long long)width
               : -1LL;
}

void setUp(void)
{
    cli_unity_begun();
    s_tool = NULL;
    cli_unity_folder("format_width", s_dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = "pkg", .joined = s_pkg);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = s_pkg));
    cli_unity_file(s_dir, "pyproject.toml", "[tool.black]\nline-length = 100\n");
    cli_unity_file(s_dir, "Cargo.toml", "[package]\nname = \"x\"\nedition = \"2024\"\n");
}

void tearDown(void)
{
}

void test_blacks_width_is_read_within_its_table(void)
{
    TEST_ASSERT_EQUAL_INT64(120LL, number_in("[project]\nname = \"x\"\n[tool.black]\nline-length = 120 # wide\n",
                                             "tool.black", "line-length"));
}

void test_a_width_in_another_table_is_not_read(void)
{
    TEST_ASSERT_EQUAL_INT64(-1LL, number_in("[tool.ruff]\nline-length = 99\n", "tool.black", "line-length"));
}

void test_rustfmts_width_is_read_before_any_table(void)
{
    TEST_ASSERT_EQUAL_INT64(110LL, number_in("max_width = 110\n[other]\nmax_width = 3\n", NULL, "max_width"));
}

void test_clang_formats_width_is_read_from_its_yaml(void)
{
    TEST_ASSERT_EQUAL_INT64(140LL, number_in("BasedOnStyle: LLVM\nColumnLimit: 140\n", NULL, "ColumnLimit"));
}

void test_prettiers_width_is_read_from_its_json(void)
{
    TEST_ASSERT_EQUAL_INT64(100LL, number_in("{ \"semi\": false, \"printWidth\": 100 }", NULL, "printWidth"));
}

void test_a_width_is_read_from_the_nearest_folder_above(void)
{
    TEST_ASSERT_EQUAL_INT64(100LL, width_of("a.py", "python"));
}

void test_a_language_with_no_formatter_has_no_width(void)
{
    TEST_ASSERT_EQUAL_INT64(-1LL, width_of("a.tex", "tex"));
}

void test_markdown_prose_has_no_width_unless_it_wraps(void)
{
    cli_unity_file(s_dir, ".prettierrc", "{ \"printWidth\": 100 }");
    TEST_ASSERT_EQUAL_INT64(-1LL, width_of("a.md", "markdown"));
}

void test_prettiers_width_is_the_margin_of_a_script(void)
{
    char by[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned int width = 0u;
    cli_unity_file(s_dir, ".prettierrc", "{ \"printWidth\": 100 }");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_pkg, .relative = "a.js", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_format_path_language.margin, CliFormatPathLanguageCfg, .path = path,
                                .language = "javascript", .width = &width, .by = by));
    TEST_ASSERT_EQUAL_UINT(100u, width);
}

void test_markdown_prose_allocs_the_width_where_it_wraps(void)
{
    cli_unity_file(s_dir, ".prettierrc", "{ \"printWidth\": 100, \"proseWrap\": \"always\" }");
    TEST_ASSERT_EQUAL_INT64(100LL, width_of("a.md", "markdown"));
}

void test_a_formatters_name_past_its_room_shows_cut_to_it(void)
{
    static char s_json[CLI_NAME_MAX_LEN * 2u];
    VerbaLinea json = {s_json, sizeof(s_json), 0ULL};
    mmgr_line_put(&json, "{\"name\":\"");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN + 10u; at += 1u)
    {
        mmgr_line_ch(&json, 'P');
    }
    mmgr_line_put(&json, "\",\"format\":{\"program\":\"prettier\"}}");
    (void)mmgr_line_finish(&json);
    s_tool = s_json;
    char by[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned int width = 0u;
    cli_unity_file(s_dir, ".prettierrc", "{ \"printWidth\": 90 }");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_pkg, .relative = "a.js", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_format_path_language.margin, CliFormatPathLanguageCfg, .path = path,
                                .language = "javascript", .width = &width, .by = by));
    TEST_ASSERT_EQUAL_UINT(90u, width);
    TEST_ASSERT_EQUAL_UINT64(CLI_NAME_MAX_LEN - 1u, cellul.len(&(CatenaFinitaCfg){.src = by, .cap = CLI_NAME_MAX_LEN}));
    TEST_ASSERT_EQUAL_CHAR('P', by[0]);
}
