// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_format.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/toolchains/format.c
//
// Its cases come from the first suite test_format.
//
// test_format.c: formatting: each formatter names a language, a width is read from each formatter's own settings, and a
// file's language is the window's. A formatter whose program passes the room of a name formats nothing
//
// The source compiles here too, under stand-ins. A case gives its own plugins and its own manifest, and names the
// folder where the search finds a tool. Its formatters are shell scripts that run within its own patience. The
// pool's guard refuses the temporary cell that a case names, and a run's result can get no cell of the pool
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/plugins/plugins.h"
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

// the temporary cell at count `s_refused` that the pool refuses, none where 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

// the case's own plugins, where it gives them, in place of orior's
static const CliPlugin *s_plugins;
static unsigned int s_plugin_count;

static void plugins_given(const CliPluginsEachCfg *args)
{
    if (s_plugins == NULL)
    {
        cli_plugins_each_table.each(args);
        return;
    }
    for (unsigned int at = 0u; at < s_plugin_count; at += 1u)
    {
        EMBED_CALL(args->each, CliEachPluginCfg, .context = args->context, .plugin = &s_plugins[at]);
    }
}

static const CliPluginsEachNs s_test_plugins = {.each = plugins_given};

// the folder that the search for a tool finds it in, the empty string for none
static char s_found[CLI_PATH_MAX_LEN];

static void find_given(const CliToolchainsJsonCfg *args)
{
    memor.set(&(MemoriaCfg){.dst = args->found, .val = 0, .bytes = sizeof(*args->found)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->found->folder, .src = s_found, .cap = CLI_PATH_MAX_LEN});
}

static const CliToolchainsJsonNs s_test_find = {.find = find_given};

// A run within the case's own patience in milliseconds, its formatter's 30 seconds where 0
static unsigned long long s_patience;
// where 1, the run's result gets no cell of the pool
static int s_pool_full;

static int run_within_given(const CliWordsCtx *args)
{
    CliWordsCtx within = *args;
    within.milliseconds_u64 = (s_patience != 0ULL) ? s_patience : args->milliseconds_u64;
    return cli_words_internal.run_result_within(&within);
}

// a run's result, the one the run refuses where the pool is full
static CliRunResult *run_result_alloc_given(void)
{
    if (!s_pool_full)
    {
        return cli_run_result_alloc();
    }
    cli_unity_pool_filled(g_checks_owner);
    CliRunResult *const refused = cli_run_result_alloc();
    cli_unity_pool_emptied();
    return refused;
}

static void run_result_free_given(const CliWordsCtx *args)
{
    cli_words_internal.run_result_free(args);
}

static const CliWordsNs s_test_words = {.run_result_free = run_result_free_given,
                                        .run_result_within = run_within_given};

#define cli_toolchains_json_nodes_more s_test_manifest
#define g_platform_guard s_test_guard
#define cli_plugins_each_table s_test_plugins
#define cli_toolchains_json s_test_find
#define cli_words_internal s_test_words
#define cli_run_result_alloc run_result_alloc_given
#include "ui/cli/src/toolchains/format.c"
#undef cli_toolchains_json_nodes_more
#undef g_platform_guard
#undef cli_plugins_each_table
#undef cli_toolchains_json
#undef cli_words_internal
#undef cli_run_result_alloc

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
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_plugins = NULL;
    s_plugin_count = 0u;
    s_found[0] = '\0';
    s_patience = 0ULL;
    s_manifest = NULL;
    s_pool_full = 0;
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
    TEST_ASSERT_EQUAL_STRING("", language_of("a/.hidden"));
}

// ---- the case's own plugins ----

// the plugin tree of `text` into `json`, its root into `root`
static void plugin_tree(const char *text, CliJson *json, unsigned int *root)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    *root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = json,
                       .text = text, .size = CLI_UNITY_LENGTH(text), .err_msg = &err_msg, .owner = g_checks_owner);
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_JSON_NONE, *root);
}

void test_a_users_plugin_takes_an_extension_from_the_plugin_before_it(void)
{
    CliJson first;
    CliJson mine;
    CliJson late;
    CliPlugin plugins[4] = {{"first", "orior", "", "", 0ULL, &first, 0u},
                            {"bare", "orior", "", "", 0ULL, NULL, 0u},
                            {"mine", "user", "", "", 0ULL, &mine, 0u},
                            {"late", "orior", "", "", 0ULL, &late, 0u}};
    // a number among the extensions names none
    plugin_tree("{\"extensions\":[5,\"abc\",\"xy\"]}", &first, &plugins[0].root);
    plugin_tree("{\"extensions\":[\"XY\"]}", &mine, &plugins[2].root);
    plugin_tree("{\"extensions\":[\"xy\"]}", &late, &plugins[3].root);
    s_plugins = plugins;
    s_plugin_count = 4u;
    const char *const xy = language_of("a.xy");
    TEST_ASSERT_EQUAL_STRING("mine", xy);
    TEST_ASSERT_EQUAL_STRING("first", language_of("a.ABC"));
    // an extension of the same length but other bytes, and one of another length
    TEST_ASSERT_EQUAL_STRING("", language_of("a.abd"));
    TEST_ASSERT_EQUAL_STRING("", language_of("a.abcd"));
    s_plugins = NULL;
    g_platform_guard->buf_release(first.node, g_checks_owner);
    g_platform_guard->buf_release(mine.node, g_checks_owner);
    g_platform_guard->buf_release(late.node, g_checks_owner);
}

