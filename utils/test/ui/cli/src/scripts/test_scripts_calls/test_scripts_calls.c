// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_scripts_calls.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/scripts/scripts_calls.c
//
// The source compiles here. Thus a case reads the tree that a call of a script plugin runs on, as a call reads it
#include "ui/cli/src/scripts/scripts.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#include "ui/cli/src/scripts/scripts_calls.c"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = NULL});
}

// the answer of a call, and its arguments as JSON
static char s_answer[4096];
static char s_args[CLI_PATH_MAX_LEN * 2u];

// the tree that a call reads into `tree`: 1, or 0 where it has none
static int tree_read(char *tree)
{
    ScriptsCallsJob read = {NULL, tree, 0u, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_calls_jobs, calls_tree_job, &read);
    return read.result;
}

// the entry `run` given the JSON array `call_args` on the tree `tree`, NULL for none. Its answer goes into s_answer,
// and the call returns its length
static unsigned long long entry_answered(void (*run)(const ScriptsCallsCtx *args), const char *tree,
                                         const char *call_args)
{
    unsigned int root = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(call_args, CLI_UNITY_LENGTH(call_args), &root);
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_JSON_NONE, root);
    VerbaLinea answer = {s_answer, sizeof(s_answer), 0ULL};
    run(&(ScriptsCallsCtx){.id = "counter", .tree = tree, .json = json, .args = root, .answer = &answer});
    TEST_ASSERT_TRUE(mmgr_line_ok(&answer));
    return answer.at;
}

// the arguments of a call of one string, the whole path of `name` in the folder `tree`, as JSON into s_args
static const char *path_args(const char *tree, const char *name)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = tree, .relative = name, .joined = path);
    VerbaLinea args = {s_args, sizeof(s_args), 0ULL};
    mmgr_line_ch(&args, '[');
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &args,
               .text_bytes = (const unsigned char *)path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN}));
    mmgr_line_ch(&args, ']');
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&args));
    return s_args;
}

void test_a_call_runs_on_the_tree_set_and_on_none_where_none_is_set_or_the_root_does_not_fit(void)
{
    char tree[CLI_PATH_MAX_LEN];
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = "/srv/tree"});
    TEST_ASSERT_TRUE(tree_read(tree));
    TEST_ASSERT_EQUAL_STRING("/srv/tree", tree);
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = NULL});
    TEST_ASSERT_FALSE(tree_read(tree));
    // a root past the room of a path, which a copy would cut to another folder
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'f', .bytes = sizeof(s_long) - 1u});
    s_long[0] = '/';
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = s_long});
    TEST_ASSERT_FALSE(tree_read(tree));
}

void test_an_address_that_is_no_string_or_not_of_http_is_not_opened(void)
{
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the address is not a string\"}", s_answer,
                         entry_answered(calls_browse, NULL, "[1]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"file is not http or https\"}", s_answer,
                         entry_answered(calls_browse, NULL, "[\"file:///srv/tree/a.txt\"]"));
}

void test_the_file_on_display_and_the_text_of_a_file_that_no_view_holds_are_null(void)
{
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_editor_active, NULL, "[]"));
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_editor_text, NULL, "[\"a.txt\"]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the path is not a string\"}", s_answer,
                         entry_answered(calls_editor_text, NULL, "[1]"));
}

void test_a_path_that_the_trees_gitignore_names_is_ignored_and_another_is_not(void)
{
    char tree[CLI_PATH_MAX_LEN];
    cli_unity_folder("scripts_ignored", tree);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(tree, init, 2u);
    cli_unity_file(tree, ".gitignore", "*.log\n");
    CLI_TEST_ASSERT_TEXT("true", s_answer, entry_answered(calls_git_ignored, tree, path_args(tree, "run.log")));
    CLI_TEST_ASSERT_TEXT("false", s_answer, entry_answered(calls_git_ignored, tree, path_args(tree, "a.txt")));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"no project is open\"}", s_answer,
                         entry_answered(calls_git_ignored, NULL, path_args(tree, "a.txt")));
}

void test_the_window_takes_the_last_open_once_with_its_place(void)
{
    char path[CLI_PATH_MAX_LEN];
    unsigned long long line = 9ULL;
    unsigned long long column = 9ULL;
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_open, NULL, "[\"src/a.c\",3,7]"));
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_open, NULL, "[\"src/b.c\",4]"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_window.opened, CliScriptsWindowCfg, .path_out = path, .line_out = &line,
                                .column_out = &column));
    TEST_ASSERT_EQUAL_STRING("src/b.c", path);
    TEST_ASSERT_EQUAL_UINT64(4ULL, line);
    TEST_ASSERT_EQUAL_UINT64(0ULL, column);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_window.opened, CliScriptsWindowCfg, .path_out = path, .line_out = &line,
                                 .column_out = &column));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the path is not a string\"}", s_answer,
                         entry_answered(calls_open, NULL, "[3]"));
}

// the count of the plugins' marks on the lines of src/m.c from `line` for `lines`
static unsigned int marks_counted(unsigned long long line, unsigned long long lines)
{
    return EMBED_CALL(cli_scripts_marks.counted, CliScriptsMarksCfg, .path = "src/m.c", .line = line, .lines = lines);
}

