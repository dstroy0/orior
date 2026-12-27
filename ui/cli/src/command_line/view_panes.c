// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_panes.c: the state of the panes and the commands that change it. A tool shows in the part where it docks: the
// side at the left, the panel at the foot, or the side at the right. The terminal keeps its own state of open
#include "view_panes.h"

#include "../preview/preview.h"
#include "view_layout.h"

#include "../../../../includes/develop/terminal/terminal_tabs.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/window/frame.h"

#define PANES_NONE {SIDE_MENU_NONE, SIDE_MENU_NONE, SIDE_MENU_NONE, 0}

static CliViewPanes s_panes = {.sides = PANES_NONE, .floated = SIDE_MENU_NONE};

// whether `one` reads `other` whole
static int panes_is(const char *one, const char *other)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = LABEL_MAX_LEN});
}

// the place of the tool named `name`, cli_view_tools_count where no tool has the name. `jobs` names the Runs tool too
static unsigned int panes_named(const char *name)
{
    return EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = panes_is(name, "jobs") ? "runs" : name);
}

// whether the tool `at` is the terminal
static int panes_terminal(unsigned int at)
{
    return (at < cli_view_tools_count) && panes_is(cli_view_tools[at].name, "terminal");
}

static unsigned int panes_dock(unsigned int at)
{
    return EMBED_CALL(cli_view_layout.dock, CliViewLayoutCfg, .at = at);
}

// the panel of the terminal opened, or closed where it is open
static void panes_terminal_turn(void)
{
    (void)terminal_tabs_command(&(TerminalTabsCfg){.name = "toggle", .words = EMBED_NULL, .count = 0u});
}

// 0, for the command that failed as its word names no tool with a pane, with a notice that says so
static int panes_no_tool(void)
{
    notice_post(&(NoticesCfg){.text = command_line_message("view.tool-window-needed"), .failed = 1});
    return 0;
}

void cli_view_panes_begin(void)
{
    s_panes = (CliViewPanes){.sides = PANES_NONE, .floated = SIDE_MENU_NONE};
}

const CliViewPanes *cli_view_panes(void)
{
    return &s_panes;
}

SidePanes *cli_view_panes_sides(void)
{
    return &s_panes.sides;
}

int cli_view_panes_shown(const CliViewPanesCfg *args)
{
    if (args->at >= cli_view_tools_count)
    {
        return 0;
    }
    if (panes_terminal(args->at))
    {
        return terminal_tabs_panel().open;
    }
    // the tools are fewer than an int counts
    const int at = (int)args->at;
    return (s_panes.sides.foot == at) || (s_panes.sides.right == at) ||
           ((s_panes.sides.displayed == at) && !s_panes.sides.collapsed);
}

void cli_view_panes_turn(const CliViewPanesCfg *args)
{
    // each tool has a pane but the one that opens a menu
    if ((args->at >= cli_view_tools_count) || cli_view_tools[args->at].menu)
    {
        return;
    }
    SidePanes *const sides = &s_panes.sides;
    if (panes_terminal(args->at))
    {
        sides->foot = SIDE_MENU_NONE;
        panes_terminal_turn();
        return;
    }
    // the tools are fewer than an int counts
    const int at = (int)args->at;
    const unsigned int dock = panes_dock(args->at);
    if (dock == TOOL_DOCK_RIGHT)
    {
        sides->right = (sides->right == at) ? SIDE_MENU_NONE : at;
        return;
    }
    if (dock == TOOL_DOCK_BOTTOM)
    {
        sides->foot = (sides->foot == at) ? SIDE_MENU_NONE : at;
        // one tool at a time is in the panel
        if ((sides->foot != SIDE_MENU_NONE) && terminal_tabs_panel().open)
        {
            panes_terminal_turn();
        }
        return;
    }
    // a pane of the left side collapses where it shows, and keeps its tool
    sides->collapsed = (sides->displayed == at) && !sides->collapsed;
    sides->displayed = at;
}

void cli_view_panes_docked(void)
{
    SidePanes *const sides = &s_panes.sides;
    // the tools of the parts are among the tools
    const int left = sides->displayed;
    const int foot = sides->foot;
    const int right = sides->right;
    if ((left != SIDE_MENU_NONE) && (panes_dock((unsigned int)left) != TOOL_DOCK_LEFT))
    {
        const int shown = !sides->collapsed;
        sides->displayed = SIDE_MENU_NONE;
        sides->collapsed = 0;
        if (shown)
        {
            EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = (unsigned int)left);
        }
    }
    if ((foot != SIDE_MENU_NONE) && (panes_dock((unsigned int)foot) != TOOL_DOCK_BOTTOM))
    {
        sides->foot = (sides->foot == foot) ? SIDE_MENU_NONE : sides->foot;
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = (unsigned int)foot);
    }
    if ((right != SIDE_MENU_NONE) && (panes_dock((unsigned int)right) != TOOL_DOCK_RIGHT))
    {
        sides->right = (sides->right == right) ? SIDE_MENU_NONE : sides->right;
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = (unsigned int)right);
    }
}

