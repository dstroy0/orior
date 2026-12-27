// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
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
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = EMBED_NULL});
}

// the answer of a call, and its arguments as JSON
static char s_answer[4096];
static char s_args[PATH_MAX_LEN * 2u];

// the tree that a call reads into `tree`: 1, or 0 where it has none
static int tree_read(char *tree)
{
    ScriptsCallsJob read = {EMBED_NULL, tree, 0u, EMBED_NULL, EMBED_NULL, 0u, 0};
    job_ring_run(&s_calls_jobs, calls_tree_job, &read);
    return read.result;
}

// the entry `run` given the JSON array `call_args` on the tree `tree`, EMBED_NULL for none. Its answer goes into
// s_answer, and the call returns its length
static unsigned long long entry_answered(void (*run)(const ScriptsCallsCtx *args), const char *tree,
                                         const char *call_args)
{
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(call_args, CLI_UNITY_LENGTH(call_args), &root);
    TEST_ASSERT_NOT_EQUAL_UINT(JSON_NONE, root);
    VerbaLinea answer = {s_answer, EMBED_SIZEOF(s_answer), 0ULL};
    run(&(ScriptsCallsCtx){.id = "counter", .tree = tree, .json = json, .args = root, .answer = &answer});
    TEST_ASSERT_TRUE(mmgr_line_ok(&answer));
    return answer.at;
}

// the arguments of a call of one string, the whole path of `name` in the folder `tree`, as JSON into s_args
static const char *path_args(const char *tree, const char *name)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = tree, .relative = name, .joined = path);
    VerbaLinea args = {s_args, EMBED_SIZEOF(s_args), 0ULL};
    mmgr_line_ch(&args, '[');
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &args,
               .text_bytes = (const unsigned char *)path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}));
    mmgr_line_ch(&args, ']');
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&args));
    return s_args;
}

void test_a_call_runs_on_the_tree_set_and_on_none_where_none_is_set_or_the_root_does_not_fit(void)
{
    char tree[PATH_MAX_LEN];
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = "/srv/tree"});
    TEST_ASSERT_TRUE(tree_read(tree));
    TEST_ASSERT_EQUAL_STRING("/srv/tree", tree);
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = EMBED_NULL});
    TEST_ASSERT_FALSE(tree_read(tree));
    // a root past the room of a path, which a copy would cut to another folder
    static char s_long[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'f', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[0] = '/';
    cli_scripts_set_tree(&(CliScriptsTreeCfg){.root = s_long});
    TEST_ASSERT_FALSE(tree_read(tree));
}

void test_an_address_that_is_no_string_or_not_of_http_is_not_opened(void)
{
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the address is not a string\"}", s_answer,
                         entry_answered(calls_browse, EMBED_NULL, "[1]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"file is not http or https\"}", s_answer,
                         entry_answered(calls_browse, EMBED_NULL, "[\"file:///srv/tree/a.txt\"]"));
}

void test_the_file_on_display_and_the_text_of_a_file_that_no_view_holds_are_null(void)
{
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_editor_active, EMBED_NULL, "[]"));
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_editor_text, EMBED_NULL, "[\"a.txt\"]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the path is not a string\"}", s_answer,
                         entry_answered(calls_editor_text, EMBED_NULL, "[1]"));
}

void test_a_path_that_the_trees_gitignore_names_is_ignored_and_another_is_not(void)
{
    char tree[PATH_MAX_LEN];
    cli_unity_folder("scripts_ignored", tree);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(tree, init, 2u);
    cli_unity_file(tree, ".gitignore", "*.log\n");
    CLI_TEST_ASSERT_TEXT("true", s_answer, entry_answered(calls_git_ignored, tree, path_args(tree, "run.log")));
    CLI_TEST_ASSERT_TEXT("false", s_answer, entry_answered(calls_git_ignored, tree, path_args(tree, "a.txt")));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"no project is open\"}", s_answer,
                         entry_answered(calls_git_ignored, EMBED_NULL, path_args(tree, "a.txt")));
}