void test_a_plugins_marks_read_in_the_order_of_their_lines_and_no_marks_take_them_out(void)
{
    CLI_TEST_ASSERT_TEXT(
        "null", s_answer,
        entry_answered(calls_marks_set, NULL,
                       "[\"src/m.c\",[{\"line\":5,\"text\":\"b\"},{\"line\":2,\"text\":\"a\\nmore\"},{\"line\":40}]]"));
    TEST_ASSERT_TRUE(cli_scripts_marks_step());
    TEST_ASSERT_FALSE(cli_scripts_marks_step());
    TEST_ASSERT_EQUAL_UINT(2u, marks_counted(0ULL, 10ULL));
    CliScriptsMark marks[2];
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_scripts_marks.read, CliScriptsMarksCfg, .path = "src/m.c", .line = 0ULL,
                                          .lines = 10ULL, .marks_out = marks, .capacity = 2u));
    TEST_ASSERT_EQUAL_UINT64(2ULL, marks[0].line);
    TEST_ASSERT_EQUAL_STRING("a", marks[0].text);
    TEST_ASSERT_EQUAL_UINT64(5ULL, marks[1].line);
    TEST_ASSERT_EQUAL_STRING("b", marks[1].text);
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(cli_scripts_marks.read, CliScriptsMarksCfg, .path = "src/m.c", .line = 40ULL,
                                          .lines = 1ULL, .marks_out = marks, .capacity = 2u));
    TEST_ASSERT_EQUAL_STRING("", marks[0].text);
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_marks_set, NULL, "[\"src/m.c\",[]]"));
    TEST_ASSERT_EQUAL_UINT(0u, marks_counted(0ULL, 100ULL));
    TEST_ASSERT_TRUE(cli_scripts_marks_step());
}

void test_marks_of_no_array_or_of_no_whole_line_or_of_a_text_past_the_bound_are_refused(void)
{
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the path is not a string\"}", s_answer,
                         entry_answered(calls_marks_set, NULL, "[1,[]]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the marks are not an array\"}", s_answer,
                         entry_answered(calls_marks_set, NULL, "[\"src/m.c\",1]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"a mark's line is not a whole number\"}", s_answer,
                         entry_answered(calls_marks_set, NULL, "[\"src/m.c\",[{\"text\":\"a\"}]]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"a mark's text is not a string\"}", s_answer,
                         entry_answered(calls_marks_set, NULL, "[\"src/m.c\",[{\"line\":1,\"text\":2}]]"));
    VerbaLinea args = {s_args, sizeof(s_args), 0ULL};
    mmgr_line_put(&args, "[\"src/m.c\",[{\"line\":1,\"text\":\"");
    for (unsigned int at = 0u; at < CLI_SCRIPTS_MARK_TEXT; at += 1u)
    {
        mmgr_line_ch(&args, 'x');
    }
    mmgr_line_put(&args, "\"}]]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&args));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"a mark's text is too long\"}", s_answer,
                         entry_answered(calls_marks_set, NULL, s_args));
    TEST_ASSERT_EQUAL_UINT(0u, marks_counted(0ULL, 100ULL));
}

void test_the_window_takes_a_plugins_badge_and_accent_once_and_a_chrome_of_neither_takes_them_out(void)
{
    static char s_badges[CLI_SCRIPTS_BADGES];
    char accent[CLI_SCRIPTS_ACCENT];
    CLI_TEST_ASSERT_TEXT(
        "null", s_answer,
        entry_answered(calls_chrome_set, NULL, "[{\"badge\":\"SonarQube: one\",\"accent\":\"#12ab9F\"}]"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_scripts_window.chrome, CliScriptsWindowCfg, .badge_out = s_badges, .accent_out = accent));
    TEST_ASSERT_EQUAL_STRING("SonarQube: one", s_badges);
    TEST_ASSERT_EQUAL_STRING("#12ab9F", accent);
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_scripts_window.chrome, CliScriptsWindowCfg, .badge_out = s_badges, .accent_out = accent));
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_chrome_set, NULL, "[{\"badge\":\"\"}]"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_scripts_window.chrome, CliScriptsWindowCfg, .badge_out = s_badges, .accent_out = accent));
    TEST_ASSERT_EQUAL_STRING("", s_badges);
    TEST_ASSERT_EQUAL_STRING("", accent);
}

void test_a_chrome_of_no_object_or_of_a_badge_of_no_string_or_of_no_color_is_refused(void)
{
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the chrome is not an object\"}", s_answer,
                         entry_answered(calls_chrome_set, NULL, "[\"badge\"]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the badge is not a string\"}", s_answer,
                         entry_answered(calls_chrome_set, NULL, "[{\"badge\":1}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the accent is not a color as #rrggbb or #rrggbbaa\"}", s_answer,
                         entry_answered(calls_chrome_set, NULL, "[{\"accent\":\"red\"}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the accent is not a color as #rrggbb or #rrggbbaa\"}", s_answer,
                         entry_answered(calls_chrome_set, NULL, "[{\"accent\":\"#12345\"}]"));
}

void test_the_colors_answer_null_where_the_call_cannot_wait_and_the_window_has_none_to_answer(void)
{
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_theme_colors, NULL, "[]"));
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_window_colors_asked());
    EMBED_CALL(cli_scripts_window.colors_answered, CliScriptsWindowCfg, .colors = "{}", .colors_length = 2ULL);
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_window_colors_asked());
}
