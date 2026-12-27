// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tab_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/tab_commands.c
//
// The tabs of a case are views of files in a tree of its own under build/. The marked files, the save of the session
// and whether a view has changes not saved are stand-ins
#include "includes/develop/editor/view.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/tab_commands.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "ui/cli/src/editor/marks.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[512];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

static void session_given(const ViewAtCfg *args)
{
    (void)args;
    called("session");
}

// the key of the one view with changes not saved, EMBED_NULL for none
static const char *s_changed;

static int modified_given(const ViewCfg *args)
{
    return (s_changed != EMBED_NULL) &&
           cellul.eq(&(CatenaFinitaCfg){.src = args->key, .other = s_changed, .cap = NAME_MAX_LEN});
}

// The marked files of the case, nine at most, and whether a mark refuses, with why where the case names one
static char s_marked[9][64];
static unsigned int s_marks;
static int s_mark_refused;
static const char *s_mark_why;

static int marks_toggle_given(const CliMarksCfg *args)
{
    if (s_mark_refused)
    {
        mmgr_line_put(args->err_msg, s_mark_why);
        return -1;
    }
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_marked[s_marks], .src = args->path, .cap = EMBED_SIZEOF(s_marked[0])});
    s_marks += 1u;
    return 1;
}

static int marks_let_go_given(const CliMarksCfg *args)
{
    (void)args;
    called("let-go");
    return 1;
}

static int marks_up_given(const CliMarksCfg *args)
{
    (void)args;
    called("up");
    return 1;
}

static int marks_at_given(const CliMarksCfg *args)
{
    if (args->at >= s_marks)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_marked[args->at], .cap = PATH_MAX_LEN});
    return 1;
}

static unsigned int marks_count_given(void)
{
    return s_marks;
}

static const CliMarksNs s_test_marks = {
    .toggle = marks_toggle_given, .let_go = marks_let_go_given, .up = marks_up_given, .at = marks_at_given};

static const struct
{
    int (*modified)(const ViewCfg *args);
} s_test_views = {modified_given};

#define notice_post notice_given
#define view_session_save session_given
#define view_table s_test_views
#define cli_marks s_test_marks
#define cli_marks_count marks_count_given
#include "ui/cli/src/command_line/tab_commands.c"
#undef notice_post
#undef view_session_save
#undef view_table
#undef cli_marks
#undef cli_marks_count

// ---- the fixture ----

static char s_tree[PATH_MAX_LEN];

static void tabs_ended(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

void setUp(void)
{
    cli_unity_begun();
    s_marks = 0u;
    s_mark_refused = 0;
    s_mark_why = "";
    s_changed = EMBED_NULL;
    tabs_ended();
    (void)cli_tab_commands_wish_taken();
    (void)cli_view_opens_taken();
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    cli_unity_folder("build/tab_tree", s_tree);
}

void tearDown(void)
{
    tabs_ended();
}

// the file `name` of the tree made and opened in a tab
static void tab_opened(const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, name, "one\n");
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, name, 20u, 80u, EMBED_NULL, &err_msg) >= 0, name);
}

static void tabs_opened(void)
{
    tab_opened("a.txt");
    tab_opened("b.txt");
    tab_opened("c.txt");
}

// the key of the tab of the file `name`, in a buffer that the next call of the same `slot` writes
static const char *key_of(const char *name, unsigned int slot)
{
    static char s_keys[2][NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
    {
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = path, .other = name, .cap = PATH_MAX_LEN}))
        {
            TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = at, .key_out = s_keys[slot]}));
            return s_keys[slot];
        }
    }
    TEST_FAIL_MESSAGE(name);
    return "";
}

// The tabs in their order, each as the first letter of its file. The group of a tab follows in brackets, and a minus
// before its name shows a fold
static void tabs_are(const char *wanted)
{
    char text[256];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
    {
        char path[PATH_MAX_LEN];
        char group[VIEW_GROUP];
        TEST_ASSERT_TRUE(view_path_at(&(ViewAtCfg){.at = at, .path_out = path}));
        mmgr_line_ch(&line, path[0]);
        if (view_group_at(&(ViewAtCfg){.at = at, .group_out = group}) && (group[0] != '\0'))
        {
            mmgr_line_put(&line, view_folded(&(ViewAtCfg){.at = at}) ? "(-" : "(");
            mmgr_line_put(&line, group);
            mmgr_line_ch(&line, ')');
        }
    }
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(wanted, text);
}