void test_the_window_takes_the_last_open_once_with_its_place(void)
{
    char path[PATH_MAX_LEN];
    unsigned long long line = 9ULL;
    unsigned long long column = 9ULL;
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_open, EMBED_NULL, "[\"src/a.c\",3,7]"));
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_open, EMBED_NULL, "[\"src/b.c\",4]"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_window.opened, CliScriptsWindowCfg, .path_out = path, .line_out = &line,
                                .column_out = &column));
    TEST_ASSERT_EQUAL_STRING("src/b.c", path);
    TEST_ASSERT_EQUAL_UINT64(4ULL, line);
    TEST_ASSERT_EQUAL_UINT64(0ULL, column);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_window.opened, CliScriptsWindowCfg, .path_out = path, .line_out = &line,
                                 .column_out = &column));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the path is not a string\"}", s_answer,
                         entry_answered(calls_open, EMBED_NULL, "[3]"));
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
        entry_answered(calls_marks_set, EMBED_NULL,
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
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_marks_set, EMBED_NULL, "[\"src/m.c\",[]]"));
    TEST_ASSERT_EQUAL_UINT(0u, marks_counted(0ULL, 100ULL));
    TEST_ASSERT_TRUE(cli_scripts_marks_step());
}

void test_marks_of_no_array_or_of_no_whole_line_or_of_a_text_past_the_bound_are_refused(void)
{
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the path is not a string\"}", s_answer,
                         entry_answered(calls_marks_set, EMBED_NULL, "[1,[]]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the marks are not an array\"}", s_answer,
                         entry_answered(calls_marks_set, EMBED_NULL, "[\"src/m.c\",1]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"a mark's line is not a whole number\"}", s_answer,
                         entry_answered(calls_marks_set, EMBED_NULL, "[\"src/m.c\",[{\"text\":\"a\"}]]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"a mark's text is not a string\"}", s_answer,
                         entry_answered(calls_marks_set, EMBED_NULL, "[\"src/m.c\",[{\"line\":1,\"text\":2}]]"));
    VerbaLinea args = {s_args, EMBED_SIZEOF(s_args), 0ULL};
    mmgr_line_put(&args, "[\"src/m.c\",[{\"line\":1,\"text\":\"");
    for (unsigned int at = 0u; at < CLI_SCRIPTS_MARK_TEXT; at += 1u)
    {
        mmgr_line_ch(&args, 'x');
    }
    mmgr_line_put(&args, "\"}]]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&args));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"a mark's text is too long\"}", s_answer,
                         entry_answered(calls_marks_set, EMBED_NULL, s_args));
    TEST_ASSERT_EQUAL_UINT(0u, marks_counted(0ULL, 100ULL));
}

void test_the_window_takes_a_plugins_badge_and_accent_once_and_a_chrome_of_neither_takes_them_out(void)
{
    static char s_badges[CLI_SCRIPTS_BADGES];
    char accent[CLI_SCRIPTS_ACCENT];
    CLI_TEST_ASSERT_TEXT(
        "null", s_answer,
        entry_answered(calls_chrome_set, EMBED_NULL, "[{\"badge\":\"SonarQube: one\",\"accent\":\"#12ab9F\"}]"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_scripts_window.chrome, CliScriptsWindowCfg, .badge_out = s_badges, .accent_out = accent));
    TEST_ASSERT_EQUAL_STRING("SonarQube: one", s_badges);
    TEST_ASSERT_EQUAL_STRING("#12ab9F", accent);
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_scripts_window.chrome, CliScriptsWindowCfg, .badge_out = s_badges, .accent_out = accent));
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_chrome_set, EMBED_NULL, "[{\"badge\":\"\"}]"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_scripts_window.chrome, CliScriptsWindowCfg, .badge_out = s_badges, .accent_out = accent));
    TEST_ASSERT_EQUAL_STRING("", s_badges);
    TEST_ASSERT_EQUAL_STRING("", accent);
}

