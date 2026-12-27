// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_window_tabs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/gui/src/window_item_states.c
//
// The window of the case is zeros, and no part of it draws. The file on display and its language are stand-ins that
// the case sets. The menus' items are records of the case
#include "includes/program/command_line/commands.h"
#include "includes/program/plugins/plugins.h"
#include "ui/cli/src/editor/document_changes.h"
#include "ui/gui/src/gui_frames.h"
#include "ui/gui/src/gui_work.h"
#include "ui/gui/src/window_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the window of the case
static WindowWindow s_window;
static const WindowWindow *s_test_window = &s_window;

static const WindowWindow *window_read_given(void)
{
    return s_test_window;
}

// the path of the file on display, EMBED_NULL for none
static const char *s_displayed_path;

static int displayed_place_given(const GuiWindowCtx *args)
{
    if (s_displayed_path == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = s_displayed_path, .cap = PATH_MAX_LEN});
    *args->row_out = 0ULL;
    return 1;
}

// whether the `length` bytes at `path` end with `end`
static int same_end(const char *path, unsigned long long length, const char *end)
{
    const unsigned long long size = CLI_UNITY_LENGTH(end);
    return (length >= size) &&
           cellul.eq(
               &(CatenaFinitaCfg){.src = path + length - size, .cap = size + 1u, .other = end, .other_cap = size + 1u});
}

// a file's language by the end of its name: .http is requests and .sql is SQL, and any other has none
static int language_given(const PluginsLanguagesPathCfg *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    const char *const language = same_end(args->path, length, ".http")  ? "http"
                                 : same_end(args->path, length, ".sql") ? "sql"
                                                                        : EMBED_NULL;
    if (language != EMBED_NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = language, .cap = NAME_MAX_LEN});
    }
    return language != EMBED_NULL;
}

static const PluginsLanguagesPathNs s_test_languages = {.language_for = language_given};

// the key of the view on display, EMBED_NULL for none, and the count of its changes against the last commit
static const char *s_key_given;
static unsigned int s_change_count;

static const char *displayed_key_given(void)
{
    return s_key_given;
}

static const GuiFramesNs s_test_frames = {.displayed_key = displayed_key_given};

static int changes_given(const CliChangeCfg *args)
{
    *args->count_out = s_change_count;
    return s_change_count != 0u;
}

static const CliDocumentChangeNs s_test_changes = {.find = changes_given};

// no view of the case has an edit it did not save
static int tab_changed_given(const char *key)
{
    (void)key;
    return 0;
}

// the source compiled here, with the case's window, file on display, languages and changes
// the macro recorded last
static const char *s_macro = "";

static const char *macro_text_given(void)
{
    return s_macro;
}

#define cli_macro_commands_text macro_text_given
#define window_own_read window_read_given
#define gui_frames s_test_frames
// A stand-in of a function of the window has the name of that function. The macro gives the function of the source
// another name. A call of the source has its function in parentheses, and thus it reaches the stand-in
static int(window_displayed_place)(const GuiWindowCtx *args);

#define window_displayed_place(args_) window_displayed_place_source(args_)
#define cli_tab_commands_changed tab_changed_given
#define plugins_languages_path s_test_languages
#define cli_document_change s_test_changes
#undef EMBED_CALL
#define EMBED_CALL(entry_, ArgsType_, ...) (entry_)(&(ArgsType_){__VA_ARGS__})
#include "ui/gui/src/window_item_states.c"
#undef window_own_read
#undef gui_frames
#undef cli_macro_commands_text
#undef window_displayed_place
#undef cli_tab_commands_changed
#undef plugins_languages_path
#undef cli_document_change
#undef EMBED_CALL
#define EMBED_CALL(entry_, ArgsType_, ...) entry_(&(ArgsType_){__VA_ARGS__})

static int window_displayed_place(const GuiWindowCtx *args)
{
    return displayed_place_given(args);
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_window, .val = 0, .bytes = EMBED_SIZEOF(s_window)});
    s_test_window = &s_window;
    s_displayed_path = EMBED_NULL;
    s_key_given = EMBED_NULL;
    s_change_count = 0u;
}