// the command `name` run with the `count` words at `words`. What the command gave, -1 where the module has no command
// of the name
static int marks_ran(const char *name, const char *const *words, unsigned int count)
{
    int answer = -1;
    (void)cli_tab_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = s_tree, .ran_out = &answer});
    return answer;
}

// the same with the words `first` and `second`, each EMBED_NULL for none
static int ran(const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    return marks_ran(name, words, ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u));
}

// ---- the tabs ----

void test_a_tab_closes_by_its_key_or_on_display_and_the_window_draws_the_next(void)
{
    tabs_opened();
    TEST_ASSERT_EQUAL_INT(1, ran("tab-close", key_of("a.txt", 0u), EMBED_NULL));
    tabs_are("bc");
    TEST_ASSERT_EQUAL_UINT(CLI_TAB_WISH_SHOWN, cli_tab_commands_wish_taken());
    TEST_ASSERT_EQUAL_UINT(0u, cli_tab_commands_wish_taken());
    // the file opened last is on display
    TEST_ASSERT_EQUAL_INT(1, ran("close-editor", EMBED_NULL, EMBED_NULL));
    tabs_are("b");
    // a file that no tab has closes nothing, and the command asks for its word
    (void)cli_tab_commands_wish_taken();
    TEST_ASSERT_EQUAL_INT(ran("group-fold", EMBED_NULL, EMBED_NULL), ran("tab-close", "none", EMBED_NULL));
    tabs_are("b");
    TEST_ASSERT_EQUAL_UINT(0u, cli_tab_commands_wish_taken());
}