void test_a_chrome_of_no_object_or_of_a_badge_of_no_string_or_of_no_color_is_refused(void)
{
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the chrome is not an object\"}", s_answer,
                         entry_answered(calls_chrome_set, EMBED_NULL, "[\"badge\"]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the badge is not a string\"}", s_answer,
                         entry_answered(calls_chrome_set, EMBED_NULL, "[{\"badge\":1}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the accent is not a color as #rrggbb or #rrggbbaa\"}", s_answer,
                         entry_answered(calls_chrome_set, EMBED_NULL, "[{\"accent\":\"red\"}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the accent is not a color as #rrggbb or #rrggbbaa\"}", s_answer,
                         entry_answered(calls_chrome_set, EMBED_NULL, "[{\"accent\":\"#12345\"}]"));
}

// a panel of a title, two tabs, an action and two rows, the first a heading
#define PANEL_SHOWN                                                                                                    \
    "[\"issues\",{\"title\":\"Issues\",\"tabs\":[{\"label\":\"Open\",\"command\":\"tab\",\"value\":1,\"chosen\":"      \
    "true},{\"label\":\"All\"}],\"actions\":[{\"label\":\"Read\",\"command\":\"read\"}],\"rows\":[{\"type\":"          \
    "\"heading\",\"name\":\"src\"},{\"name\":\"a.c\",\"status\":\"3\",\"detail\":\"d\",\"failed\":true,"               \
    "\"command\":\"open\",\"value\":{\"k\":\"a.c\"}}]}]"

void test_a_panel_shown_reads_its_title_tabs_actions_and_rows_and_a_show_again_takes_its_place(void)
{
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_panels_show, EMBED_NULL, PANEL_SHOWN));
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_PANELS_MOVED | CLI_SCRIPTS_PANELS_CAME, cli_scripts_panels_step());
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_step());
    TEST_ASSERT_EQUAL_UINT(1u, cli_scripts_panels_count());
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_displayed());
    char title[CLI_SCRIPTS_PANEL_TITLE];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_panels.title, CliScriptsPanelsCfg, .at = 0u, .title_out = title));
    TEST_ASSERT_EQUAL_STRING("Issues", title);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_panels.title, CliScriptsPanelsCfg, .at = 1u, .title_out = title));
    static CliScriptsPanelPart s_parts[CLI_SCRIPTS_PANEL_PARTS];
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_scripts_panels.parts, CliScriptsPanelsCfg, .parts_out = s_parts));
    TEST_ASSERT_EQUAL_STRING("Open", s_parts[0].label);
    TEST_ASSERT_EQUAL_STRING("1", s_parts[0].value);
    TEST_ASSERT_TRUE(s_parts[0].chosen);
    TEST_ASSERT_EQUAL_STRING("", s_parts[1].command);
    TEST_ASSERT_FALSE(s_parts[1].chosen);
    TEST_ASSERT_EQUAL_UINT(1u,
                           EMBED_CALL(cli_scripts_panels.parts, CliScriptsPanelsCfg, .on = 1, .parts_out = s_parts));
    TEST_ASSERT_EQUAL_STRING("read", s_parts[0].command);
    TEST_ASSERT_EQUAL_UINT(2u, cli_scripts_panels_rows());
    static CliScriptsPanelRow s_row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_panels.row, CliScriptsPanelsCfg, .at = 0u, .row_out = &s_row));
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_ROW_HEADING, s_row.type);
    TEST_ASSERT_EQUAL_STRING("src", s_row.name);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_panels.row, CliScriptsPanelsCfg, .at = 1u, .row_out = &s_row));
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_ROW_ITEM, s_row.type);
    TEST_ASSERT_TRUE(s_row.failed);
    TEST_ASSERT_EQUAL_STRING("3", s_row.status);
    TEST_ASSERT_EQUAL_STRING("d", s_row.detail);
    TEST_ASSERT_EQUAL_STRING("{\"k\":\"a.c\"}", s_row.value);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_panels.row, CliScriptsPanelsCfg, .at = 2u, .row_out = &s_row));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .at = 1u, .source = CLI_SCRIPTS_PRESS_TAB));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .at = 1u, .source = CLI_SCRIPTS_PRESS_ACTION));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .at = 0u, .source = CLI_SCRIPTS_PRESS_ROW));
    CLI_TEST_ASSERT_TEXT("null", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"issues\",{\"title\":\"Issues again\"}]"));
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_PANELS_MOVED, cli_scripts_panels_step());
    TEST_ASSERT_EQUAL_UINT(1u, cli_scripts_panels_count());
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_rows());
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_scripts_panels.parts, CliScriptsPanelsCfg, .parts_out = s_parts));
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_panels_hide, EMBED_NULL, "[\"issues\"]"));
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_count());
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_PANEL_NONE, cli_scripts_panels_displayed());
}

