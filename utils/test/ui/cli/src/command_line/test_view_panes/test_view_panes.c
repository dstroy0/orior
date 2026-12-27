// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view_panes.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/view_panes.c
//
// The source compiles here with a stand-in for the terminal, so that no case starts a shell. A tool shows in the part
// where it docks. One tool at a time is in the panel, and one tool at a time is in a window of its own
#include "includes/develop/terminal/terminal_tabs.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/view_layout.h"
#include "ui/cli/src/command_line/view_panes.h"
#include "ui/cli/src/preview/preview.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// whether the panel of the terminal is open
static int s_open;

static int terminal_given(const TerminalTabsCfg *args)
{
    TEST_ASSERT_EQUAL_STRING("toggle", args->name);
    s_open = !s_open;
    return 1;
}

static TerminalPanel panel_given(void)
{
    return (TerminalPanel){.open = s_open};
}

static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_notice, .src = args->text, .cap = EMBED_SIZEOF(s_notice)});
}

#define terminal_tabs_command terminal_given
#define terminal_tabs_panel panel_given
#define notice_post notice_given
#include "ui/cli/src/command_line/view_panes.c"
#undef terminal_tabs_command
#undef terminal_tabs_panel
#undef notice_post

void setUp(void)
{
    cli_unity_begun();
    cli_view_layout_begin();
    cli_view_panes_begin();
    s_open = 0;
    s_notice[0] = '\0';
}

void tearDown(void)
{
}

// the command `name` run with the words `first` and `second`, each EMBED_NULL for none. What the command gave, -1 where
// the module has no command of the name
static int ran(const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    int answer = -1;
    const unsigned int count = ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u);
    (void)cli_view_panes_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .now_ms = 1000ULL, .ran_out = &answer});
    return answer;
}

// the place of the tool `name`, as the state of the panes holds it
static int place(const char *name)
{
    return (int)EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = name);
}

static int shown(const char *name)
{
    return EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = (unsigned int)place(name));
}

