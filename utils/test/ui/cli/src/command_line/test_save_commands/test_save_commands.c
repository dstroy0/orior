// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_save_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/save_commands.c
//
// The views of a case are files in a tree of its own under build/, and a save writes them there. The formatter, the
// notebooks and Local History are stand-ins. Thus no case writes in the folder of the reader's own settings
#include "includes/base/system_calls/system_calls.h"
#include "includes/develop/editor/view.h"
#include "includes/platform/platform.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/save_commands.h"
#include "ui/cli/src/editor/history.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/editor/view_tidy.h"
#include "ui/cli/src/notebooks/notebook_cells.h"
#include "ui/cli/src/toolchains/format.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[256];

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

// the top of the tree, EMBED_NULL for none
static const char *s_root;

static const char *root_given(void)
{
    return s_root;
}

// the language of each file of the case, EMBED_NULL for none, and whether its formatter takes the text
static const char *s_language;
static int s_formats;

static int language_given(const CliFormatCfg *args)
{
    if (s_language == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id, .src = s_language, .cap = NAME_MAX_LEN});
    return 1;
}

static int program_given(const CliFormatLanguageCfg *args)
{
    (void)args;
    return 1;
}

static int format_given(const CliViewFormatCfg *args)
{
    (void)args;
    called("format");
    return s_formats;
}

// the text of the notebook of the case that its view does not hold yet, EMBED_NULL for none, and whether the model
// gives it
static const char *s_notebook;
static int s_notebook_gives;

static int dirty_given(const CliNotebookCellsSaveCfg *args)
{
    (void)args;
    return s_notebook != EMBED_NULL;
}

static int notebook_given(const CliNotebookCellsSaveCfg *args)
{
    if (s_notebook_gives)
    {
        args->each(
            &(EachTextLengthCfg){.context = args->context, .text = s_notebook, .length = CLI_UNITY_LENGTH(s_notebook)});
    }
    return s_notebook_gives;
}

// whether the disk refuses the write of a view
static int s_write_refused;

// How the next begin of a save on a worker answers, and then how it stands. Then the count of the writes on the thread
// of the view, and the call that the worker makes
static ViewSaveState s_begins;
static ViewSaveState s_stands;
static unsigned int s_writes;
static ViewSaveCfg s_begun;

static ViewSaveState begin_given(const ViewSaveCfg *args)
{
    s_begun = *args;
    if (s_begins == VIEW_SAVE_REFUSED)
    {
        mmgr_line_put(args->err_msg, "no room");
    }
    return s_begins;
}

static ViewSaveState state_given(const ViewSaveCfg *args)
{
    if (s_stands == VIEW_SAVE_REFUSED)
    {
        mmgr_line_put(args->err_msg, "disk full");
    }
    return s_stands;
}

static int write_given(const ViewSaveCfg *args)
{
    s_writes += 1u;
    return !s_write_refused && view_save(args);
}

// the file before the save and after it, as Local History gets them
static char s_history[128];

static int history_given(const CliHistoryBeforeCfg *args)
{
    VerbaLinea line = {s_history, EMBED_SIZEOF(s_history), 0ULL};
    mmgr_line_put_n(&line, args->before, args->before_size);
    mmgr_line_ch(&line, '|');
    mmgr_line_put_n(&line, args->text, args->size);
    (void)mmgr_line_finish(&line);
    return 1;
}

static const struct
{
    int (*language_get)(const CliFormatCfg *args);
} s_test_format = {language_given};
static const struct
{
    int (*program_get)(const CliFormatLanguageCfg *args);
} s_test_program = {program_given};
static const struct
{
    int (*format)(const CliViewFormatCfg *args);
} s_test_view_format = {format_given};
static const struct
{
    int (*dirty)(const CliNotebookCellsSaveCfg *args);
    int (*save)(const CliNotebookCellsSaveCfg *args);
} s_test_notebook = {dirty_given, notebook_given};
static const struct
{
    int (*save)(const ViewSaveCfg *args);
    ViewSaveState (*begin)(const ViewSaveCfg *args);
    ViewSaveState (*state)(const ViewSaveCfg *args);
} s_test_write = {write_given, begin_given, state_given};
static const struct
{
    int (*save)(const CliHistoryBeforeCfg *args);
} s_test_history = {history_given};

#define notice_post notice_given
#define command_line_root root_given
#define cli_format_table s_test_format
#define cli_format_language s_test_program
#define cli_view_format_table s_test_view_format
#define cli_notebook_cells_save s_test_notebook
#define view_save_table s_test_write
#define cli_history_before s_test_history
#include "ui/cli/src/command_line/save_commands.c"
#undef notice_post
#undef command_line_root
#undef cli_format_table
#undef cli_format_language
#undef cli_view_format_table
#undef cli_notebook_cells_save
#undef view_save_table
#undef cli_history_before