void cli_view_panes_footed(const char *name)
{
    unsigned int at = 0u;
    while ((at < cli_view_tools_count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = cli_view_tools[at].name, .other = name, .cap = LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    // the tools are fewer than an int counts
    if ((at < cli_view_tools_count) && (s_panes.sides.foot != (int)at))
    {
        cli_view_panes_turn(&(CliViewPanesCfg){.at = at});
    }
}

void cli_view_panes_float(const CliViewPanesCfg *args)
{
    const int before = s_panes.floated;
    const int terminal_before = (before != SIDE_MENU_NONE) && panes_terminal((unsigned int)before);
    const int terminal = panes_terminal(args->at);
    // the panel of the terminal stays open while the terminal floats, and another tool leaves the main window
    if ((args->at < cli_view_tools_count) &&
        (terminal != EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = args->at)))
    {
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = args->at);
    }
    // the tools' count is far inside what an int represents
    const int at = (args->at < cli_view_tools_count) ? (int)args->at : SIDE_MENU_NONE;
    s_panes.floated = at;
    s_panes.part = CLI_VIEW_FLOATED_TOOL;
    // the tool that floated before goes back to the main window
    if ((before != SIDE_MENU_NONE) && (before != at) && !terminal_before &&
        !EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = (unsigned int)before))
    {
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = (unsigned int)before);
    }
}

void cli_view_panes_part(const CliViewPanesCfg *args)
{
    if (s_panes.floated != SIDE_MENU_NONE)
    {
        EMBED_CALL(cli_view_panes_table.float_tool, CliViewPanesCfg, .at = cli_view_tools_count);
    }
    // a preview that is off shows beside the text as it floats, and so it shows there again as it goes back
    if ((args->part == CLI_VIEW_FLOATED_PREVIEW) &&
        (EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = args->now_ms) == CLI_PREVIEW_OFF))
    {
        EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    }
    s_panes.part = args->part;
}

// The tool of a command with no word. It is that of the left side where it shows, else that of the panel, which can be
// the terminal. cli_view_tools_count where neither has one
static unsigned int panes_on_display(void)
{
    // a tool on display is among the tools
    if ((s_panes.sides.displayed != SIDE_MENU_NONE) && !s_panes.sides.collapsed)
    {
        return (unsigned int)s_panes.sides.displayed;
    }
    if (s_panes.sides.foot != SIDE_MENU_NONE)
    {
        return (unsigned int)s_panes.sides.foot;
    }
    return terminal_tabs_panel().open ? panes_named("terminal") : cli_view_tools_count;
}

// View, Show Only a Tool Window. The tool takes the whole inside, and the editor gets no room. The command again for
// the same tool, or with no word, gives the editor its room back.
//
// With the word `window`, the tool floats in a window of its own, and the main window minimizes
static int panes_solo(const CliViewCommandsCfg *args)
{
    const int first = (args->count != 0u) && panes_is(args->words[0], "window");
    const int alone = first || ((args->count > 1u) && panes_is(args->words[1], "window"));
    const int worded = (args->count != 0u) && !first;
    if (!alone && !worded && (s_panes.solo != FRAME_SOLO_OFF))
    {
        s_panes.solo = FRAME_SOLO_OFF;
        return 1;
    }
    const unsigned int at = worded ? panes_named(args->words[0]) : panes_on_display();
    if ((at == cli_view_tools_count) || cli_view_tools[at].menu)
    {
        return panes_no_tool();
    }
    const unsigned int dock = panes_dock(at);
    const int foot = (dock == TOOL_DOCK_RIGHT) ? FRAME_SOLO_RIGHT : FRAME_SOLO_FOOT;
    const int region = (dock == TOOL_DOCK_LEFT) ? FRAME_SOLO_SIDE : foot;
    // the tools' count is far inside what an int represents
    const int floated = s_panes.floated == (int)at;
    const int again = !alone && !floated && (s_panes.solo == region) &&
                      EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = at);
    s_panes.solo = FRAME_SOLO_OFF;
    if (again)
    {
        return 1;
    }
    if (alone)
    {
        if (!floated)
        {
            EMBED_CALL(cli_view_panes_table.float_tool, CliViewPanesCfg, .at = at);
        }
        s_panes.minimized += 1u;
        return 1;
    }
    // the tool comes back from its own window, and shows in the main window where it does not
    if (floated)
    {
        EMBED_CALL(cli_view_panes_table.float_tool, CliViewPanesCfg, .at = cli_view_tools_count);
    }
    if (!EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = at))
    {
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = at);
    }
    s_panes.solo = region;
    return 1;
}