void tearDown(void)
{
}

// an item of the menus that needs `needs`
static CommandLineItem item_needing(const char *needs)
{
    CommandLineItem item;
    memor.set(&(MemoriaCfg){.dst = &item, .val = 0, .bytes = EMBED_SIZEOF(item)});
    item.label = "";
    item.command = "";
    item.keys = "";
    item.args = "";
    item.needs = needs;
    item.checks = "";
    return item;
}

// ---- the cases ----

void test_an_item_that_needs_requests_is_on_where_a_file_of_requests_shows(void)
{
    s_displayed_path = "api/a.http";
    const CommandLineItem item = item_needing("http");
    TEST_ASSERT_FALSE(window_item_disabled(&item));
}

void test_an_item_that_needs_sql_is_off_where_a_file_of_requests_shows(void)
{
    s_displayed_path = "api/a.http";
    const CommandLineItem sql = item_needing("sql");
    TEST_ASSERT_TRUE(window_item_disabled(&sql));
    s_displayed_path = "db/q.sql";
    TEST_ASSERT_FALSE(window_item_disabled(&sql));
    const CommandLineItem http = item_needing("http");
    TEST_ASSERT_TRUE(window_item_disabled(&http));
}

void test_an_item_that_needs_a_language_is_off_where_no_file_or_no_window_shows(void)
{
    const CommandLineItem item = item_needing("http");
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    s_displayed_path = "notes.txt";
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    s_displayed_path = "api/a.http";
    s_test_window = EMBED_NULL;
    TEST_ASSERT_TRUE(window_item_disabled(&item));
}

void test_an_item_that_needs_a_file_is_on_where_a_file_shows(void)
{
    const CommandLineItem item = item_needing("text");
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    s_displayed_path = "notes.txt";
    TEST_ASSERT_FALSE(window_item_disabled(&item));
    s_test_window = EMBED_NULL;
    TEST_ASSERT_TRUE(window_item_disabled(&item));
}

void test_an_item_that_needs_changes_is_on_where_the_view_on_display_has_changes(void)
{
    const CommandLineItem item = item_needing("changes");
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    s_key_given = "notes.txt";
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    s_change_count = 2u;
    TEST_ASSERT_FALSE(window_item_disabled(&item));
}

void test_an_item_that_needs_changes_is_on_where_a_diff_or_merge_view_is_over_the_editor(void)
{
    const CommandLineItem item = item_needing("changes");
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    gui_work_view()->open = gui_diffview_work_table();
    TEST_ASSERT_FALSE(window_item_disabled(&item));
    gui_work_view()->open = gui_mergeview_work_table();
    TEST_ASSERT_FALSE(window_item_disabled(&item));
    gui_work_view()->open = EMBED_NULL;
    TEST_ASSERT_TRUE(window_item_disabled(&item));
}

void test_an_item_that_needs_a_compare_is_on_only_where_a_diff_or_merge_view_is_over_the_editor(void)
{
    const CommandLineItem item = item_needing("compares");
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    gui_work_view()->open = gui_diffview_work_table();
    TEST_ASSERT_FALSE(window_item_disabled(&item));
    gui_work_view()->open = gui_mergeview_work_table();
    TEST_ASSERT_FALSE(window_item_disabled(&item));
    gui_work_view()->open = EMBED_NULL;
    TEST_ASSERT_TRUE(window_item_disabled(&item));
}

void test_an_item_that_needs_a_macro_is_on_where_a_macro_is_recorded(void)
{
    const CommandLineItem item = item_needing("macro");
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    s_macro = "key Enter\n";
    TEST_ASSERT_FALSE(window_item_disabled(&item));
    s_macro = "";
    TEST_ASSERT_TRUE(window_item_disabled(&item));
}

void test_an_item_that_needs_nothing_stays_on_whatever_file_shows(void)
{
    const CommandLineItem item = item_needing("");
    TEST_ASSERT_FALSE(window_item_disabled(&item));
    s_displayed_path = "db/q.sql";
    TEST_ASSERT_FALSE(window_item_disabled(&item));
}