// ---- the fixture ----

static char s_tree[PATH_MAX_LEN];

static void views_ended(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

void setUp(void)
{
    cli_unity_begun();
    views_ended();
    cli_save_commands_edited(0ULL);
    cli_save_commands_begin();
    (void)cli_save_commands_saved_taken();
    s_language = EMBED_NULL;
    s_formats = 1;
    s_notebook = EMBED_NULL;
    s_notebook_gives = 1;
    s_write_refused = 0;
    s_begins = VIEW_SAVE_NONE;
    s_stands = VIEW_SAVE_DONE;
    cli_save_commands_ended();
    (void)cli_save_commands_saved_taken();
    s_writes = 0u;
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    s_history[0] = '\0';
    cli_unity_folder("build/save_tree", s_tree);
    s_root = s_tree;
}

void tearDown(void)
{
    views_ended();
}

// the file `name` of the tree made with `text` and opened, with an `x` typed before its text
static void edited(const char *name, const char *text)
{
    char why[ERR_MSG_MAX_LEN];
    char key[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, name, text);
    const int at = view_file_open(s_tree, name, 20u, 80u, EMBED_NULL, &err_msg);
    TEST_ASSERT_TRUE_MESSAGE(at >= 0, name);
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = (unsigned int)at, .key_out = key}));
    TEST_ASSERT_TRUE(EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                                .input = &(ViewInput){.type = VIEW_REPLACE, .text = "x", .length = 1ULL},
                                .err_msg = &err_msg));
}

// the file `name` of the tree holds `text`
static void file_holds(const char *name, const char *text)
{
    char full[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = name, .joined = full);
    unsigned char *const read = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                           .size_pointer = &size, .owner = g_view_owner);
    TEST_ASSERT_NOT_NULL_MESSAGE(read, name);
    CLI_TEST_ASSERT_TEXT(text, (const char *)read, size);
    g_platform_guard->buf_release(read, g_view_owner);
}

// what the command `name` gave, -1 where the module has no command of the name
static int ran(const char *name)
{
    int answer = -1;
    (void)cli_save_commands_command(&(CliViewCommandsCfg){.name = name, .root = s_root, .ran_out = &answer});
    return answer;
}

// ---- a file that another program changes ----

#define DISK_LINES 60000u
static char s_large[2u << 20u];

// the text of the large file: a line for each number, with `added` before the line 10 and `typed` before the line 500
static unsigned long long large_text(const char *added, const char *typed)
{
    VerbaLinea line = {s_large, EMBED_SIZEOF(s_large), 0ULL};
    for (unsigned int at = 0u; at < DISK_LINES; at += 1u)
    {
        mmgr_line_put(&line, (at == 10u) ? added : ((at == 500u) ? typed : ""));
        mmgr_line_put(&line, "the text of the line ");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_ch(&line, '\n');
    }
    return mmgr_line_finish(&line);
}

static void typed_at(unsigned long long row, const char *text)
{
    char why[ERR_MSG_MAX_LEN];
    char key[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                                .input = &(ViewInput){.type = VIEW_REPLACE,
                                                      .text = text,
                                                      .length = CLI_UNITY_LENGTH(text),
                                                      .from = {row, 0ULL},
                                                      .to = {row, 0ULL}},
                                .err_msg = &err_msg));
}

static void opened(const char *name, const char *text)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, name, text);
    TEST_ASSERT_TRUE(view_file_open(s_tree, name, 20u, 80u, EMBED_NULL, &err_msg) >= 0);
}

// another program writes `text` to the file `name`, past the tick of the clock that files have
static void disk_written(const char *name, const char *text)
{
    platform_paused(20u);
    cli_unity_file(s_tree, name, text);
}

// another program writes `text` to the file `name`, and the window steps after the watch reports it
static void disk_changed(const char *name, const char *text)
{
    disk_written(name, text);
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_save_commands_due_ms(1000ULL));
    cli_save_commands_disk_changed();
    TEST_ASSERT_EQUAL_UINT64(1000ULL, cli_save_commands_due_ms(1000ULL));
    cli_save_commands_step(1000ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_save_commands_due_ms(1000ULL));
}

static void view_text_is(const EachTextLengthCfg *args)
{
    CLI_TEST_ASSERT_TEXT((const char *)args->context, args->text, args->length);
}

