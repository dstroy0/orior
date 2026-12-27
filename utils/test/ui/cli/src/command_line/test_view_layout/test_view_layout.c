// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view_layout.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/view_layout.c
//
// A command moves a tool's dock, hides its icon, or moves an item of the status bar. Each change goes into the
// settings, and the settings read back into the same layout
#include "includes/base/system_calls/query_internal.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/saved_setting.h"
#include "ui/cli/src/command_line/view_layout.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_home[PATH_MAX_LEN];

// the command `name` run with the words `first` and `second`, each EMBED_NULL for none: whether it ran
static int commanded(const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    const unsigned int count = ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u);
    int ran = -1;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_commands.command, CliViewCommandsCfg, .name = name, .words = words,
                                .count = count, .root = s_home, .ran_out = &ran));
    return ran;
}

// the place of the tool named `name`
static unsigned int tool_at(const char *name)
{
    return EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = name);
}

// the status bar's layout read again from the suite's folder
static void status_read(void)
{
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_home, .owner = g_view_owner});
    EMBED_CALL(cli_view_layout.status_read, CliViewLayoutCfg, .entries = &entries);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

void setUp(void)
{
    cli_unity_begun();
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(command_line_commands.read, CommandsCfg, .err_msg = &err_msg));
    // each setting goes in a folder of the suite
    cli_unity_folder("view_layout_home", s_home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = s_home));
    cli_view_layout_begin();
    EMBED_CALL(cli_view_commands.person, CliViewCommandsCfg, .on = 0);
    TEST_ASSERT_EQUAL_INT(1, commanded("status-reset", EMBED_NULL, EMBED_NULL));
}

void tearDown(void)
{
}

void test_a_tool_docks_where_its_command_says(void)
{
    const unsigned int git = tool_at("git");
    TEST_ASSERT_TRUE(git < cli_view_tools_count);
    TEST_ASSERT_EQUAL_UINT(TOOL_DOCK_LEFT, EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg, .at = git));
    TEST_ASSERT_EQUAL_INT(1, commanded("tool-dock", "git", "right"));
    TEST_ASSERT_EQUAL_UINT(TOOL_DOCK_RIGHT, EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg, .at = git));
    char key[NAME_MAX_LEN];
    char value[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(saved_setting.taken, SavedSettingCfg, .key_out = key, .value_out = value));
    TEST_ASSERT_EQUAL_STRING("tool-dock.git", key);
    TEST_ASSERT_EQUAL_STRING("right", value);
    // the setting reads back into the dock, and a word that names no dock gives the tool its own
    cli_view_layout_begin();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_layout.setting, CliViewLayoutCfg, .key = key, .value = value));
    TEST_ASSERT_EQUAL_UINT(TOOL_DOCK_RIGHT, EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg, .at = git));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_layout.setting, CliViewLayoutCfg, .key = key, .value = "nowhere"));
    TEST_ASSERT_EQUAL_UINT(TOOL_DOCK_LEFT, EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg, .at = git));
}

void test_a_dock_refuses_a_tool_with_no_pane_and_a_word_that_is_no_dock(void)
{
    TEST_ASSERT_EQUAL_INT(0, commanded("tool-dock", "nowhere", "left"));
    TEST_ASSERT_EQUAL_INT(0, commanded("tool-dock", "terminal", "left"));
    TEST_ASSERT_EQUAL_INT(0, commanded("tool-dock", "more", "left"));
    TEST_ASSERT_EQUAL_INT(0, commanded("tool-dock", "git", "up"));
    TEST_ASSERT_EQUAL_INT(0, commanded("tool-dock", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(TOOL_DOCK_LEFT, EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg, .at = tool_at("git")));
}

void test_an_icon_hides_and_shows(void)
{
    const unsigned int bit = 1u << tool_at("runs");
    TEST_ASSERT_EQUAL_UINT(0u, cli_view_layout_hidden());
    TEST_ASSERT_EQUAL_INT(1, commanded("strip-icon", "runs", "off"));
    TEST_ASSERT_EQUAL_HEX32(bit, cli_view_layout_hidden());
    TEST_ASSERT_EQUAL_INT(1, commanded("strip-icon", "runs", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, cli_view_layout_hidden());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_layout.setting, CliViewLayoutCfg, .key = "strip-icon.runs", .value = "false"));
    TEST_ASSERT_EQUAL_HEX32(bit, cli_view_layout_hidden());
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_layout.setting, CliViewLayoutCfg, .key = "zoom", .value = "100"));
    TEST_ASSERT_EQUAL_INT(0, commanded("strip-icon", "nowhere", EMBED_NULL));
}

void test_the_status_bar_reads_back_as_it_was_saved(void)
{
    // the lock is the first from the right, and a move to the left puts it second
    TEST_ASSERT_EQUAL_INT(1, commanded("status-move", "lock", "left"));
    TEST_ASSERT_EQUAL_INT(1, commanded("status-show", "memory", "off"));
    const CliStatusLayout moved = *cli_view_layout_status();
    TEST_ASSERT_EQUAL_UINT8(1u, moved.order[0]);
    TEST_ASSERT_EQUAL_UINT8(0u, moved.order[1]);
    TEST_ASSERT_EQUAL_HEX32(1u << 7u, moved.hidden);
    // the item at the left end has no place further to the left
    TEST_ASSERT_EQUAL_INT(1, commanded("status-move", "plugins", "left"));
    TEST_ASSERT_EQUAL_UINT8(8u, cli_view_layout_status()->order[8]);
    EMBED_CALL(saved_setting.save, SavedSettingCfg, .key = "status.order", .value = "focus lock focus no");
    status_read();
    // the items that the order names go first, each once, and the rest follow
    static const unsigned char s_order[CLI_STATUS_ITEMS] = {6u, 0u, 1u, 2u, 3u, 4u, 5u, 7u, 8u};
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_order, cli_view_layout_status()->order, CLI_STATUS_ITEMS);
    TEST_ASSERT_EQUAL_HEX32(1u << 7u, cli_view_layout_status()->hidden);
    TEST_ASSERT_EQUAL_INT(0, commanded("status-move", "lock", "up"));
    TEST_ASSERT_EQUAL_INT(0, commanded("status-show", "nothing-here", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, commanded("status-reset", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT8(0u, cli_view_layout_status()->order[0]);
    TEST_ASSERT_EQUAL_UINT(0u, cli_view_layout_status()->hidden);
}