void test_a_second_panel_goes_on_display_a_choice_moves_it_and_a_hide_puts_the_one_before_on_display(void)
{
    CLI_TEST_ASSERT_TEXT("null", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"one\",{\"title\":\"1\"}]"));
    CLI_TEST_ASSERT_TEXT("null", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"two\",{\"title\":\"2\"}]"));
    TEST_ASSERT_EQUAL_UINT(2u, cli_scripts_panels_count());
    TEST_ASSERT_EQUAL_UINT(1u, cli_scripts_panels_displayed());
    EMBED_CALL(cli_scripts_panels.choose, CliScriptsPanelsCfg, .at = 0u);
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_displayed());
    EMBED_CALL(cli_scripts_panels.choose, CliScriptsPanelsCfg, .at = 5u);
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_displayed());
    EMBED_CALL(cli_scripts_panels.choose, CliScriptsPanelsCfg, .at = 1u);
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_panels_hide, EMBED_NULL, "[\"two\"]"));
    TEST_ASSERT_EQUAL_UINT(1u, cli_scripts_panels_count());
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_displayed());
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_panels_hide, EMBED_NULL, "[\"absent\"]"));
    TEST_ASSERT_EQUAL_UINT(1u, cli_scripts_panels_count());
    cli_scripts_panels_end();
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_count());
}

void test_a_panel_of_a_member_of_the_wrong_type_or_past_its_bound_is_refused_and_shows_nothing(void)
{
    (void)cli_scripts_panels_step();
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the id is not a string\"}", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[1,{}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the panel is not an object\"}", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"p\",1]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the title is not a string\"}", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"p\",{\"title\":1}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the rows are not an array\"}", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"p\",{\"rows\":{}}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the tab is not an object\"}", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"p\",{\"tabs\":[1]}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the command is not a string\"}", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"p\",{\"actions\":[{\"command\":2}]}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"a row's type is not heading, item or field\"}", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, "[\"p\",{\"rows\":[{\"type\":\"other\"}]}]"));
    CLI_TEST_ASSERT_TEXT(
        "{\"oriorError\":\"too many tabs\"}", s_answer,
        entry_answered(calls_panels_show, EMBED_NULL, "[\"p\",{\"tabs\":[{},{},{},{},{},{},{},{},{}]}]"));
    VerbaLinea args = {s_args, EMBED_SIZEOF(s_args), 0ULL};
    mmgr_line_put(&args, "[\"p\",{\"rows\":[{\"value\":\"");
    for (unsigned int at = 0u; at < CLI_SCRIPTS_PANEL_VALUE; at += 1u)
    {
        mmgr_line_ch(&args, 'x');
    }
    mmgr_line_put(&args, "\"}]}]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&args));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the value is too long\"}", s_answer,
                         entry_answered(calls_panels_show, EMBED_NULL, s_args));
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_count());
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_step());
}