void test_a_tool_shows_in_the_part_where_it_docks(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("edit-view", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(place("explorer"), cli_view_panes()->sides.displayed);
    TEST_ASSERT_TRUE(shown("explorer"));
    // the pane of the left side collapses and keeps its tool
    TEST_ASSERT_EQUAL_INT(1, ran("edit-view", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(place("explorer"), cli_view_panes()->sides.displayed);
    TEST_ASSERT_TRUE(cli_view_panes()->sides.collapsed);
    TEST_ASSERT_FALSE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(1, ran("run-view", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(place("run"), cli_view_panes()->sides.foot);
    TEST_ASSERT_EQUAL_INT(1, ran("run-view", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, cli_view_panes()->sides.foot);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_view_layout.setting, CliViewLayoutCfg, .key = "tool-dock.structure", .value = "right"));
    TEST_ASSERT_EQUAL_INT(1, ran("pane-open", "structure", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(place("structure"), cli_view_panes()->sides.right);
    TEST_ASSERT_EQUAL_INT(1, ran("pane-show", "structure", "off"));
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, cli_view_panes()->sides.right);
}

void test_the_terminal_and_a_tool_take_the_panel_from_each_other(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("pane-open", "terminal", EMBED_NULL));
    TEST_ASSERT_TRUE(s_open);
    TEST_ASSERT_TRUE(shown("terminal"));
    TEST_ASSERT_EQUAL_INT(1, ran("debug-view", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_FALSE(s_open);
    TEST_ASSERT_TRUE(shown("debug"));
    TEST_ASSERT_EQUAL_INT(1, ran("pane-open", "terminal", EMBED_NULL));
    TEST_ASSERT_TRUE(s_open);
    TEST_ASSERT_FALSE(shown("debug"));
}

void test_a_pane_opens_shows_or_hides_as_asked_and_stays_where_it_is_so(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("pane-open", "nowhere", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("view.tool-window-needed"), s_notice);
    TEST_ASSERT_EQUAL_INT(0, ran("pane-show", "more", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("pane-open", "explorer", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("pane-open", "explorer", EMBED_NULL));
    TEST_ASSERT_TRUE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(1, ran("pane-show", "explorer", "on"));
    TEST_ASSERT_TRUE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(1, ran("pane-show", "explorer", EMBED_NULL));
    TEST_ASSERT_FALSE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(1, ran("pane-show", "explorer", "off"));
    TEST_ASSERT_FALSE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(-1, ran("no-such-command", EMBED_NULL, EMBED_NULL));
}

void test_a_tool_floats_out_of_the_main_window_and_goes_back(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("pane-open", "explorer", EMBED_NULL));
    // with no word it is the tool on display
    TEST_ASSERT_EQUAL_INT(1, ran("float", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(place("explorer"), cli_view_panes()->floated);
    TEST_ASSERT_FALSE(shown("explorer"));
    // another tool takes the window, and the first goes back
    TEST_ASSERT_EQUAL_INT(1, ran("float", "jobs", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(place("runs"), cli_view_panes()->floated);
    TEST_ASSERT_TRUE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(1, ran("float", "jobs", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, cli_view_panes()->floated);
    // the panel of the terminal is open while the terminal floats, and stays open as it goes back
    TEST_ASSERT_EQUAL_INT(1, ran("float", "terminal", EMBED_NULL));
    TEST_ASSERT_TRUE(s_open);
    TEST_ASSERT_EQUAL_INT(1, ran("float", "terminal", EMBED_NULL));
    TEST_ASSERT_TRUE(s_open);
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, cli_view_panes()->floated);
    TEST_ASSERT_EQUAL_INT(0, ran("float", "nowhere", EMBED_NULL));
}

void test_the_column_of_the_definitions_turns(void)
{
    TEST_ASSERT_FALSE(cli_view_panes()->definitions);
    TEST_ASSERT_EQUAL_INT(1, ran("definitions", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(cli_view_panes()->definitions);
    TEST_ASSERT_EQUAL_INT(1, ran("definitions", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_FALSE(cli_view_panes()->definitions);
}

void test_a_part_floats_in_place_of_a_tool(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("float", "explorer", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("float", "work", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_FLOATED_WORK, cli_view_panes()->part);
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, cli_view_panes()->floated);
    TEST_ASSERT_TRUE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(1, ran("float", "preview", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_FLOATED_PREVIEW, cli_view_panes()->part);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = 1000ULL) != CLI_PREVIEW_OFF);
    TEST_ASSERT_EQUAL_INT(1, ran("float", "preview", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_FLOATED_TOOL, cli_view_panes()->part);
}

void test_a_tool_takes_the_whole_inside_and_gives_it_back(void)
{
    // no tool on display
    TEST_ASSERT_EQUAL_INT(0, ran("solo", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("solo", "explorer", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(FRAME_SOLO_SIDE, cli_view_panes()->solo);
    TEST_ASSERT_TRUE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(1, ran("solo", "explorer", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(FRAME_SOLO_OFF, cli_view_panes()->solo);
    TEST_ASSERT_TRUE(shown("explorer"));
    TEST_ASSERT_EQUAL_INT(1, ran("solo", "terminal", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(FRAME_SOLO_FOOT, cli_view_panes()->solo);
    TEST_ASSERT_TRUE(s_open);
    TEST_ASSERT_EQUAL_INT(1, ran("solo", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(FRAME_SOLO_OFF, cli_view_panes()->solo);
    // in a window of its own, while the main window minimizes
    TEST_ASSERT_EQUAL_INT(1, ran("solo", "explorer", "window"));
    TEST_ASSERT_EQUAL_INT(place("explorer"), cli_view_panes()->floated);
    TEST_ASSERT_EQUAL_UINT(1u, cli_view_panes()->minimized);
    TEST_ASSERT_EQUAL_INT(FRAME_SOLO_OFF, cli_view_panes()->solo);
    // and back from there into the whole inside
    TEST_ASSERT_EQUAL_INT(1, ran("solo", "explorer", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, cli_view_panes()->floated);
    TEST_ASSERT_EQUAL_INT(FRAME_SOLO_SIDE, cli_view_panes()->solo);
    TEST_ASSERT_TRUE(shown("explorer"));
}

void test_the_main_window_closes_or_goes_to_the_next_display_by_a_count(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("next-display", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("next-display", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(2u, cli_view_panes()->displays);
    TEST_ASSERT_EQUAL_UINT(0u, cli_view_panes()->closes);
    TEST_ASSERT_EQUAL_INT(1, ran("exit", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(1u, cli_view_panes()->closes);
    TEST_ASSERT_EQUAL_UINT(2u, cli_view_panes()->displays);
}

// the tool `name` docked at `dock`, as its setting gives it, and the panes moved to their docks
static void docked(const char *name, const char *dock)
{
    char key[LABEL_MAX_LEN];
    VerbaLinea line = {key, EMBED_SIZEOF(key), 0ULL};
    mmgr_line_put(&line, "tool-dock.");
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_layout.setting, CliViewLayoutCfg, .key = key, .value = dock));
    cli_view_panes_docked();
}

void test_a_pane_follows_its_dock_and_one_that_is_away_stays_away(void)
{
    const SidePanes *const sides = cli_view_panes_sides();
    TEST_ASSERT_EQUAL_INT(1, ran("pane-open", "explorer", EMBED_NULL));
    docked("explorer", "right");
    TEST_ASSERT_EQUAL_INT(place("explorer"), sides->right);
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, sides->displayed);
    docked("explorer", "bottom");
    TEST_ASSERT_EQUAL_INT(place("explorer"), sides->foot);
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, sides->right);
    docked("explorer", "left");
    TEST_ASSERT_EQUAL_INT(place("explorer"), sides->displayed);
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, sides->foot);
    TEST_ASSERT_FALSE(sides->collapsed);
    // a pane that gave its width back leaves the side, and shows in no other part
    TEST_ASSERT_EQUAL_INT(1, ran("pane-show", "explorer", "off"));
    TEST_ASSERT_TRUE(sides->collapsed);
    docked("explorer", "bottom");
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, sides->displayed);
    TEST_ASSERT_EQUAL_INT(SIDE_MENU_NONE, sides->foot);
    TEST_ASSERT_FALSE(sides->collapsed);
}