// the first view has the text `text`, and whether that is the text of its file
static void view_holds(const char *text, int saved)
{
    char key[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = view_text_is,
                                .context = (void *)(embed_word)text));
    TEST_ASSERT_EQUAL_INT(!saved, EMBED_CALL(view_table.modified, ViewCfg, .key = key));
}

static void key_given(const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    char key[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_TRUE(EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                                .input = &(ViewInput){.type = EDITOR_VIEW_KEY, .name = name}, .err_msg = &err_msg));
}

void test_a_change_on_the_disk_shows_in_a_view_with_no_edit(void)
{
    opened("a.txt", "one\ntwo\nthree\n");
    disk_changed("a.txt", "one\r\n2\r\n2b\r\nthree\r\n");
    view_holds("one\n2\n2b\nthree\n", 1);
    TEST_ASSERT_TRUE(cli_save_commands_saved_taken());
    // the change is a step, and an undo of it is an edit
    key_given("undo");
    view_holds("one\ntwo\nthree\n", 0);
    TEST_ASSERT_EQUAL_STRING("", s_notice);
}

void test_a_change_on_the_disk_and_an_edit_not_saved_both_stay(void)
{
    opened("a.txt", "one\ntwo\nthree\nfour\n");
    typed_at(0ULL, "x\n");
    typed_at(3ULL, "y");
    view_holds("x\none\ntwo\nythree\nfour\n", 0);
    disk_changed("a.txt", "one\nnew\nnew\ntwo\nthree\nfour\n");
    view_holds("x\none\nnew\nnew\ntwo\nythree\nfour\n", 0);
    // a second change before a save, now at the end of the file
    disk_changed("a.txt", "one\nnew\nnew\ntwo\nthree\nfour\nfive\n");
    view_holds("x\none\nnew\nnew\ntwo\nythree\nfour\nfive\n", 0);
    Position cursor = {0ULL, 0ULL};
    char key[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    (void)view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor});
    TEST_ASSERT_EQUAL_UINT64(5ULL, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(1ULL, cursor.col);
    key_given("undo");
    key_given("undo");
    view_holds("one\nnew\nnew\ntwo\nthree\nfour\nfive\n", 1);
    key_given("redo");
    key_given("redo");
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("a.txt", "x\none\nnew\nnew\ntwo\nythree\nfour\nfive\n");
    // the watch reports the save too, and the view has that text
    cli_save_commands_disk_changed();
    cli_save_commands_step(1001ULL);
    view_holds("x\none\nnew\nnew\ntwo\nythree\nfour\nfive\n", 1);
    TEST_ASSERT_EQUAL_STRING("", s_notice);
}

void test_a_change_of_the_lines_that_an_edit_changed_stays_out(void)
{
    opened("a.txt", "one\ntwo\nthree\n");
    typed_at(1ULL, "x");
    disk_changed("a.txt", "one\n2\nthree\n");
    view_holds("one\nxtwo\nthree\n", 0);
    CLI_TEST_ASSERT_CONTAINS("a.txt", s_notice);
    // auto save does not write over the file, and the save of the reader does
    (void)save_changed(1, 0);
    file_holds("a.txt", "one\n2\nthree\n");
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("a.txt", "one\nxtwo\nthree\n");
}

void test_a_save_before_the_watch_reports_takes_the_change_or_stops(void)
{
    opened("a.txt", "one\ntwo\nthree\n");
    typed_at(2ULL, "x");
    disk_written("a.txt", "1\ntwo\nthree\n");
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("a.txt", "1\ntwo\nxthree\n");
    typed_at(0ULL, "y");
    disk_written("a.txt", "0\ntwo\nxthree\n");
    TEST_ASSERT_EQUAL_INT(0, ran("save"));
    file_holds("a.txt", "0\ntwo\nxthree\n");
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("a.txt", "y1\ntwo\nxthree\n");
}

// the copy of the file that the first edit of a paged text makes is whole
static void large_kept(void)
{
    char key[NAME_MAX_LEN];
    char full[PATH_MAX_LEN];
    CliPagesDifference difference;
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "large.txt", .joined = full);
    TEST_ASSERT_TRUE(cli_pages_difference(
        &(CliPagesDifferenceCfg){.key = key, .path = full, .difference = &difference, .owner = g_checks_owner}));
    g_platform_guard->buf_release(difference.text, g_checks_owner);
}

static void large_opened(void)
{
    char key[NAME_MAX_LEN];
    (void)large_text("", "");
    opened("large.txt", s_large);
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    unsigned long long lines = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages.whole, CliPagesCfg, .key = key, .lines = &lines));
}