// View, Float a Tool Window. The first word names the tool, or `work` or `preview` for those parts. With no word it is
// the tool of the left side, else of the panel, else the one that floats. The command again puts it back
static int panes_float(const CliViewCommandsCfg *args)
{
    const char *const word = (args->count != 0u) ? args->words[0] : "";
    const unsigned int other = panes_is(word, "preview") ? CLI_VIEW_FLOATED_PREVIEW : CLI_VIEW_FLOATED_TOOL;
    const unsigned int part = panes_is(word, "work") ? CLI_VIEW_FLOATED_WORK : other;
    if (part != CLI_VIEW_FLOATED_TOOL)
    {
        EMBED_CALL(cli_view_panes_table.part, CliViewPanesCfg,
                   .part = (s_panes.part == part) ? CLI_VIEW_FLOATED_TOOL : part, .now_ms = args->now_ms);
        return 1;
    }
    unsigned int at = panes_named(word);
    if (args->count == 0u)
    {
        const int foot = (s_panes.sides.foot != SIDE_MENU_NONE) ? s_panes.sides.foot : s_panes.floated;
        const int named = (s_panes.sides.displayed != SIDE_MENU_NONE) ? s_panes.sides.displayed : foot;
        // a tool on display is among the tools
        at = (named != SIDE_MENU_NONE) ? (unsigned int)named : cli_view_tools_count;
    }
    if ((at == cli_view_tools_count) || cli_view_tools[at].menu)
    {
        return panes_no_tool();
    }
    // the tools' count is far inside what an int represents
    EMBED_CALL(cli_view_panes_table.float_tool, CliViewPanesCfg,
               .at = (s_panes.floated == (int)at) ? cli_view_tools_count : at);
    return 1;
}

// Open a Pane shows the tool that the first word names. Show or Hide a Pane turns it as the second word asks. A tool
// that is as asked stays
static int panes_show(const CliViewCommandsCfg *args)
{
    if (args->count == 0u)
    {
        return EMBED_CALL(cli_view_commands.ask, CliViewCommandsCfg, .name = args->name);
    }
    const unsigned int at = EMBED_CALL(cli_view_layout.tool, CliViewLayoutCfg, .name = args->words[0]);
    if ((at == cli_view_tools_count) || cli_view_tools[at].menu)
    {
        return panes_no_tool();
    }
    const int shown = EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = at);
    const int wanted = panes_is(args->name, "pane-open") ||
                       EMBED_CALL(cli_view_commands.switched, CliViewCommandsCfg, .words = args->words + 1,
                                  .count = args->count - 1u, .on = shown);
    if (wanted != shown)
    {
        EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = at);
    }
    return 1;
}

// the view of a tool: its pane shown, or away where it shows
static int panes_view(const CliViewCommandsCfg *args)
{
    unsigned int at = 0u;
    while ((at < cli_view_tools_count) && !panes_is(cli_view_tools[at].command, args->name))
    {
        at += 1u;
    }
    EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = at);
    return 1;
}

// the main window moved to the next display, or closed. The window does both as it reads the state
static int panes_window(const CliViewCommandsCfg *args)
{
    if (panes_is(args->name, "exit"))
    {
        s_panes.closes += 1u;
    }
    else
    {
        s_panes.displays += 1u;
    }
    return 1;
}

// the column of the definitions shown where it does not show, else taken away
static int panes_definitions(const CliViewCommandsCfg *args)
{
    (void)args;
    s_panes.definitions = !s_panes.definitions;
    return 1;
}

int cli_view_panes_command(const CliViewCommandsCfg *args)
{
    static const struct
    {
        const char *name;
        int (*run)(const CliViewCommandsCfg *args);
    } s_commands[] = {
        {"comms-view", panes_view},
        {"containers-view", panes_view},
        {"database-view", panes_view},
        {"debug-view", panes_view},
        {"definitions", panes_definitions},
        {"edit-view", panes_view},
        {"exit", panes_window},
        {"float", panes_float},
        {"next-display", panes_window},
        {"pane-open", panes_show},
        {"pane-show", panes_show},
        {"profile-view", panes_view},
        {"run-view", panes_view},
        {"solo", panes_solo},
    };
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_commands) / EMBED_SIZEOF(s_commands[0]); at += 1u)
    {
        if (panes_is(args->name, s_commands[at].name))
        {
            *args->ran_out = s_commands[at].run(args);
            return 1;
        }
    }
    return 0;
}