// ---- formatting by the case's own manifest ----

static const char s_formats[] = "[{\"name\":\"Fmt\",\"formats\":[7,\"fmt\"],\"format\":{\"program\":\"fmt\","
                                "\"args\":[\"-q\",9,\"{file}\",\"--ed={edition}\",\"{x}\"]}},"
                                "{\"formats\":[\"noname\"],\"format\":{\"args\":[]}},"
                                "{\"name\":\"Other\",\"formats\":[\"other\"]},"
                                "{\"name\":\"Second\",\"formats\":[\"second\"],\"format\":{\"program\":\"second\"}}]";

// the formatter `fmt` in s_bin, reading `script`, runnable where `runnable`
static char s_bin[CLI_PATH_MAX_LEN];

static void formatter_written(const char *script, int runnable)
{
    char path[CLI_PATH_MAX_LEN];
    char file[CLI_NAME_MAX_LEN];
    VerbaLinea line = {file, sizeof(file), 0ULL};
    mmgr_line_put(&line, "fmt");
    mmgr_line_put(&line, g_cli_system_facts.program_end);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    cli_unity_folder("format_bin", s_bin);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_bin, .relative = file, .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = script, .size = CLI_UNITY_LENGTH(script)));
    if (runnable)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(cli_path_file_internal.file_runnable, CliPathFileCtx, .path = path));
    }
}

// the text of `language` at `path` formatted, raw where `raw`: 1 where it was, its output in s_text, its why in s_why
static char s_text[4096];
static char s_why[4096];

static int formatted(const char *path, const char *language, int raw)
{
    VerbaLinea out = {s_text, sizeof(s_text), 0ULL};
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    const int done = EMBED_CALL(cli_format_path.format, CliFormatPathCfg, .path = path, .out = &out,
                                .language = language, .text = "in\n", .length = 3ULL, .err_msg = &err_msg, .raw = raw);
    (void)mmgr_line_finish(&out);
    (void)mmgr_line_finish(&err_msg);
    return done;
}

void test_a_language_with_no_formatter_names_the_formatters_there_are(void)
{
    s_manifest = s_formats;
    char program[CLI_NAME_MAX_LEN];
    // a tool with no program names none
    const int no_program =
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = "noname", .program = program);
    const int none = formatted("a.tex", "tex", 0);
    TEST_ASSERT_FALSE(no_program);
    TEST_ASSERT_FALSE(none);
    CLI_TEST_ASSERT_CONTAINS("Fmt, Second", s_why);
}

void test_a_formatter_that_is_not_found_names_its_tool_or_its_program(void)
{
    s_manifest = s_formats;
    TEST_ASSERT_FALSE(formatted("a.f", "fmt", 0));
    CLI_TEST_ASSERT_CONTAINS("Fmt", s_why);
    // a folder found with no program in it, and a tool with no name or program
    cli_unity_folder("format_empty", s_found);
    TEST_ASSERT_FALSE(formatted("a.f", "noname", 0));
}

void test_a_formatter_formats_its_words_filled_in_and_its_text(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the formatter here is a POSIX shell script");
#else
    s_manifest = s_formats;
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_pkg, .relative = "a.rs", .joined = path);
    // the words, `{file}` and `{edition}` filled in, an unknown brace kept, and a number left out
    formatter_written("#!/bin/sh\nprintf '%s|' \"$@\"\n", 1);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_found, .src = s_bin, .cap = CLI_PATH_MAX_LEN});
    TEST_ASSERT_TRUE_MESSAGE(formatted(path, "fmt", 1), s_why);
    char words[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea line = {words, sizeof(words), 0ULL};
    mmgr_line_put(&line, "-q|");
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, "|--ed=2024|{x}|");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(words, s_text);
    // the text through, raw and quoted, in a path with no folder
    formatter_written("#!/bin/sh\ncat\n", 1);
    TEST_ASSERT_TRUE_MESSAGE(formatted("a.rs", "fmt", 1), s_why);
    TEST_ASSERT_EQUAL_STRING("in\n", s_text);
    TEST_ASSERT_TRUE_MESSAGE(formatted(path, "fmt", 0), s_why);
    TEST_ASSERT_EQUAL_STRING("\"in\\n\"", s_text);