void test_a_paged_text_with_an_edit_takes_a_change_on_the_disk(void)
{
    large_opened();
    typed_at(500ULL, "x");
    large_kept();
    (void)large_text("new\nnew\n", "");
    disk_changed("large.txt", s_large);
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    (void)large_text("new\nnew\n", "x");
    file_holds("large.txt", s_large);
    // and one that takes lines out, after an edit of the text as saved
    typed_at(0ULL, "");
    typed_at(502ULL, "y");
    large_kept();
    (void)large_text("", "x");
    disk_changed("large.txt", s_large);
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    (void)large_text("", "yx");
    file_holds("large.txt", s_large);
}

void test_a_paged_text_with_no_edit_reads_the_file_again(void)
{
    large_opened();
    (void)large_text("new\nnew\n", "");
    disk_changed("large.txt", s_large);
    char key[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = 0u, .key_out = key}));
    TEST_ASSERT_FALSE(EMBED_CALL(view_table.modified, ViewCfg, .key = key));
    unsigned long long lines = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages.whole, CliPagesCfg, .key = key, .lines = &lines));
    typed_at(502ULL, "x");
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    (void)large_text("new\nnew\n", "x");
    file_holds("large.txt", s_large);
}

// ---- a save on a worker ----

void test_a_save_on_a_worker_is_told_at_its_end_by_a_later_step(void)
{
    edited("a.txt", "a\n");
    s_begins = VIEW_SAVE_GOES_ON;
    s_stands = VIEW_SAVE_GOES_ON;
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    TEST_ASSERT_EQUAL_UINT(0u, s_writes);
    (void)cli_save_commands_saved_taken();
    // the window wakes for it while it goes on, and no step tells an end
    TEST_ASSERT_TRUE(cli_save_commands_due_ms(1000ULL) > 1000ULL);
    cli_save_commands_step(1000ULL);
    TEST_ASSERT_FALSE(cli_save_commands_saved_taken());
    s_stands = VIEW_SAVE_DONE;
    cli_save_commands_step(1015ULL);
    TEST_ASSERT_TRUE(cli_save_commands_saved_taken());
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_save_commands_due_ms(1015ULL));
    cli_save_commands_step(1030ULL);
    TEST_ASSERT_FALSE(cli_save_commands_saved_taken());
    TEST_ASSERT_EQUAL_STRING("", s_notice);
}

void test_the_worker_gives_local_history_the_file_and_the_new_file(void)
{
    char file[PATH_MAX_LEN];
    char beside[PATH_MAX_LEN];
    edited("a.txt", "a\n");
    cli_unity_file(s_tree, "beside.txt", "xa\n");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "a.txt", .joined = file);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "beside.txt", .joined = beside);
    s_begins = VIEW_SAVE_GOES_ON;
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    TEST_ASSERT_NOT_NULL(s_begun.written);
    s_begun.written(&(ViewWrittenCfg){.file = file, .adjacent = beside, .context = s_begun.context});
    TEST_ASSERT_EQUAL_STRING("a\n|xa\n", s_history);
}

void test_a_save_on_a_worker_that_the_disk_refuses_gives_a_notice(void)
{
    edited("a.txt", "a\n");
    s_begins = VIEW_SAVE_GOES_ON;
    s_stands = VIEW_SAVE_REFUSED;
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    cli_save_commands_step(1000ULL);
    CLI_TEST_ASSERT_CONTAINS("disk full", s_notice);
    // a save that does not begin gives its notice at once
    s_notice[0] = '\0';
    s_begins = VIEW_SAVE_REFUSED;
    TEST_ASSERT_EQUAL_INT(0, ran("save"));
    CLI_TEST_ASSERT_CONTAINS("no room", s_notice);
}

void test_a_command_that_reads_the_files_has_each_text_written_as_it_returns(void)
{
    edited("a.txt", "a\n");
    s_begins = VIEW_SAVE_GOES_ON;
    TEST_ASSERT_TRUE(cli_save_commands_all(0));
    TEST_ASSERT_EQUAL_UINT(1u, s_writes);
    file_holds("a.txt", "xa\n");
}

// ---- the saves ----