void test_a_tab_with_changes_not_saved_closes_at_the_second_close(void)
{
    tabs_opened();
    s_changed = key_of("b.txt", 0u);
    TEST_ASSERT_EQUAL_INT(1, ran("close-all", EMBED_NULL, EMBED_NULL));
    tabs_are("b");
    TEST_ASSERT_TRUE(view_closing(&(ViewAtCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_INT(1, ran("close-all", EMBED_NULL, EMBED_NULL));
    tabs_are("");
}

void test_each_other_tab_closes_and_the_view_before_shows_again(void)
{
    tabs_opened();
    TEST_ASSERT_EQUAL_INT(1, ran("previous-used-editor", EMBED_NULL, EMBED_NULL));
    char path[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(view_path_at(&(ViewAtCfg){.at = (unsigned int)editor_view_displayed(), .path_out = path}));
    TEST_ASSERT_EQUAL_STRING("b.txt", path);
    TEST_ASSERT_EQUAL_UINT(CLI_TAB_WISH_SHOWN, cli_tab_commands_wish_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("tab-close-others", key_of("a.txt", 0u), EMBED_NULL));
    tabs_are("a");
}

void test_a_tab_is_known_by_the_path_of_its_file_too(void)
{
    tabs_opened();
    TEST_ASSERT_EQUAL_INT(1, ran("tab-group", "a.txt", "g"));
    tabs_are("a(g)bc");
    TEST_ASSERT_EQUAL_INT(1, ran("tab-ungroup", "a.txt", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("tab-close", "c.txt", EMBED_NULL));
    tabs_are("ab");
    // no tab has the file: every tab stays
    (void)ran("tab-close-others", "none.txt", EMBED_NULL);
    (void)ran("tab-close-others", EMBED_NULL, EMBED_NULL);
    (void)ran("tab-group", "none.txt", "g");
    (void)ran("tab-ungroup", "none.txt", EMBED_NULL);
    tabs_are("ab");
    TEST_ASSERT_EQUAL_INT(1, ran("tab-close-others", "b.txt", EMBED_NULL));
    tabs_are("b");
}

// ---- the groups ----

void test_a_tab_joins_a_group_after_its_last_tab_and_leaves_it_after_the_others(void)
{
    tabs_opened();
    TEST_ASSERT_EQUAL_INT(1, ran("tab-group", key_of("a.txt", 0u), "g"));
    TEST_ASSERT_EQUAL_INT(1, ran("tab-group", key_of("c.txt", 0u), "g"));
    tabs_are("a(g)c(g)b");
    TEST_ASSERT_EQUAL_INT(1, ran("tab-ungroup", key_of("a.txt", 0u), EMBED_NULL));
    tabs_are("c(g)ab");
    TEST_ASSERT_EQUAL_STRING(" session session session", s_calls);
    // a group needs its name, and a notice refuses one past its room
    (void)ran("tab-group", key_of("a.txt", 0u), EMBED_NULL);
    static char s_name[VIEW_GROUP + 8u];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = EMBED_SIZEOF(s_name) - 1u});
    TEST_ASSERT_EQUAL_INT(0, ran("tab-group", key_of("a.txt", 0u), s_name));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    tabs_are("c(g)ab");
}

void test_a_group_folds_by_its_word_or_to_the_other_state(void)
{
    tabs_opened();
    (void)ran("tab-group", key_of("a.txt", 0u), "g");
    (void)ran("tab-group", key_of("b.txt", 0u), "g");
    TEST_ASSERT_EQUAL_INT(1, ran("group-fold", "g", EMBED_NULL));
    tabs_are("a(-g)b(-g)c");
    TEST_ASSERT_EQUAL_INT(1, ran("group-fold", "g", EMBED_NULL));
    tabs_are("a(g)b(g)c");
    TEST_ASSERT_EQUAL_INT(1, ran("group-fold", "g", "on"));
    TEST_ASSERT_EQUAL_INT(1, ran("group-fold", "g", "on"));
    tabs_are("a(-g)b(-g)c");
    // a tab that joins unfolds the group
    TEST_ASSERT_EQUAL_INT(1, ran("tab-group", key_of("c.txt", 0u), "g"));
    tabs_are("a(g)b(g)c(g)");
}

void test_a_group_takes_a_name_or_joins_the_group_that_has_it(void)
{
    tabs_opened();
    (void)ran("tab-group", key_of("a.txt", 0u), "g");
    TEST_ASSERT_EQUAL_INT(1, ran("group-rename", "g", "h"));
    tabs_are("a(h)bc");
    (void)ran("tab-group", key_of("c.txt", 0u), "k");
    TEST_ASSERT_EQUAL_INT(1, ran("group-rename", "k", "h"));
    tabs_are("a(h)c(h)b");
    TEST_ASSERT_EQUAL_INT(1, ran("group-ungroup", "h", EMBED_NULL));
    tabs_are("acb");
}

void test_the_tabs_of_a_group_close_together(void)
{
    tabs_opened();
    (void)ran("tab-group", key_of("a.txt", 0u), "g");
    (void)ran("tab-group", key_of("c.txt", 0u), "g");
    TEST_ASSERT_EQUAL_INT(1, ran("group-close", "g", EMBED_NULL));
    tabs_are("b");
}

// ---- the marks ----

void test_a_file_is_marked_by_its_word_or_on_display_and_a_refusal_says_why(void)
{
    const char *const named[1] = {"x.c"};
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-file", named, 1u));
    // no word and no file on display marks nothing; the call marks the file on display
    TEST_ASSERT_EQUAL_INT(1, marks_ran("tab-mark", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(1u, s_marks);
    tab_opened("y.txt");
    TEST_ASSERT_EQUAL_INT(1, marks_ran("tab-mark", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("y.txt", s_marked[1]);
    s_mark_refused = 1;
    s_mark_why = "no more marks";
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-file", named, 1u));
    TEST_ASSERT_EQUAL_STRING("no more marks", s_notice);
    s_mark_why = "";
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-file", named, 1u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.cannot-mark-file"), s_notice);
}

void test_a_mark_moves_up_or_goes_and_a_marked_file_opens_by_its_place(void)
{
    const char *const named[1] = {"x.c"};
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-up", named, 1u));
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-let-go", named, 1u));
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-up", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" up let-go", s_calls);
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-file", named, 1u));
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-1", EMBED_NULL, 0u));
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING("x.c", open->path);
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-9", EMBED_NULL, 0u));
    TEST_ASSERT_NULL(cli_view_opens_taken());
    // no place 0 or 10, and a name that is no command of the marks
    TEST_ASSERT_EQUAL_INT(-1, marks_ran("mark-0", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_INT(-1, marks_ran("mark-10", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_INT(-1, marks_ran("mark-a", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_INT(-1, marks_ran("mark", EMBED_NULL, 0u));
}

void test_the_marked_files_list_in_a_menu_and_none_says_so(void)
{
    TEST_ASSERT_EQUAL_INT(1, marks_ran("marked-files", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("marks.none"), s_notice);
    const char *const one[1] = {"x.c"};
    const char *const two[1] = {"y.c"};
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-file", one, 1u));
    TEST_ASSERT_EQUAL_INT(1, marks_ran("mark-file", two, 1u));
    TEST_ASSERT_EQUAL_INT(1, marks_ran("marked-files", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(CLI_TAB_WISH_MENU, cli_tab_commands_wish_taken());
    TEST_ASSERT_EQUAL_UINT(2u, menus_own_count());
    menus_close(&(MenusCfg){.level = 0u});
}