#endif
}

void test_a_formatter_that_fails_writes_no_text_or_runs_too_long_formats_nothing(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the formatter here is a POSIX shell script");
#else
    s_manifest = s_formats;
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_pkg, .relative = "a.rs", .joined = path);
    formatter_written("#!/bin/sh\necho bad >&2\nexit 3\n", 1);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_found, .src = s_bin, .cap = CLI_PATH_MAX_LEN});
    TEST_ASSERT_FALSE(formatted(path, "fmt", 0));
    CLI_TEST_ASSERT_CONTAINS("bad", s_why);
    formatter_written("#!/bin/sh\nprintf '\\377'\n", 1);
    TEST_ASSERT_FALSE(formatted(path, "fmt", 0));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_why[0]);
    formatter_written("#!/bin/sh\nsleep 5\n", 1);
    s_patience = 100ULL;
    TEST_ASSERT_FALSE(formatted(path, "fmt", 0));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_why[0]);
    // a formatter that cannot run fails
    s_patience = 0ULL;
    formatter_written("not a program\n", 0);
    TEST_ASSERT_FALSE(formatted(path, "fmt", 0));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_why[0]);
    // a run with no cell left to it does not start
    s_pool_full = 1;
    TEST_ASSERT_FALSE(formatted(path, "fmt", 0));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_why[0]);
#endif
}

void test_words_past_their_room_or_their_count_are_left_out(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the formatter here is a POSIX shell script");
#else
    // one word past the room of the words' text, and more words than a run takes
    static char s_many[(1u << 17u) + (8u * CLI_WORDS_MAX)];
    VerbaLinea line = {s_many, sizeof(s_many), 0ULL};
    mmgr_line_put(&line, "[{\"name\":\"Fmt\",\"formats\":[\"fmt\"],\"format\":{\"program\":\"fmt\",\"args\":[\"");
    for (unsigned int at = 0u; at < CLI_WORDS_TEXT; at += 1u)
    {
        mmgr_line_ch(&line, 'w');
    }
    mmgr_line_ch(&line, '"');
    for (unsigned int at = 0u; at < (CLI_WORDS_MAX + 64u); at += 1u)
    {
        mmgr_line_put(&line, ",\"w\"");
    }
    mmgr_line_put(&line, "]}}]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    s_manifest = s_many;
    formatter_written("#!/bin/sh\necho $#\n", 1);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_found, .src = s_bin, .cap = CLI_PATH_MAX_LEN});
    TEST_ASSERT_TRUE_MESSAGE(formatted("a.rs", "fmt", 1), s_why);
    char count[16];
    VerbaLinea counted = {count, sizeof(count), 0ULL};
    mmgr_line_decimal(&counted, CLI_WORDS_MAX, 1u);
    mmgr_line_ch(&counted, '\n');
    (void)mmgr_line_finish(&counted);
    TEST_ASSERT_EQUAL_STRING(count, s_text);
#endif
}

void test_an_edition_past_its_room_or_not_there_is_2021(void)
{
    char folder[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char edition[CLI_NAME_MAX_LEN];
    cli_unity_folder("format_edition", folder);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "a.rs", .joined = path);
    // lines too short, of another word, of no `=`, and then an edition past the room of a name
    static char s_cargo[1024];
    VerbaLinea line = {s_cargo, sizeof(s_cargo), 0ULL};
    mmgr_line_put(&line, "ed\neditiom = 1\nedition\nedition 2022\nedition = \"");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, '9');
    }
    mmgr_line_put(&line, "\"\n");
    (void)mmgr_line_finish(&line);
    cli_unity_file(folder, "Cargo.toml", s_cargo);
    CliFormatWorkState *const work = cli_format_work_taken();
    TEST_ASSERT_NOT_NULL(work);
    EMBED_CALL(cli_format_internal.edition_get, CliFormatCtx, .work = work, .path = path, .edition = edition);
    TEST_ASSERT_EQUAL_STRING("2021", edition);
    // a crate with no edition, its last line with no end
    cli_unity_file(folder, "Cargo.toml", "[package]\nname = \"x\"");
    EMBED_CALL(cli_format_internal.edition_get, CliFormatCtx, .work = work, .path = path, .edition = edition);
    cli_format_work_given(work);
    TEST_ASSERT_EQUAL_STRING("2021", edition);
}

void test_with_no_cell_for_its_work_nothing_formats(void)
{
    s_refused = 1u;
    char program[CLI_NAME_MAX_LEN];
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_format_language.program_get, CliFormatLanguageCfg, .language = "c", .program = program));
    s_taken = 0u;
    TEST_ASSERT_FALSE(formatted("a.c", "c", 0));
}