// the row `at` of the panel on display read into `row`, and its text
static const char *field_read(unsigned int at, CliScriptsPanelRow *row)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_panels.row, CliScriptsPanelsCfg, .at = at, .row_out = row));
    return row->detail;
}

// a panel of a heading and two fields, the second secret. No row has a command, and so no press starts the worker
#define PANEL_FIELDS                                                                                                   \
    "[\"form\",{\"title\":\"Form\",\"rows\":[{\"type\":\"heading\",\"name\":\"h\"},{\"type\":\"field\",\"name\":"      \
    "\"url\",\"status\":\"URL\",\"detail\":\"ab\"},{\"type\":\"field\",\"name\":\"token\",\"status\":\"Token\","       \
    "\"secret\":true}]}]"

void test_a_field_row_takes_the_keys_on_a_press_and_types_erases_moves_and_sends_on_its_keys(void)
{
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_panels_show, EMBED_NULL, PANEL_FIELDS));
    static CliScriptsPanelRow s_row;
    TEST_ASSERT_EQUAL_STRING("ab", field_read(1u, &s_row));
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_ROW_FIELD, s_row.type);
    TEST_ASSERT_EQUAL_STRING("url", s_row.name);
    TEST_ASSERT_EQUAL_STRING("URL", s_row.status);
    TEST_ASSERT_FALSE(s_row.secret);
    TEST_ASSERT_FALSE(s_row.focused);
    (void)field_read(2u, &s_row);
    TEST_ASSERT_TRUE(s_row.secret);
    // no field has the keys, and so the panels take no key
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_panels.key, CliScriptsPanelsCfg, .name = "Backspace"));
    int keys = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .at = 1u,
                                 .source = CLI_SCRIPTS_PRESS_ROW, .keys_out = &keys));
    TEST_ASSERT_TRUE(keys);
    (void)field_read(1u, &s_row);
    TEST_ASSERT_TRUE(s_row.focused);
    // a control character ends the text typed, and the bytes before it go after the field's text
    EMBED_CALL(cli_scripts_panels.type, CliScriptsPanelsCfg, .text = "c\xC3\xA9\tx", .size = 5ULL);
    TEST_ASSERT_EQUAL_STRING("abc\xC3\xA9", field_read(1u, &s_row));
    // Backspace erases the last character, of each of its bytes
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_panels.key, CliScriptsPanelsCfg, .name = "Backspace"));
    TEST_ASSERT_EQUAL_STRING("abc", field_read(1u, &s_row));
    // Tab gives the keys to the next field, and after the last to the first
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_panels.key, CliScriptsPanelsCfg, .name = "Tab"));
    (void)field_read(2u, &s_row);
    TEST_ASSERT_TRUE(s_row.focused);
    EMBED_CALL(cli_scripts_panels.type, CliScriptsPanelsCfg, .text = "k", .size = 1ULL);
    TEST_ASSERT_EQUAL_STRING("k", field_read(2u, &s_row));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_panels.key, CliScriptsPanelsCfg, .name = "Tab"));
    (void)field_read(1u, &s_row);
    TEST_ASSERT_TRUE(s_row.focused);
    // the panels take Enter, and the field of no command sends nothing
    TEST_ASSERT_TRUE(EMBED_CALL(cli_scripts_panels.key, CliScriptsPanelsCfg, .name = "Enter"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .source = CLI_SCRIPTS_PRESS_FOCUSED));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_panels.key, CliScriptsPanelsCfg, .name = "Escape"));
    // a press on the heading gives no keys
    keys = 1;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_scripts_panels.press, CliScriptsPanelsCfg, .at = 0u,
                                 .source = CLI_SCRIPTS_PRESS_ROW, .keys_out = &keys));
    TEST_ASSERT_FALSE(keys);
    cli_scripts_panels_end();
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_panels_count());
}

