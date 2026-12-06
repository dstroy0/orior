// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_window_tabs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/gui/src/window_tabs.c
//
// The window of the case is zeros, and no part of it draws. The file on display and its language are stand-ins that
// the case sets. The menus' items are records of the case
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/gui/src/window_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the window of the case
static GuiWindow s_window;
static GuiWindow *s_test_window = &s_window;

// the path of the file on display, NULL for none
static const char *s_displayed_path;

static int displayed_place_given(const GuiWindowCtx *args)
{
    if (s_displayed_path == NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = s_displayed_path, .cap = CLI_PATH_MAX_LEN});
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
static int language_given(const CliPluginsLanguagesPathCfg *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    const char *const language = same_end(args->path, length, ".http")  ? "http"
                                 : same_end(args->path, length, ".sql") ? "sql"
                                                                        : NULL;
    if (language != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = language, .cap = CLI_NAME_MAX_LEN});
    }
    return language != NULL;
}

static const CliPluginsLanguagesPathNs s_test_languages = {.language_for = language_given};

// the source compiled here, with the case's window, file on display and languages
#define g_window s_test_window
#define window_displayed_place displayed_place_given
#define cli_plugins_languages_path s_test_languages
#include "ui/gui/src/window_tabs.c"
#undef g_window
#undef window_displayed_place
#undef cli_plugins_languages_path

void setUp(void)
{
    cli_unity_begun();
    s_test_window = &s_window;
    s_displayed_path = NULL;
}

void tearDown(void)
{
}

// an item of the menus that needs `needs`
static CliItem item_needing(const char *needs)
{
    CliItem item;
    memor.set(&(MemoriaCfg){.dst = &item, .val = 0, .bytes = sizeof(item)});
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
    const CliItem item = item_needing("http");
    TEST_ASSERT_FALSE(window_item_disabled(&item));
}

void test_an_item_that_needs_sql_is_off_where_a_file_of_requests_shows(void)
{
    s_displayed_path = "api/a.http";
    const CliItem sql = item_needing("sql");
    TEST_ASSERT_TRUE(window_item_disabled(&sql));
    s_displayed_path = "db/q.sql";
    TEST_ASSERT_FALSE(window_item_disabled(&sql));
    const CliItem http = item_needing("http");
    TEST_ASSERT_TRUE(window_item_disabled(&http));
}

void test_an_item_that_needs_a_language_is_off_where_no_file_or_no_window_shows(void)
{
    const CliItem item = item_needing("http");
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    s_displayed_path = "notes.txt";
    TEST_ASSERT_TRUE(window_item_disabled(&item));
    s_displayed_path = "api/a.http";
    s_test_window = NULL;
    TEST_ASSERT_TRUE(window_item_disabled(&item));
}

void test_an_item_that_needs_nothing_stays_on_whatever_file_shows(void)
{
    const CliItem item = item_needing("");
    TEST_ASSERT_FALSE(window_item_disabled(&item));
    s_displayed_path = "db/q.sql";
    TEST_ASSERT_FALSE(window_item_disabled(&item));
}