void test_save_writes_the_view_on_display_and_local_history_gets_both_texts(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("save"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_notice);
    edited("a.txt", "one\n");
    edited("b.txt", "two\n");
    TEST_ASSERT_FALSE(cli_save_commands_saved_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("b.txt", "xtwo\n");
    file_holds("a.txt", "one\n");
    TEST_ASSERT_EQUAL_STRING("two\n|xtwo\n", s_history);
    TEST_ASSERT_TRUE(cli_save_commands_saved_taken());
    TEST_ASSERT_FALSE(cli_save_commands_saved_taken());
    TEST_ASSERT_EQUAL_INT(-1, ran("open-file"));
}

void test_save_all_writes_each_changed_view_and_a_refused_write_says_so(void)
{
    edited("a.txt", "one\n");
    edited("b.txt", "two\n");
    s_write_refused = 1;
    TEST_ASSERT_EQUAL_INT(0, ran("save-all"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.cannot-save-file"), s_notice);
    file_holds("a.txt", "one\n");
    s_write_refused = 0;
    TEST_ASSERT_EQUAL_INT(1, ran("save-all"));
    file_holds("a.txt", "xone\n");
    file_holds("b.txt", "xtwo\n");
    // with nothing changed there is nothing to save
    (void)cli_save_commands_saved_taken();
    TEST_ASSERT_EQUAL_INT(1, ran("save-all"));
    TEST_ASSERT_FALSE(cli_save_commands_saved_taken());
    // no tree, no file to write
    s_root = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    TEST_ASSERT_FALSE(cli_save_commands_saved_taken());
}

void test_a_save_makes_the_text_ready_as_the_settings_ask(void)
{
    TEST_ASSERT_TRUE(cli_save_commands_setting("trim", "true"));
    TEST_ASSERT_TRUE(cli_save_commands_setting("final-newline", "on"));
    TEST_ASSERT_TRUE(cli_save_commands_setting("format-on-save", "true"));
    edited("a.txt", "one  \ntwo");
    // no formatter takes a file of no language
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("a.txt", "xone\ntwo\n");
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // two spaces at the end of a line of Markdown stay
    s_language = "markdown";
    edited("b.md", "one  \ntwo");
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("b.md", "xone  \ntwo\n");
    TEST_ASSERT_EQUAL_STRING(" format", s_calls);
    // a formatter that refuses does not stop the save
    s_formats = 0;
    edited("c.md", "one\n");
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("c.md", "xone\n");
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-notice.cannot-format"), s_notice);
}

void test_the_text_of_a_notebook_goes_into_its_view_before_the_save(void)
{
    edited("a.ipynb", "one\ntwo\n");
    s_notebook = "{}\n";
    s_notebook_gives = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("save"));
    file_holds("a.ipynb", "one\ntwo\n");
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    s_notebook_gives = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("save"));
    file_holds("a.ipynb", "{}\n");
}

// ---- auto save ----

void test_a_setting_applies_by_its_key_and_the_rest_reads_whole_seconds(void)
{
    const CliSaveSettings *const settings = cli_save_commands_settings();
    TEST_ASSERT_EQUAL_UINT64(CLI_SAVE_REST_MS, settings->autosave_ms);
    TEST_ASSERT_TRUE(cli_save_commands_setting("auto-save-delay", "3"));
    TEST_ASSERT_EQUAL_UINT64(3000ULL, settings->autosave_ms);
    static const char *const s_rests[5] = {"", "0", "3x", "4294967296", EMBED_NULL};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        TEST_ASSERT_TRUE(cli_save_commands_setting("auto-save-delay", "3"));
        TEST_ASSERT_TRUE(cli_save_commands_setting("auto-save-delay", s_rests[at]));
        TEST_ASSERT_EQUAL_UINT64(CLI_SAVE_REST_MS, settings->autosave_ms);
    }
    TEST_ASSERT_TRUE(cli_save_commands_setting("autosave", "true"));
    TEST_ASSERT_TRUE(settings->autosave);
    TEST_ASSERT_TRUE(cli_save_commands_setting("autosave", EMBED_NULL));
    TEST_ASSERT_FALSE(settings->autosave);
    TEST_ASSERT_FALSE(cli_save_commands_setting("sticky", "true"));
}

void test_auto_save_writes_the_text_as_it_is_once_the_edits_rest(void)
{
    TEST_ASSERT_TRUE(cli_save_commands_setting("trim", "true"));
    edited("a.txt", "one  \n");
    cli_save_commands_edited(5000ULL);
    // auto save is off
    cli_save_commands_step(9000ULL);
    cli_save_commands_left();
    file_holds("a.txt", "one  \n");
    TEST_ASSERT_TRUE(cli_save_commands_setting("autosave", "true"));
    cli_save_commands_step(5999ULL);
    file_holds("a.txt", "one  \n");
    cli_save_commands_step(6000ULL);
    file_holds("a.txt", "xone  \n");
    // the reader leaves the window before the rest is over
    edited("b.txt", "two\n");
    cli_save_commands_edited(7000ULL);
    cli_save_commands_left();
    file_holds("b.txt", "xtwo\n");
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_save_commands_settings()->edited_ms);
}