void test_the_colors_answer_null_where_the_call_cannot_wait_and_the_window_has_none_to_answer(void)
{
    CLI_TEST_ASSERT_TEXT("null", s_answer, entry_answered(calls_theme_colors, EMBED_NULL, "[]"));
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_window_colors_asked());
    EMBED_CALL(cli_scripts_window.colors_answered, CliScriptsWindowCfg, .colors = "{}", .colors_length = 2ULL);
    TEST_ASSERT_EQUAL_UINT(0u, cli_scripts_window_colors_asked());
}

// The server of one answer on the loopback: its listener, and the head of the request that came, with its bytes. Only
// a job of the ring reads and writes the head
typedef struct
{
    Socket listener;
    char head[2048];
    unsigned long long head_length;
} ServedOnce;
static ServedOnce s_served;
static JobRing s_served_jobs = JOB_RING_INIT(s_served_jobs);

// A head of a request that a job copies: from where, into where, and its bytes
typedef struct
{
    const char *from;
    char *to;
    unsigned long long length;
} ServedHead;

static void served_head_job(void *context)
{
    const ServedHead *const head = (const ServedHead *)context;
    memor.cpy(&(MemoriaCfg){.dst = head->to, .src = head->from, .bytes = head->length + 1ULL});
}

// the answer that the server gives, a JSON body of 11 bytes
#define SERVED_ANSWER                                                                                                  \
    "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 11\r\nConnection: "                          \
    "close\r\n\r\n{\"total\":3}"

// One connection taken on the listener: the head of its request read whole and kept, and the answer written. Then the
// connection and the listener close
static void served_once(void *context)
{
    (void)context;
    Socket peer = {0ULL};
    char head[EMBED_SIZEOF(s_served.head)];
    unsigned long long length = 0ULL;
    head[0] = '\0';
    if (EMBED_CALL(listener_internal.socket_accept, ListenerCtx, .listener_read = &s_served.listener, .peer = &peer))
    {
        EMBED_CALL(sock_internal.socket_wait, SockCtx, .sock = &peer, .milliseconds = 10000u);
        long long read = 1LL;
        int whole = 0;
        while ((read > 0LL) && !whole && (length + 1ULL < EMBED_SIZEOF(head)))
        {
            read = EMBED_CALL(capacity_internal.socket_some, CapacityCtx, .sock = &peer, .bytes_out = head + length,
                              .capacity = EMBED_SIZEOF(head) - 1ULL - length);
            length += (read > 0LL) ? (unsigned long long)read : 0ULL;
            head[length] = '\0';
            whole = (length >= 4ULL) &&
                    cellul.has(&(CatenaFinitaCfg){.src = head, .other = "\r\n\r\n", .other_len = 4u, .cap = length});
        }
        ServedHead kept = {head, s_served.head, length};
        job_ring_run(&s_served_jobs, served_head_job, &kept);
        (void)EMBED_CALL(bytes_size_internal.socket_write, BytesSizeCtx, .sock = &peer, .bytes = SERVED_ANSWER,
                         .size = CLI_UNITY_LENGTH(SERVED_ANSWER));
        EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &peer);
    }
    EMBED_CALL(err_msg_internal.socket_close, ErrMsgCtx, .sock_out = &s_served.listener);
}

void test_a_request_of_no_object_or_of_a_field_of_the_wrong_type_is_refused(void)
{
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the request is not an object\"}", s_answer,
                         entry_answered(calls_net_request, EMBED_NULL, "[\"http://h/\"]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the address is not a string\"}", s_answer,
                         entry_answered(calls_net_request, EMBED_NULL, "[{\"method\":\"GET\"}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"The request has no method\"}", s_answer,
                         entry_answered(calls_net_request, EMBED_NULL, "[{\"url\":\"http://h/\",\"method\":1}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the body is not a string\"}", s_answer,
                         entry_answered(calls_net_request, EMBED_NULL, "[{\"url\":\"http://h/\",\"body\":{}}]"));
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"the headers are not an object\"}", s_answer,
                         entry_answered(calls_net_request, EMBED_NULL, "[{\"url\":\"http://h/\",\"headers\":[]}]"));
    CLI_TEST_ASSERT_TEXT(
        "{\"oriorError\":\"a header's value is not a string\"}", s_answer,
        entry_answered(calls_net_request, EMBED_NULL, "[{\"url\":\"http://h/\",\"headers\":{\"A\":1}}]"));
}

void test_the_right_of_a_request_names_the_host_of_its_url(void)
{
    unsigned int root = JSON_NONE;
    static const char s_request[] = "[{\"url\":\"https://sonarcloud.io:443/api/x\"}]";
    const Json *json = cli_unity_parsed(s_request, CLI_UNITY_LENGTH(s_request), &root);
    char host[PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_STRING("sonarcloud.io", EMBED_CALL(calls_url_host, ScriptsCallsCtx, .json = json, .args = root,
                                                         .index = 0u, .path_out = host));
    json = cli_unity_parsed("[{\"url\":1}]", 11ULL, &root);
    TEST_ASSERT_NULL(
        EMBED_CALL(calls_url_host, ScriptsCallsCtx, .json = json, .args = root, .index = 0u, .path_out = host));
}

void test_a_request_off_the_network_is_refused_with_what_it_was_for(void)
{
    EMBED_CALL(machine_net.disable, NetCfg, .off = 1);
    const unsigned long long length =
        entry_answered(calls_net_request, EMBED_NULL, "[{\"url\":\"http://example.invalid/x\",\"method\":\"POST\"}]");
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    CLI_TEST_ASSERT_TEXT("{\"oriorError\":\"impero is blocked from the network, and a POST request did not reach "
                         "http://example.invalid/x: Preferences or Help, Network, lets it on\"}",
                         s_answer, length);
}

void test_a_request_goes_out_with_its_headers_and_its_answer_comes_back_whole(void)
{
    unsigned int port = 0u;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(err_msg_port_internal.socket_listening, ErrMsgPortCtx, .err_msg = &err_msg,
                                .port_pointer = &port, .listener = &s_served.listener));
    static Thread s_thread = {served_once, EMBED_NULL};
    TEST_ASSERT_TRUE(EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_thread));
    VerbaLinea call_args = {s_args, EMBED_SIZEOF(s_args), 0ULL};
    mmgr_line_put(&call_args, "[{\"url\":\"http://127.0.0.1:");
    mmgr_line_decimal(&call_args, port, 1u);
    mmgr_line_put(&call_args, "/api/x?p=1\",\"headers\":{\"Authorization\":\"Bearer t\"}}]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&call_args));
    const unsigned long long length = entry_answered(calls_net_request, EMBED_NULL, s_args);
    TEST_ASSERT_TRUE(cellul.has(&(CatenaFinitaCfg){
        .src = s_answer, .other = "\"status\":200,", .other_cap = PLATFORM_TEXT_TO_TERMINATOR, .cap = length}));
    TEST_ASSERT_TRUE(cellul.has(&(CatenaFinitaCfg){.src = s_answer,
                                                   .other = "\"body\":\"{\\\"total\\\":3}\"",
                                                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                                                   .cap = length}));
    char head[EMBED_SIZEOF(s_served.head)];
    ServedHead taken = {s_served.head, head, EMBED_SIZEOF(head) - 1ULL};
    job_ring_run(&s_served_jobs, served_head_job, &taken);
    static const char s_line[] = "GET /api/x?p=1 HTTP/1.1\r\n";
    TEST_ASSERT_EQUAL_STRING_LEN(s_line, head, EMBED_SIZEOF(s_line) - 1u);
    TEST_ASSERT_TRUE(cellul.has(&(CatenaFinitaCfg){.src = head,
                                                   .other = "\r\nAuthorization: Bearer t\r\n",
                                                   .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                                                   .cap = EMBED_SIZEOF(head)}));
}
