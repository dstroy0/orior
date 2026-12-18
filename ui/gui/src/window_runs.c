// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_runs.c: the View menu's switches and tool views, the breakpoints and the debugger, the marks, the print and
// the PDF of a TeX file. Also the line history, the workspace's folders, the clone of a repository, the trust and the
// jobs.
#include "../../../includes/messages/messages.h"
#include "../../cli/src/preview/latex_pdf.h"
#include "window_internal.h"
#include "../../../includes/command_line/cli_internal_calls.h"

// The View menu's switches and tool views. A switch takes `on` or `off` as its word, and turns from where it is
// without one. It goes into its setting and takes effect at once. A tool view opens the side_menu tool it names. It
// closes the tool where the tool shows.
//
// The place of the side_menu tool named `name`, the count where none is
unsigned int window_tool_named(const GuiWindowCtx *args)
{
    for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].name, .other = args->name, .cap = 32ULL}))
        {
            return at;
        }
    }
    return g_gui_tools_count;
}

unsigned int window_dock_named(const GuiWindowCtx *args)
{
    static const char *const s_docks[] = {"left", "bottom", "right"};
    _Static_assert((GUI_TOOL_DOCK_LEFT == 0u) && (GUI_TOOL_DOCK_BOTTOM == 1u) && (GUI_TOOL_DOCK_RIGHT == 2u),
                   "the docks' words are in the order of the docks");
    unsigned int dock = 0u;
    while ((dock < (sizeof(s_docks) / sizeof(s_docks[0]))) &&
           !EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = s_docks[dock]))
    {
        dock += 1u;
    }
    return dock;
}

// the switch's next state from its word and where it is `on`
int window_switch_next(const GuiWindowCtx *args)
{
    const char *const first_word = (args->count != 0u) ? args->words[0] : "";
    const int turn_on = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "on");
    const int turn_off = EMBED_CALL(window_is, GuiWindowCtx, .name = first_word, .key = "off");
    return turn_on || (!turn_off && !args->on);
}

void window_hints_want(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window;
    cli_servers_panels_hints_want(&(CliServersPanelsCfg){
        .hints = (window->type_hints ? CLI_HINTS_TYPES : 0u) | (window->parameter_hints ? CLI_HINTS_PARAMETERS : 0u)});
}

// whether `name` is one of the View menu's commands the window runs here
int window_view_is(const GuiWindowCtx *args)
{
    static const char *const s_view_switches[] = {"sticky-scroll",
                                                  "smooth-scroll",
                                                  "flick-scroll",
                                                  "past-ends",
                                                  GUI_WINDOW_HIDE_COMMENTS_KEY,
                                                  GUI_WINDOW_WORD_WRAP_KEY,
                                                  "render-whitespace",
                                                  "auto-collapse",
                                                  "rulers",
                                                  "focus-follows",
                                                  "edit-view",
                                                  "run-view",
                                                  "debug-view",
                                                  "profile-view",
                                                  "containers-view",
                                                  "database-view",
                                                  "comms-view",
                                                  "pane-open",
                                                  "pane-show",
                                                  "bracket-pairs",
                                                  "toolbar",
                                                  "float",
                                                  "strip-edge",
                                                  GUI_WINDOW_SYSTEM_TITLE_KEY,
                                                  GUI_WINDOW_SIDE_TABS_KEY,
                                                  "solo",
                                                  CLI_POOL_BUDGET_KEY,
                                                  "find-slow-plugin",
                                                  GUI_WINDOW_SCHEME_KEY,
                                                  GUI_WINDOW_SCHEME_SYSTEM_KEY,
                                                  GUI_WINDOW_TYPE_HINTS_KEY,
                                                  GUI_WINDOW_PARAMETER_HINTS_KEY};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_view_switches,
                      .count = sizeof(s_view_switches) / sizeof(s_view_switches[0]));
}

// the main window's tool by the words: a tool by its name, `jobs` the Runs tool, `window` no name. With no name it is
// the tool in the side, else the tool in the panel. The count where none is
EMBED_INLINE unsigned int window_solo_named(const GuiWindowCtx *args)
{
    const GuiWindow *const window = args->window_read;
    const char *const word = (args->count != 0u) ? args->words[0] : "";
    if ((args->count != 0u) && !EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "window"))
    {
        const int jobs = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "jobs");
        return EMBED_CALL(window_tool_named, GuiWindowCtx, .name = jobs ? "runs" : word);
    }
    // the tools displayed are among the tools
    if ((window->side_menu.displayed >= 0) && !window->side_menu.collapsed)
    {
        return (unsigned int)window->side_menu.displayed;
    }
    if (window->side_menu.foot >= 0)
    {
        return (unsigned int)window->side_menu.foot;
    }
    return window->terminal.panel.open ? EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "terminal")
                                       : g_gui_tools_count;
}

// The editor given its room back, and the side free to collapse at rest again
EMBED_INLINE void window_solo_ended(const GuiWindowCtx *args)
{
    args->window->sides.held = 0;
    EMBED_CALL(gui_frame_displayed.solo, GuiFrameDisplayedCfg, .frame = &args->window->frame,
               .displayed = GUI_FRAME_SOLO_OFF);
    // a slide under way takes stages made from the frame as it is now
    args->window->stages_stale = 1;
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = args->window);
    args->window->pending = 1;
}

// View, Show Only a Tool Window. The tool takes the whole inside, and the editor gets no room. A side tool's pane then
// stays. The command again for the same tool, or with no word, gives the editor its room back.
//
// With the word `window`, the tool floats in a window of its own, and the main window minimizes
static int window_solo_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int alone =
        ((args->count != 0u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "window")) ||
        ((args->count > 1u) && EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[1], .key = "window"));
    const int worded =
        (args->count != 0u) && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "window");
    if (!alone && !worded && (window->frame.solo != GUI_FRAME_SOLO_OFF))
    {
        EMBED_CALL(window_solo_ended, GuiWindowCtx, .window = window);
        return 1;
    }
    const unsigned int named =
        EMBED_CALL(window_solo_named, GuiWindowCtx, .window_read = window, .words = args->words, .count = args->count);
    const int terminal = (named < g_gui_tools_count) &&
                         EMBED_CALL(window_is, GuiWindowCtx, .name = g_gui_tools[named].name, .key = "terminal");
    if ((named == g_gui_tools_count) || g_gui_tools[named].menu ||
        ((EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_gui_tools[named].name) == NULL) && !terminal))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("view.tool-window-needed"), .failed = 1});
        return 1;
    }
    // the part that the tool's pane is in, as the tool docks; the terminal is in the panel at the foot
    const unsigned int dock = EMBED_CALL(gui_side_menu.dock, GuiSideMenuCfg, .at = named);
    const int left = dock == GUI_TOOL_DOCK_LEFT;
    int region = left ? GUI_FRAME_SOLO_SIDE : GUI_FRAME_SOLO_FOOT;
    region = (dock == GUI_TOOL_DOCK_RIGHT) ? GUI_FRAME_SOLO_RIGHT : region;
    // the tools' count is far inside what an int represents
    const int floated = window->floated_tool == (int)named;
    const int shown =
        !floated && (left ? ((window->side_menu.displayed == (int)named) && !window->side_menu.collapsed)
                          : EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = named));
    const int again = !alone && (window->frame.solo == region) && shown;
    if (window->frame.solo != GUI_FRAME_SOLO_OFF)
    {
        EMBED_CALL(window_solo_ended, GuiWindowCtx, .window = window);
    }
    if (again)
    {
        return 1;
    }
    if (alone)
    {
        if (!floated)
        {
            EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = named);
        }
        window->minimized_asked += 1u;
        return 1;
    }
    // the tool comes back from its own window, and shows in the main window where it does not
    if (floated)
    {
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = g_gui_tools_count);
    }
    if (!EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = named) ||
        (left && window->side_menu.collapsed))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = named);
    }
    window->sides.held = region == GUI_FRAME_SOLO_SIDE;
    EMBED_CALL(gui_frame_displayed.solo, GuiFrameDisplayedCfg, .frame = &window->frame, .displayed = region);
    window->stages_stale = 1;
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    window->pending = 1;
    return 1;
}

// View, Memory Budget. The window's pool takes the MiB of the first word at the next start, and the setting holds them.
// With no word, the window asks for one. A number past the bounds is a refusal that names the bounds
static int window_budget_run(const GuiWindowCtx *args)
{
    if (args->count == 0u)
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = args->window, .name = args->name);
    }
    const char *const word = args->words[0];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = word, .cap = CLI_NAME_MAX_LEN});
    unsigned long long end = 0ULL;
    const unsigned long long mib =
        cli_text_number(&(CliTextAtSizeCfg){.text = word, .at = 0ULL, .size = size, .end = &end});
    char text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    const int inside =
        (size != 0ULL) && (end == size) && (mib >= CLI_POOL_BUDGET_LEAST_MIB) && (mib <= CLI_POOL_BUDGET_MOST_MIB);
    if (!inside)
    {
        cli_message_put(&(CliMessageCfg){
            .id = "view.memory-budget-bounds",
            .out = &said,
            .number_names = (const char *const[]){"u", "u2"},
            .numbers = (const unsigned long long[]){CLI_POOL_BUDGET_LEAST_MIB, CLI_POOL_BUDGET_MOST_MIB},
            .number_count = 2u});
        (void)mmgr_line_finish(&said);
        cli_notice_post(&(CliNoticesCfg){.text = text, .failed = 1});
        return 1;
    }
    char value[24];
    VerbaLinea number = {value, sizeof(value), 0ULL};
    mmgr_line_decimal(&number, mib, 1u);
    (void)mmgr_line_finish(&number);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = CLI_POOL_BUDGET_KEY, .value = value);
    cli_message_put(&(CliMessageCfg){.id = "view.memory-budget-set",
                                     .out = &said,
                                     .number_names = (const char *const[]){"u"},
                                     .numbers = (const unsigned long long[]){mib},
                                     .number_count = 1u});
    mmgr_line_put(&said, cli_message("debug-pane-commands.next-start"));
    (void)mmgr_line_finish(&said);
    cli_notice_post(&(CliNoticesCfg){.text = text});
    return 1;
}

// the most plugins that the notice of Find the Slow Plugin names
#define WINDOW_SLOW_PLUGINS_NAMED 5u

// View, Find the Slow Plugin. A notice names the plugins whose code took the most milliseconds since orior started,
// slowest first. The records go on a temporary cell, which the call gives back before it returns
static int window_slow_plugins_run(void)
{
    const unsigned long long bytes = (unsigned long long)CLI_SCRIPTS_TIMED * sizeof(CliScriptsTimed);
    // Explicit cast reads the temporary cell as the records of time
    CliScriptsTimed *const timed = (CliScriptsTimed *)g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner);
    unsigned long long untimed = 0ULL;
    const unsigned int count =
        (timed != NULL) ? EMBED_CALL(cli_scripts.timed, CliScriptsCfg, .timed_out = timed, .untimed_out = &untimed)
                        : 0u;
    char text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    mmgr_line_put(&said, cli_message((count != 0u) ? "view.slow-plugins" : "view.slow-plugins-none"));
    const unsigned int named = (count < WINDOW_SLOW_PLUGINS_NAMED) ? count : WINDOW_SLOW_PLUGINS_NAMED;
    for (unsigned int at = 0u; at < named; at += 1u)
    {
        mmgr_line_put(&said, (at != 0u) ? "; " : "");
        cli_message_put(&(CliMessageCfg){
            .id = "view.slow-plugin",
            .out = &said,
            .names = (const char *const[]){"id"},
            .values = (const char *const[]){timed[at].id},
            .count = 1u,
            .number_names = (const char *const[]){"spent", "asks", "most"},
            .numbers = (const unsigned long long[]){timed[at].spent_ms, timed[at].asks, timed[at].most_ms},
            .number_count = 3u});
    }
    if (count > named)
    {
        cli_message_put(&(CliMessageCfg){.id = "view.slow-plugins-more",
                                         .out = &said,
                                         .number_names = (const char *const[]){"count"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(count - named)},
                                         .number_count = 1u});
    }
    if (untimed != 0ULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "view.slow-plugins-untimed",
                                         .out = &said,
                                         .number_names = (const char *const[]){"count"},
                                         .numbers = (const unsigned long long[]){untimed},
                                         .number_count = 1u});
    }
    g_platform_guard->buf_release(timed, g_cli_view_owner);
    (void)mmgr_line_finish(&said);
    cli_notice_post(&(CliNoticesCfg){.text = text});
    return 1;
}

// the View menu's commands with their `words`, `count` of them: 1 where one ran, 0 where `name` is none of them
int window_view_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "sticky-scroll"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_view_sticky());
        cli_view_sticky_set(&(CliViewAtCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_STICKY_KEY, .value = on ? "true" : "false");
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_VIEW);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "smooth-scroll"))
    {
        window->scroll_smooth = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                           .on = window->scroll_smooth);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SMOOTH_KEY,
                   .value = window->scroll_smooth ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "render-whitespace"))
    {
        window->editor.whitespace = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                               .count = args->count, .on = window->editor.whitespace);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_WHITESPACE_KEY,
                   .value = window->editor.whitespace ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "rulers"))
    {
        window->editor.margin_line = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                                .count = args->count, .on = window->editor.margin_line);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_MARGIN_KEY,
                   .value = window->editor.margin_line ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "bracket-pairs"))
    {
        // the colors that each half of the split keeps of its names read again in the colors of the switch
        window->editor.pairs = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                          .on = window->editor.pairs);
        window->editor.colored_palette = NULL;
        window->beside.colored_palette = NULL;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_PAIRS_KEY,
                   .value = window->editor.pairs ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "toolbar"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = !window->frame.toolbar_hidden);
        EMBED_CALL(gui_frame_displayed.toolbar, GuiFrameDisplayedCfg, .frame = &window->frame, .displayed = on);
        // the reader's toolbar row shows and hides with the bar's tools
        EMBED_CALL(window_reader_bar_follow, GuiWindowCtx, .window = window);
        // a slide under way takes stages made from the frame as it is now
        window->stages_stale = 1;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_TOOLBAR_KEY, .value = on ? "true" : "false");
        window->pending = 1;
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_SYSTEM_TITLE_KEY))
    {
        // the system's title bar takes the controls, and the view's thread orders the decorations of the system
        window->system_title = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                          .on = window->system_title);
        EMBED_CALL(gui_frame_displayed.controls, GuiFrameDisplayedCfg, .frame = &window->frame,
                   .displayed = !window->system_title);
        // a slide under way takes stages made from the frame as it is now
        window->stages_stale = 1;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SYSTEM_TITLE_KEY,
                   .value = window->system_title ? "true" : "false");
        window->pending = 1;
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        // the tabs go to the column left of the editor, or back to the row above it, each scrolled to the tab shown
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = window->frame.tabs_down);
        EMBED_CALL(gui_frame_displayed.tabs_down, GuiFrameDisplayedCfg, .frame = &window->frame, .displayed = on);
        window->tabs_displayed_seen = -2;
        // a slide under way takes stages made from the frame as it is now
        window->stages_stale = 1;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SIDE_TABS_KEY, .value = on ? "true" : "false");
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
        window->pending = 1;
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_STRIP_EDGE_KEY))
    {
        // the strip goes away at once, and a rest at the left edge brings it back
        window->strip_edge = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                        .on = window->strip_edge);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_STRIP_EDGE_KEY,
                   .value = window->strip_edge ? "true" : "false");
        EMBED_CALL(window_autohide, GuiWindowCtx, .window = window, .on = window->editing);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_SCHEME_KEY))
    {
        // A scheme that the reader names takes the place of the system's. With no word, the scheme that shows turns
        // to the other. A word that names no scheme is a refusal
        const int named = args->count != 0u;
        const int light = named ? EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "light")
                                : (window_scheme(window) == GUI_SCHEME_DARK);
        if (named && !light && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->words[0], .key = "dark"))
        {
            return 0;
        }
        window->scheme_chosen = light ? GUI_SCHEME_LIGHT : GUI_SCHEME_DARK;
        window->scheme_follows = 0;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SCHEME_KEY, .value = light ? "light" : "dark");
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY, .value = "false");
        EMBED_CALL(window_scheme_apply, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY))
    {
        window->scheme_follows = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                            .count = args->count, .on = window->scheme_follows);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_SCHEME_SYSTEM_KEY,
                   .value = window->scheme_follows ? "true" : "false");
        EMBED_CALL(window_scheme_apply, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_TYPE_HINTS_KEY))
    {
        window->type_hints = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                        .on = window->type_hints);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_TYPE_HINTS_KEY,
                   .value = window->type_hints ? "true" : "false");
        EMBED_CALL(window_hints_want, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_PARAMETER_HINTS_KEY))
    {
        window->parameter_hints = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                             .count = args->count, .on = window->parameter_hints);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_PARAMETER_HINTS_KEY,
                   .value = window->parameter_hints ? "true" : "false");
        EMBED_CALL(window_hints_want, GuiWindowCtx, .window = window);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "past-ends"))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_view_past_ends());
        cli_view_past_ends_set(&(CliViewAtCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_PAST_ENDS_KEY, .value = on ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_HIDE_COMMENTS_KEY))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_view_comments_hidden());
        cli_view_comments_hidden_set(&(CliViewAtCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_HIDE_COMMENTS_KEY,
                   .value = on ? "true" : "false");
        // the lines on display change, and the views build their frames again
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = GUI_WINDOW_WORD_WRAP_KEY))
    {
        const int on = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                  .on = cli_view_word_wrap());
        cli_view_word_wrap_set(&(CliViewAtCfg){.on = on});
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_WORD_WRAP_KEY, .value = on ? "true" : "false");
        // the rows on display change, and the views build their frames again
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0, .on = 0);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "flick-scroll"))
    {
        window->flick_scroll = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                          .on = window->flick_scroll);
        window->flick_down = window->flick_scroll ? window->flick_down : 0.0;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FLICK_KEY,
                   .value = window->flick_scroll ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "focus-follows"))
    {
        window->focus_follows = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words, .count = args->count,
                                           .on = window->focus_follows);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_FOCUS_FOLLOWS_KEY,
                   .value = window->focus_follows ? "true" : "false");
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "auto-collapse"))
    {
        window->autohide_wanted = EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words,
                                             .count = args->count, .on = window->autohide_wanted);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_PANES_AUTO_KEY,
                   .value = window->autohide_wanted ? "true" : "false");
        // the claim follows the switch at once: let go where it is off, made where the editor has the keys
        EMBED_CALL(window_autohide, GuiWindowCtx, .window = window, .on = window->editing);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "find-slow-plugin"))
    {
        return window_slow_plugins_run();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = CLI_POOL_BUDGET_KEY))
    {
        return EMBED_CALL(window_budget_run, GuiWindowCtx, .window = window, .name = name, .words = args->words,
                          .count = args->count);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "solo"))
    {
        return EMBED_CALL(window_solo_run, GuiWindowCtx, .window = window, .words = args->words, .count = args->count);
    }
    // A tool by its name, the first word, in a window of its own, `jobs` the Runs tool. With no word it is the tool in
    // the side, else the tool in the panel. The floated tool goes back to the main window as the command names it
    // again. It also goes back to a command with no word and no tool in the main window.
    //
    // The word `work` floats the view over the editor, and `preview` the preview. Each goes back as the command names
    // it again
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "float"))
    {
        const char *const word = (args->count != 0u) ? args->words[0] : "";
        const unsigned int part =
            EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "work")
                ? GUI_FLOATED_WORK
                : (EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "preview") ? GUI_FLOATED_PREVIEW
                                                                                       : GUI_FLOATED_TOOL);
        if (part != GUI_FLOATED_TOOL)
        {
            EMBED_CALL(window_floated_part_set, GuiWindowCtx, .window = window,
                       .at = (window->floated_part == part) ? GUI_FLOATED_TOOL : part);
            return 1;
        }
        const int jobs = EMBED_CALL(window_is, GuiWindowCtx, .name = word, .key = "jobs");
        unsigned int named = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = jobs ? "runs" : word);
        if ((args->count == 0u) && (window->side_menu.displayed >= 0))
        {
            // the tool displayed is among the tools
            named = (unsigned int)window->side_menu.displayed;
        }
        else if ((args->count == 0u) && (window->side_menu.foot >= 0))
        {
            // the tool in the panel is among the tools
            named = (unsigned int)window->side_menu.foot;
        }
        else if ((args->count == 0u) && (window->floated_tool >= 0))
        {
            // the floated tool is among the tools
            named = (unsigned int)window->floated_tool;
        }
        // a tool floats with its pane, or the terminal with its tabs and screens
        if ((named == g_gui_tools_count) || g_gui_tools[named].menu ||
            ((EMBED_CALL(gui_pane.table_of, GuiPaneCfg, .tool = g_gui_tools[named].name) == NULL) &&
             !EMBED_CALL(window_is, GuiWindowCtx, .name = g_gui_tools[named].name, .key = "terminal")))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("view.tool-window-needed"), .failed = 1});
            return 1;
        }
        // the tools' count is far inside what an int represents
        const int back = window->floated_tool == (int)named;
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = back ? g_gui_tools_count : named);
        return 1;
    }
    // A tool by its name, the first word. Open a Pane shows it, and Show or Hide a Pane turns it as the second word
    // asks. A tool that already is as asked stays
    const int open = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "pane-open");
    if (open || EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "pane-show"))
    {
        const unsigned int named = (args->count != 0u)
                                       ? EMBED_CALL(window_tool_named, GuiWindowCtx, .name = args->words[0])
                                       : g_gui_tools_count;
        if (args->count == 0u)
        {
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        if ((named == g_gui_tools_count) || g_gui_tools[named].menu)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("view.tool-window-needed"), .failed = 1});
            return 0;
        }
        const int shown = EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = named);
        const int wanted = open || EMBED_CALL(window_switch_next, GuiWindowCtx, .words = args->words + 1,
                                              .count = args->count - 1u, .on = shown);
        if (wanted != shown)
        {
            EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = named);
        }
        return 1;
    }
    // a tool view: the tool whose command is `name`
    unsigned int at = 0u;
    while ((at < g_gui_tools_count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = g_gui_tools[at].command, .other = name, .cap = CLI_LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    if (at == g_gui_tools_count)
    {
        return 0;
    }
    EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = at);
    return 1;
}

// The displayed view's file under the tree into `value_out`, sized for CLI_PATH_MAX_LEN, and its cursor's line from 0
// into `row`. 1, or 0 where the window shows no file's view
int window_displayed_place(const GuiWindowCtx *args)
{
    const int displayed = cli_view_displayed();
    const CliViewFrame *const frame = args->window_read->editor.frame;
    // the view displayed is among the views where it is not negative
    if ((displayed < 0) || (frame == NULL) ||
        !cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = args->value_out}))
    {
        return 0;
    }
    *args->row_out = frame->cursor.line;
    return 1;
}

// The breakpoints' JSON written to the tree's file `name` where `on`, else read from it in place of the table's. 1, or
// 0 with why into `value_out`, sized for CLI_ERR_MSG_MAX_LEN. The text is in a cell of the temporary tier for this
// call alone
EMBED_INLINE int window_breakpoints_filed(const GuiWindowCtx *args)
{
    VerbaLinea err_msg = {args->value_out, CLI_ERR_MSG_MAX_LEN, 0ULL};
    const char *const root = cli_command_line_root();
    char full[CLI_PATH_MAX_LEN];
    if ((root == NULL) || !EMBED_CALL(cli_root_internal.inside, CliRootCtx, .root = root, .relative = args->name,
                                      .joined = full, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        return 0;
    }
    if (args->on)
    {
        // a quote can double each text, and each breakpoint and file has its own marks
        const unsigned long long one =
            (2ULL * (CLI_PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
        const unsigned long long bytes = ((unsigned long long)cli_breakpoints_count() * one) + 16ULL;
        char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner);
        VerbaLinea json = {text, bytes, 0ULL};
        if (text != NULL)
        {
            EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &json);
        }
        const unsigned long long length = (text != NULL) ? mmgr_line_finish(&json) : 0ULL;
        const int written =
            (length != 0ULL) && EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                           .path = full, .bytes = text, .size = length);
        g_platform_guard->buf_release(text, g_cli_view_owner);
        if (!written)
        {
            cli_message_put(&(CliMessageCfg){.id = "window-runs.cannot-write",
                                             .out = &err_msg,
                                             .names = (const char *const[]){"name"},
                                             .values = (const char *const[]){args->name},
                                             .count = 1u});
            (void)mmgr_line_finish(&err_msg);
        }
        return written;
    }
    unsigned long long size = 0ULL;
    // the file's bytes read as its text
    char *const text = (char *)EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full, .size_pointer = &size,
                                          .owner = g_cli_view_owner);
    const int read = (text != NULL) && EMBED_CALL(cli_breakpoints.read, CliBreakpointsCfg, .text = text, .size = size,
                                                  .err_msg = &err_msg);
    // A tree with no top returns above, and the read gives no reason of its own. Thus the reason is empty here
    if ((text == NULL) && (err_msg.at == 0ULL)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        cli_message_put(&(CliMessageCfg){.id = "requests-ready.cannot-read",
                                         .out = &err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){args->name},
                                         .count = 1u});
    }
    (void)mmgr_line_finish(&err_msg);
    g_platform_guard->buf_release(text, g_cli_view_owner);
    return read;
}

// The breakpoint commands with their `words`, `count` of them. Toggle Breakpoint turns one at the cursor's line. Edit
// Breakpoint and Add Logpoint set one at a file's line, counted from 1, with its condition, hit count and
// message. Remove Breakpoint takes one out. Export and Import Breakpoints write and read their JSON at a file of the
// tree, breakpoints.json at its top where the words name none. 1 where `name` is one of them
int window_breakpoint_run(const GuiWindowCtx *args)
{
    const char *const name = args->name;
    const char *const *const words = args->words;
    const unsigned int count = args->count;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int done = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint"))
    {
        char path[CLI_PATH_MAX_LEN];
        unsigned long long row = 0ULL;
        if (!EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window, .value_out = path,
                        .row_out = &row))
        {
            return 1;
        }
        // a line of a file is far inside what an unsigned int counts
        done = EMBED_CALL(cli_breakpoints.toggle, CliBreakpointsCfg, .path = path, .line = (unsigned int)row,
                          .err_msg = &err_msg) >= 0;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-edit") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-logpoint") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-remove"))
    {
        const char *stop = NULL;
        const unsigned long long line =
            (count >= 2u) ? cellul.to_ulong(&(TransfiguroCfg){.src = words[1], .end = &stop}) : 0ULL;
        // the whole word is the number, as Attach to Process reads its process's
        const int placed = (stop != NULL) && (stop != words[1]) && (*stop == '\0') && (line > 0ULL);
        if (!placed)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("window-runs.type-file-path-line"), .failed = 1});
            return 1;
        }
        // the words' line counts from 1, and a line of a file is far inside what an unsigned int counts
        const unsigned int at = (unsigned int)(line - 1ULL);
        const int message = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "add-logpoint");
        if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "breakpoint-remove"))
        {
            // a line with no breakpoint has none to take out, and that is no failure
            (void)EMBED_CALL(cli_breakpoints.remove, CliBreakpointsCfg, .path = words[0], .line = at,
                             .err_msg = &err_msg);
        }
        else
        {
            done = EMBED_CALL(cli_breakpoints.set, CliBreakpointsCfg, .path = words[0], .line = at,
                              .condition = (!message && (count > 2u)) ? words[2] : "",
                              .hits = (!message && (count > 3u)) ? words[3] : "",
                              .log = message ? ((count > 2u) ? words[2] : "") : ((count > 4u) ? words[4] : ""),
                              .err_msg = &err_msg);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "export-breakpoints") ||
             EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "import-breakpoints"))
    {
        done = EMBED_CALL(window_breakpoints_filed, GuiWindowCtx, .name = (count != 0u) ? words[0] : "breakpoints.json",
                          .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "export-breakpoints"),
                          .value_out = why);
        err_msg.at = done ? 0ULL : cellul.len(&(CatenaFinitaCfg){.src = why, .cap = sizeof(why)});
    }
    else
    {
        return 0;
    }
    if (!done)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.cannot-set-breakpoint"),
            .failed = 1});
    }
    args->window->pending = 1;
    return 1;
}

// the most texts of the Debug pane's options, its exceptions and the patterns that a step skips. Then the bytes of a
// list of the sessions or of the machine's processes
#define WINDOW_DEBUG_OPTION_TEXTS 48u
#define WINDOW_DEBUG_LISTED (1ULL << 20u)

typedef struct
{
    const CliJson *json;
    unsigned int node;
    const char *name;
} WindowRunsJsonCtx;

// the member `name` of the object `node` of `json` as a whole number, 0 where it is no number
EMBED_INLINE unsigned long long window_json_whole(const WindowRunsJsonCtx *args)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = args->json, .object = args->node, .name = args->name);
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return 0ULL;
    }
    return cellul.to_ulong(&(TransfiguroCfg){.src = args->json->text + args->json->node[member].text});
}

// The session that the JSON object `value` starts. The session stops at the tree's breakpoints and the Debug pane's
// exceptions. It steps as the pane's Stepping says, and sends its events to the Debug pane, which shows.
//
// The session's number goes into `row_out` where that is not NULL. 1, or 0 with a notice that tells why the session
// did not start. The request's JSON is in a cell of the temporary tier for this call alone. The pane keeps `value` for
// Restart, except where `on` says that the session attaches below one that the reader began
int window_debug_begin(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    // the breakpoints' JSON, the start and the options around them: a quote can double each text
    const unsigned long long one =
        (2ULL * (CLI_PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
    const unsigned long long options = 2ULL * WINDOW_DEBUG_OPTION_TEXTS * (CLI_NAME_MAX_LEN + 3u);
    const unsigned long long bytes = ((unsigned long long)cli_breakpoints_count() * one) +
                                     cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = CLI_ERR_MSG_MAX_LEN}) +
                                     options + 256ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_view_owner);
    if (text == NULL)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("debug.no-memory"), .failed = 1});
        return 0;
    }
    VerbaLinea request = {text, bytes, 0ULL};
    mmgr_line_put(&request, "{\"start\":");
    mmgr_line_put(&request, args->value);
    mmgr_line_put(&request, ",\"options\":{\"breakpoints\":");
    EMBED_CALL(cli_breakpoints.json, CliBreakpointsCfg, .out = &request);
    EMBED_CALL(cli_debug_pane_commands.options, CliDebugPaneCommandCfg, .out = &request);
    mmgr_line_put(&request, "}}");
    const unsigned long long length = mmgr_line_finish(&request);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // what the session is, its number first; a long list of its filters cuts off its end, which the call does not read
    char started[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea out = {started, sizeof(started), 0ULL};
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    // The cell takes the breakpoints, the options and the start whole, and each start is shorter than the length's
    // cap. Thus the request always fits
    const unsigned int root = (length != 0ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                                  ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = text, .size = length, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_view_owner)
                                  : CLI_JSON_NONE;
    const int begun =
        (root != CLI_JSON_NONE) &&
        EMBED_CALL(cli_debug_root.start, CliDebugRootCfg, .root = cli_command_line_root(), .json = &json,
                   .start = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                       .object = root, .name = "start"),
                   .options = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                         .object = root, .name = "options"),
                   .sink = EMBED_CALL(cli_debug_pane_view.sink, CliDebugPaneViewCfg, .root = cli_command_line_root()),
                   .out = &out, .err_msg = &err_msg);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    g_platform_guard->buf_release(text, g_cli_view_owner);
    if (!begun)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.debug-not-started"),
            .failed = 1});
        return 0;
    }
    // the session's number follows `{"id":`, the first member that its record writes
    if ((args->row_out != NULL) && (out.at > 6ULL))
    {
        started[(out.at < sizeof(started)) ? out.at : (sizeof(started) - 1u)] = '\0';
        *args->row_out = cellul.to_ulong(&(TransfiguroCfg){.src = started + 6});
    }
    if (!args->on)
    {
        EMBED_CALL(cli_debug_pane_bar.started, CliDebugPaneBarCfg, .root = cli_command_line_root(),
                   .start = args->value);
    }
    EMBED_CALL(window_debug_shown, GuiWindowCtx, .window = window, .at = CLI_DEBUG_VIEW_FRAMES);
    return 1;
}

// The Debug pane shown at the work's foot where it is not, with its view `at` on display
void window_debug_shown(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int tool = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "debug");
    // the tools are fewer than an int counts
    // the side menu always has its debug tool
    if ((tool < g_gui_tools_count) && (window->side_menu.foot != (int)tool)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = tool);
    }
    EMBED_CALL(cli_debug_pane_view.view_set, CliDebugPaneViewCfg, .view = args->at);
    window->pending = 1;
}

// The session that Debug File with Its C started, whose native code a session of its own attaches to once the session
// reports its process. 0 for none
static unsigned long long s_window_debug_mixed;

// The file `name` of the tree, or the displayed view's where it is NULL, debugged in a session of its language. Record
// and Debug File records the run as it goes, where `key` is `record`. Debug File with Its C, where `on` is 1, also
// attaches to the native code of its process. 1 where the session began, else 0 with a notice that tells why
int window_debug_started(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    VerbaLinea named = {path, sizeof(path), 0ULL};
    if (args->name != NULL)
    {
        mmgr_line_put(&named, args->name);
    }
    if (((args->name != NULL) && (mmgr_line_finish(&named) == 0ULL)) ||
        ((args->name == NULL) &&
         !EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &row)))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("debug.no-file"), .failed = 1});
        return 0;
    }
    char language[CLI_NAME_MAX_LEN];
    if (!EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                    .id_out = language))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("debug.no-plugin"), .failed = 1});
        return 0;
    }
    const int record =
        (args->key != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = args->key, .other = "record", .cap = 8ULL});
    if ((record || args->on) && !cellul.eq(&(CatenaFinitaCfg){.src = language, .other = "python", .cap = 8ULL}))
    {
        cli_notice_post(&(CliNoticesCfg){.text = record ? cli_message("window-notice.record-debug-python")
                                                        : cli_message("window-notice.debug-c-python"),
                                         .failed = 1});
        return 0;
    }
    char start[(2ULL * CLI_PATH_MAX_LEN) + (2ULL * CLI_NAME_MAX_LEN) + 64ULL];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, record ? "{\"type\":\"record\",\"path\":" : "{\"type\":\"file\",\"path\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &object, .text = path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}));
    mmgr_line_put(&object, ",\"language\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &object, .text = language,
               .length = cellul.len(&(CatenaFinitaCfg){.src = language, .cap = sizeof(language)}));
    mmgr_line_ch(&object, '}');
    unsigned long long session = 0ULL;
    const int begun =
        (mmgr_line_finish(&object) != 0ULL) &&
        EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = &session);
    s_window_debug_mixed = (begun && args->on) ? session : s_window_debug_mixed;
    return begun;
}

// The session that Debug File with Its C started, followed until it reports its process. Then a session of its own
// attaches to the native code of that process, and the call follows it no more. The call also lets go a session that
// ended before it reported one
void window_debug_mixed_follow(const GuiWindowCtx *args)
{
    if (s_window_debug_mixed == 0ULL)
    {
        return;
    }
    char *const listed = g_platform_guard->temporary_buf_alloc(WINDOW_DEBUG_LISTED, g_cli_view_owner);
    if (listed == NULL)
    {
        return;
    }
    VerbaLinea out = {listed, WINDOW_DEBUG_LISTED, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_debug_sessions(&(CliDebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg});
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = mmgr_line_ok(&out)
                                  ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = listed, .size = out.at, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_view_owner)
                                  : CLI_JSON_NONE;
    int found = 0;
    unsigned long long process = 0ULL;
    for (unsigned int at = 0u;
         (root != CLI_JSON_NONE) && (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                .json_read = &json, .array = root, .index = at) != CLI_JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = root, .index = at);
        if (EMBED_CALL(window_json_whole, WindowRunsJsonCtx, .json = &json, .node = one, .name = "id") ==
            s_window_debug_mixed)
        {
            found = 1;
            process = EMBED_CALL(window_json_whole, WindowRunsJsonCtx, .json = &json, .node = one, .name = "process");
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    g_platform_guard->buf_release(listed, g_cli_view_owner);
    if (!found)
    {
        s_window_debug_mixed = 0ULL;
        return;
    }
    if (process == 0ULL)
    {
        return;
    }
    char start[160];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"process\",\"pid\":");
    mmgr_line_decimal(&object, process, 1u);
    mmgr_line_put(&object, ",\"language\":\"c\",\"parent\":");
    mmgr_line_decimal(&object, s_window_debug_mixed, 1u);
    mmgr_line_ch(&object, '}');
    s_window_debug_mixed = 0ULL;
    // the 160 bytes hold the object's 60 and two numbers of 20 digits at most
    if (mmgr_line_finish(&object) != 0ULL) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {
        (void)EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = args->window, .value = start, .row_out = NULL,
                         .on = 1);
    }
}

// Attach to Process: with no words, a menu of the machine's processes at the editor's top, a row each, which attaches
// to its process. With a number, a session of `language` attaches to that process. The language is Python where the
// words name none and the process's program is Python, else C. 1, or 0 where the session did not start
EMBED_INLINE int window_attach_process(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    char *const listed = g_platform_guard->temporary_buf_alloc(WINDOW_DEBUG_LISTED, g_cli_view_owner);
    if (listed == NULL)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("window-runs.window-cannot-get-memory"), .failed = 1});
        return 0;
    }
    VerbaLinea out = {listed, WINDOW_DEBUG_LISTED, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_debug_processes(&(CliDebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg});
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = mmgr_line_ok(&out)
                                  ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = listed, .size = out.at, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_view_owner)
                                  : CLI_JSON_NONE;
    unsigned long long wanted = 0ULL;
    const char *end = NULL;
    if (args->count != 0u)
    {
        wanted = cellul.to_ulong(&(TransfiguroCfg){.src = args->words[0], .end = &end});
    }
    char language[CLI_NAME_MAX_LEN] = "c";
    if (args->count == 0u)
    {
        cli_menus_own_begin();
    }
    for (unsigned int at = 0u;
         (root != CLI_JSON_NONE) && (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                .json_read = &json, .array = root, .index = at) != CLI_JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = root, .index = at);
        const unsigned long long pid =
            EMBED_CALL(window_json_whole, WindowRunsJsonCtx, .json = &json, .node = one, .name = "pid");
        unsigned long long name_length = 0ULL;
        const char *const program =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = one, .name = "name"),
                       .length_pointer = &name_length);
        if (args->count == 0u)
        {
            // the row's label is the process's number, then its program's name; its word is the number
            char label[CLI_NAME_MAX_LEN + 32u];
            VerbaLinea line = {label, sizeof(label), 0ULL};
            char number[32];
            VerbaLinea numbered = {number, sizeof(number), 0ULL};
            mmgr_line_decimal(&numbered, pid, 1u);
            (void)mmgr_line_finish(&numbered);
            mmgr_line_put(&line, number);
            mmgr_line_put(&line, "  ");
            mmgr_line_put_n(&line, (program != NULL) ? program : "", name_length);
            (void)mmgr_line_finish(&line);
            cli_menus_own_row(
                &(CliMenusCfg){.item = &(CliItem){label, "attach-process", "", number, "", "", 0, 0, 0, 0, 0u}});
        }
        else if ((pid == wanted) && (program != NULL) &&
                 cellul.has(&(CatenaFinitaCfg){
                     .src = program, .cap = name_length, .other = "python", .other_cap = sizeof("python"), .ci = 1}))
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = language, .src = "python", .cap = sizeof(language)});
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    g_platform_guard->buf_release(listed, g_cli_view_owner);
    if (args->count == 0u)
    {
        if (cli_menus_own_count() == 0u)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("debug.no-process"), .failed = 1});
            return 0;
        }
        cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                          .count = cli_menus_own_count(),
                                          .place = CLI_MENU_PLACE_POINT,
                                          .x = window->frame.editor.x,
                                          .y = window->frame.editor.y});
        EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
        return 1;
    }
    // the read of the number always sets its end
    if ((end == NULL) || (end == args->words[0]) || (*end != '\0')) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/6
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("debug.process-id-needed"), .failed = 1});
        return 0;
    }
    char start[64u + CLI_NAME_MAX_LEN * 2u];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"process\",\"pid\":");
    mmgr_line_put(&object, args->words[0]);
    mmgr_line_put(&object, ",\"language\":");
    const char *const chosen = (args->count > 1u) ? args->words[1] : language;
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &object, .text = chosen,
               .length = cellul.len(&(CatenaFinitaCfg){.src = chosen, .cap = CLI_NAME_MAX_LEN}));
    mmgr_line_ch(&object, '}');
    return (mmgr_line_finish(&object) != 0ULL) &&
           EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = NULL);
}

// Attach to Address: the words are host:port, then the folder of the tree on that machine. The session attaches to the
// debugger that listens at the address. The text after the last colon is the port where it is all digits, else the
// start has no port and the session says so. With no words, the box asks for them. 1, or 0 where the session did not
// start
EMBED_INLINE int window_attach_address(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (args->count == 0u)
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = "attach-address");
    }
    const char *const address = args->words[0];
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = address, .cap = CLI_PATH_MAX_LEN});
    const char *const colon = cellul.chr_last(&(CatenaFinitaCfg){.src = address, .cap = length, .byte = ':'});
    // the host is the text before the last colon, or the whole text where it has no colon
    const embed_word host_length = (colon != NULL) ? (embed_word)(colon - address) : length;
    const char *const port = (colon != NULL) ? (colon + 1) : "";
    const embed_word port_length = length - host_length - ((colon != NULL) ? 1u : 0u);
    // a port of the protocol has five digits at most
    const int port_given =
        (port_length != 0u) && (port_length <= 5u) &&
        (cellul.span(&(CatenaFinitaCfg){.src = port, .cap = port_length, .other = "0123456789"}) == port_length);
    char start[64u + (CLI_PATH_MAX_LEN * 2u)];
    VerbaLinea object = {start, sizeof(start), 0ULL};
    mmgr_line_put(&object, "{\"type\":\"address\",\"host\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &object, .text = address,
               .length = host_length);
    if (port_given)
    {
        mmgr_line_put(&object, ",\"port\":");
        mmgr_line_put_n(&object, port, port_length);
    }
    if (args->count > 1u)
    {
        mmgr_line_put(&object, ",\"remote\":");
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &object,
                   .text = args->words[1],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->words[1], .cap = CLI_PATH_MAX_LEN}));
    }
    mmgr_line_ch(&object, '}');
    return (mmgr_line_finish(&object) != 0ULL) &&
           EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = NULL);
}

// whether `name` is one of the Run menu's sessions or the Debug pane's commands that window_debug_run takes
int window_debug_is(const GuiWindowCtx *args)
{
    static const char *const s_sessions[] = {"debug",      "record",         "debug-mixed",
                                             "test-debug", "attach-process", "attach-address"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_sessions,
                      .count = sizeof(s_sessions) / sizeof(s_sessions[0])) ||
           (EMBED_CALL(cli_debug_pane_bar.named, CliDebugPaneBarCfg, .name = args->name) < CLI_DEBUG_STEPS) ||
           EMBED_CALL(cli_debug_pane_commands.command_is, CliDebugPaneCommandCfg, .name = args->name);
}

// The Run menu's sessions and the Debug pane's commands. Debug File, Record and Debug File and Debug File with Its C
// debug a file. A test's Debug debugs the test, and Attach to Process attaches to a process. The pane's own commands
// ask for their words where they have too few, then write to the pane's console, which shows. 1 where the command ran,
// 2 where its part refused it, and 0 where `name` is none of them
int window_debug_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    int ran = 1;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "debug") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "record") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "debug-mixed"))
    {
        ran = EMBED_CALL(window_debug_started, GuiWindowCtx, .window = window, .name = first, .key = name,
                         .on = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "debug-mixed"));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "test-debug"))
    {
        if (first == NULL)
        {
            ran = EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
        }
        else
        {
            char start[64u + (2u * CLI_NAME_MAX_LEN)];
            VerbaLinea object = {start, sizeof(start), 0ULL};
            mmgr_line_put(&object, "{\"type\":\"test\",\"id\":");
            EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &object, .text = first,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = first, .cap = CLI_NAME_MAX_LEN}));
            mmgr_line_ch(&object, '}');
            ran = (mmgr_line_finish(&object) != 0ULL) &&
                  EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = NULL);
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "attach-process"))
    {
        ran = EMBED_CALL(window_attach_process, GuiWindowCtx, .window = window, .words = args->words,
                         .count = args->count);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "attach-address"))
    {
        ran = EMBED_CALL(window_attach_address, GuiWindowCtx, .window = window, .words = args->words,
                         .count = args->count);
    }
    else if (EMBED_CALL(cli_debug_pane_bar.named, CliDebugPaneBarCfg, .name = name) == CLI_DEBUG_STEP_RESTART)
    {
        // Restart stops the session followed, then begins the start that the pane keeps again. With no start kept,
        // the step gives the reason to the console
        CliDebugBarItem item;
        const int enabled =
            EMBED_CALL(cli_debug_pane_bar.item, CliDebugPaneBarCfg, .at = CLI_DEBUG_STEP_RESTART, .item = &item) &&
            item.enabled;
        if (!enabled)
        {
            ran = EMBED_CALL(cli_debug_pane_bar.step_run, CliDebugPaneBarCfg, .root = cli_command_line_root(),
                             .name = name);
            EMBED_CALL(window_debug_shown, GuiWindowCtx, .window = window, .at = CLI_DEBUG_VIEW_CONSOLE);
        }
        else
        {
            char start[CLI_ERR_MSG_MAX_LEN];
            VerbaLinea kept = {start, sizeof(start), 0ULL};
            mmgr_line_put(&kept, EMBED_CALL(cli_debug_pane_bar.start, CliDebugPaneBarCfg, .root = NULL));
            (void)mmgr_line_finish(&kept);
            // Stop acts only on a session that the pane follows
            (void)EMBED_CALL(cli_debug_pane_bar.run, CliDebugPaneBarCfg, .root = cli_command_line_root(),
                             .at = CLI_DEBUG_STEP_STOP);
            ran = EMBED_CALL(window_debug_begin, GuiWindowCtx, .window = window, .value = start, .row_out = NULL);
        }
    }
    else if (EMBED_CALL(cli_debug_pane_bar.named, CliDebugPaneBarCfg, .name = name) < CLI_DEBUG_STEPS)
    {
        // a step of the Debug pane's bar, or the reason that it cannot act now in the pane's console
        ran =
            EMBED_CALL(cli_debug_pane_bar.step_run, CliDebugPaneBarCfg, .root = cli_command_line_root(), .name = name);
        if (!ran)
        {
            EMBED_CALL(window_debug_shown, GuiWindowCtx, .window = window, .at = CLI_DEBUG_VIEW_CONSOLE);
        }
    }
    else if (EMBED_CALL(cli_debug_pane_commands.command_is, CliDebugPaneCommandCfg, .name = name))
    {
        if (args->count < EMBED_CALL(cli_debug_pane_commands.least, CliDebugPaneCommandCfg, .name = name))
        {
            window->pending = 1;
            return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name) ? 1 : 2;
        }
        // Open Disassembly View with no session reads the cursor's line of the file on display
        char path[CLI_PATH_MAX_LEN];
        unsigned long long row = 0ULL;
        const int placed =
            EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path, .row_out = &row);
        char whole[CLI_PATH_MAX_LEN];
        if (placed)
        {
            EMBED_CALL(window_path_whole, GuiWindowCtx, .name = path, .value_out = whole);
        }
        // a line of a file is far inside an unsigned int
        ran = EMBED_CALL(cli_debug_pane_commands.command, CliDebugPaneCommandCfg, .root = cli_command_line_root(),
                         .name = name, .words = args->words, .count = args->count, .path = placed ? whole : NULL,
                         .line = (unsigned int)row);
        EMBED_CALL(window_debug_shown, GuiWindowCtx, .window = window, .at = CLI_DEBUG_VIEW_CONSOLE);
    }
    else
    {
        return 0;
    }
    window->pending = 1;
    return ran ? 1 : 2;
}

// The marked files' commands with their `words`, `count` of them. Mark File turns the displayed file's mark, and the
// tab's Mark File its file's. Move Up and Let Go move or let go a file's mark. Marked File 1 to 9 open the file at that
// place. Marked Files lists the marks in a menu at the editor's top, a row each, which opens its file. 1 where `name`
// is one of them
int window_marks_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-file") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "tab-mark"))
    {
        const int named = (first != NULL) || EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window,
                                                        .value_out = path, .row_out = &row);
        if (named && (EMBED_CALL(cli_marks.toggle, CliMarksCfg, .path = (first != NULL) ? first : path,
                                 .err_msg = &err_msg) < 0))
        {
            cli_notice_post(&(CliNoticesCfg){
                .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.cannot-mark-file"),
                .failed = 1});
        }
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-up") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-let-go"))
    {
        if (first != NULL)
        {
            (void)(EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "mark-up")
                       ? EMBED_CALL(cli_marks.up, CliMarksCfg, .path = first, .err_msg = &err_msg)
                       : EMBED_CALL(cli_marks.let_go, CliMarksCfg, .path = first, .err_msg = &err_msg));
        }
        return 1;
    }
    // Marked File 1 to 9: the digit after `mark-` is the place, counted from 1
    if (cellul.starts(&(CatenaFinitaCfg){.src = name, .other = "mark-", .cap = CLI_LABEL_MAX_LEN}) &&
        (name[5] >= '1') && (name[5] <= '9') && (name[6] == '\0'))
    {
        // the digit's place is 0 to 8, far inside what an unsigned int counts
        if (EMBED_CALL(cli_marks.at, CliMarksCfg, .at = (unsigned int)(name[5] - '1'), .path_out = path))
        {
            EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = path, .place = NULL);
        }
        return 1;
    }
    if (!EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "marked-files"))
    {
        return 0;
    }
    if (cli_marks_count() == 0u)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("marks.none"), .failed = 0});
        return 1;
    }
    cli_menus_own_begin();
    for (unsigned int at = 0u; EMBED_CALL(cli_marks.at, CliMarksCfg, .at = at, .path_out = path); at += 1u)
    {
        // the row's label is its place, counted from 1, then its path
        char label[CLI_PATH_MAX_LEN + 8u];
        VerbaLinea line = {label, sizeof(label), 0ULL};
        mmgr_line_decimal(&line, at + 1u, 1u);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, path);
        (void)mmgr_line_finish(&line);
        cli_menus_own_row(&(CliMenusCfg){.item = &(CliItem){label, "file-open", "", path, "", "", 0, 0, 0, 0, 0u}});
    }
    cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                      .count = cli_menus_own_count(),
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = window->frame.editor.x,
                                      .y = window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// Toggle Bookmark turns the bookmark of the displayed file's cursor line. Bookmarks… lists every bookmarked line of
// the tree in a menu at the editor's top, a row each, which opens its file at the line. 1 where `name` is one of them
int window_bookmarks_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "bookmark"))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // a line of a file is far inside what an unsigned int counts
        if (EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window, .value_out = path,
                       .row_out = &row) &&
            (EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = path, .line = (unsigned int)row,
                        .err_msg = &err_msg) < 0))
        {
            (void)mmgr_line_finish(&err_msg);
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
        return 1;
    }
    if (!EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "bookmarks"))
    {
        return 0;
    }
    if (cli_bookmarks_count() == 0u)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("bookmarks.none"), .failed = 0});
        return 1;
    }
    cli_menus_own_begin();
    unsigned int line = 0u;
    for (unsigned int at = 0u;
         EMBED_CALL(cli_bookmarks.at, CliBookmarksCfg, .at = at, .path_out = path, .line_out = &line); at += 1u)
    {
        // the row's label and its word are the path, a colon and the line from 1, which the open reads as its place
        char place[CLI_PATH_MAX_LEN + 16u];
        VerbaLinea placed = {place, sizeof(place), 0ULL};
        mmgr_line_put(&placed, path);
        mmgr_line_ch(&placed, ':');
        mmgr_line_decimal(&placed, (unsigned long long)line + 1ULL, 1u);
        (void)mmgr_line_finish(&placed);
        cli_menus_own_row(&(CliMenusCfg){.item = &(CliItem){place, "file-open", "", place, "", "", 0, 0, 0, 0, 0u}});
    }
    cli_menus_own_open(&(CliMenusCfg){.rows = NULL,
                                      .count = cli_menus_own_count(),
                                      .place = CLI_MENU_PLACE_POINT,
                                      .x = window->frame.editor.x,
                                      .y = window->frame.editor.y});
    EMBED_CALL(window_menus_positioned, GuiWindowCtx, .window = window);
    return 1;
}

// Print and Print Here for the displayed file. Print opens the print's form over the editor, its path the file's own
// with .pdf after it where the form has none. Print Here prints with the form's settings, and a notice tells where the
// PDF went or why it failed. 1 where `name` is one of them
int window_print_run(const GuiWindowCtx *args)
{
    const int here = EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "print-here");
    if (!here && !EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "print"))
    {
        return 0;
    }
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((key == NULL) || !EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window,
                                     .value_out = path, .row_out = &row))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("print.no-file"), .failed = 1});
        return 1;
    }
    char whole[CLI_PATH_MAX_LEN];
    VerbaLinea pdf = {whole, sizeof(whole), 0ULL};
    mmgr_line_put(&pdf, (cli_command_line_root() != NULL) ? cli_command_line_root() : "");
    mmgr_line_ch(&pdf, '/');
    mmgr_line_put(&pdf, path);
    mmgr_line_put(&pdf, ".pdf");
    EMBED_CALL(gui_printform_set, GuiPrintformCfg, .key = key, .title = path,
               .path = (mmgr_line_finish(&pdf) != 0ULL) ? whole : NULL);
    if (!here)
    {
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_printform_table,
                   .frame = &args->window->frame);
        return 1;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int printed = EMBED_CALL(gui_printform_print, GuiPrintformCfg, .err_msg = &err_msg);
    cli_notice_post(&(CliNoticesCfg){
        .text =
            printed ? whole : ((mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.print-failed")),
        .failed = !printed});
    return 1;
}

// Export as PDF for the displayed TeX file. Its PDF goes beside it, with .pdf in place of the file's ending, and a
// notice tells where the PDF went or why it failed. 1 where `name` is the command
int window_export_run(const GuiWindowCtx *args)
{
    if (!EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "export-as-pdf"))
    {
        return 0;
    }
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((key == NULL) || !EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = args->window,
                                     .value_out = path, .row_out = &row))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("editor.no-file"), .failed = 1});
        return 1;
    }
    // the file's ending starts at the last dot after the last slash, and a name with no dot keeps all of it
    const char *const slash = cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path), .byte = '/'});
    const char *const dot = cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path), .byte = '.'});
    const size_t stem = ((dot != NULL) && ((slash == NULL) || (dot > slash)))
                            ? (size_t)(dot - path)
                            : cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)});
    char whole[CLI_PATH_MAX_LEN];
    VerbaLinea pdf = {whole, sizeof(whole), 0ULL};
    mmgr_line_put(&pdf, (cli_command_line_root() != NULL) ? cli_command_line_root() : "");
    mmgr_line_ch(&pdf, '/');
    (void)mmgr_line_put_n(&pdf, path, stem);
    mmgr_line_put(&pdf, ".pdf");
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int written = 0;
    if (mmgr_line_finish(&pdf) == 0ULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "command-line-files.cannot-write",
                                         .out = &err_msg,
                                         .names = (const char *const[]){"file"},
                                         .values = (const char *const[]){path},
                                         .count = 1u});
    }
    else
    {
        // the files that the text reads come from the folder of its file, and its PDF goes in that folder too
        char folder[CLI_PATH_MAX_LEN];
        const char *const last = cellul.chr_last(&(CatenaFinitaCfg){.src = whole, .cap = sizeof(whole), .byte = '/'});
        const size_t folder_length = (last != NULL) ? (size_t)(last - whole) : 0u;
        memor.cpy(&(MemoriaCfg){.dst = folder, .src = whole, .bytes = folder_length});
        folder[folder_length] = '\0';
        // the rules of LaTeX come from the language plugin of the text's file
        char plugin[CLI_NAME_MAX_LEN];
        const int named = EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg, .path = path,
                                     .id_out = plugin);
        written = EMBED_CALL(cli_latex_pdf.exported, CliLatexPdfCfg, .key = key, .path = whole, .folder = folder,
                             .plugin = named ? plugin : NULL, .title = path, .err_msg = &err_msg);
    }
    (void)mmgr_line_finish(&err_msg);
    cli_notice_post(&(CliNoticesCfg){.text = written ? whole : why, .failed = !written});
    return 1;
}

// whether `name` is a command that the quick open reads, each with the box it opens
int window_quick_is(const GuiWindowCtx *args)
{
    static const char *const s_quick_commands[] = {
        "palette", "file", "symbol", "line", "symbol-in-workspace", "quick-open", "quick-open-recent"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_quick_commands,
                      .count = sizeof(s_quick_commands) / sizeof(s_quick_commands[0]));
}

// Git Blame's history of the displayed view's file, NULL while the switch is off. It is a cell of the persistent
// tier, unzeroed, because it lives across frames while the switch is on, and no caller holds it. Then the key of the
// view the history is for, empty where the next step reads it again
CliLineHistory *g_window_line_history;
char g_window_line_history_key[CLI_NAME_MAX_LEN];

// Git Blame turned `on` or off. Off gives the history's cells back. On takes the history's cell, and the next step
// fills it. 1, or 0 where the cellblock cannot meet the cell
int window_line_history_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    window->editor.history = NULL;
    g_window_line_history_key[0] = '\0';
    if (!args->on)
    {
        if (g_window_line_history != NULL)
        {
            EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &g_window_line_history->text);
            g_platform_guard->buf_release(g_window_line_history, g_cli_view_owner);
        }
        g_window_line_history = NULL;
        return 1;
    }
    if (g_window_line_history == NULL)
    {
        g_window_line_history =
            g_platform_guard->persistent_buf_alloc(sizeof(*g_window_line_history), g_cli_view_owner);
        if (g_window_line_history == NULL)
        {
            return 0;
        }
        g_window_line_history->text = (CliGitText){0};
    }
    return 1;
}

// The file's path under the tree, and whether git read its history
typedef struct
{
    const char *path;
    int read;
} WindowLineHistoryRead;

// The view's whole text, as the editor holds it, read by git into Git Blame's history. A file that git cannot read
// has none, and a notice tells why
static void window_line_history_text(const CliEachTextLengthCfg *args)
{
    WindowLineHistoryRead *const read = args->context;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    read->read = EMBED_CALL(cli_git_length.line_history, CliGitLengthCfg, .root = cli_command_line_root(),
                            .file = read->path, .text_text = args->text, .length = args->length,
                            .found_line_history_pointer = g_window_line_history, .err_msg = &err_msg);
    if (!read->read && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
    }
}

// The formatter's line width of the editor's file read again where the file is not the one it is for. The file's
// language comes from its extension, and the width from the project's settings for that language's formatter. A file
// with no formatter, or no file, has no width
void window_margin_step(const GuiWindowCtx *args)
{
    static char s_margin_path[CLI_PATH_MAX_LEN];
    GuiEditor *const editor = &args->window->editor;
    const char *const path = (editor->path != NULL) ? editor->path : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = s_margin_path, .other = path, .cap = CLI_PATH_MAX_LEN}))
    {
        return;
    }
    VerbaLinea retained = {s_margin_path, sizeof(s_margin_path), 0ULL};
    mmgr_line_put(&retained, path);
    (void)mmgr_line_finish(&retained);
    editor->margin = 0u;
    const char *const root = cli_command_line_root();
    if ((path[0] == '\0') || (root == NULL))
    {
        return;
    }
    char full[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = path, .joined = full);
    char language[CLI_NAME_MAX_LEN];
    unsigned int width = 0u;
    if (EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = full, .id = language) &&
        EMBED_CALL(cli_format_path_language.width, CliFormatPathLanguageCfg, .path = full, .language = language,
                   .width = &width))
    {
        editor->margin = width;
    }
    args->window->pending = 1;
}

// Git Blame's history read again where the displayed view is not the one it is for
void window_line_history_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    if ((g_window_line_history == NULL) || (key == NULL) ||
        cellul.eq(&(CatenaFinitaCfg){.src = key, .other = g_window_line_history_key, .cap = CLI_NAME_MAX_LEN}))
    {
        window->editor.history = (key == NULL) ? NULL : window->editor.history;
        return;
    }
    VerbaLinea retained = {g_window_line_history_key, sizeof(g_window_line_history_key), 0ULL};
    mmgr_line_put(&retained, key);
    (void)mmgr_line_finish(&retained);
    window->editor.history = NULL;
    window->pending = 1;
    char path[CLI_PATH_MAX_LEN];
    // the view displayed is among the views
    if (!cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)cli_view_displayed(), .path_out = path}))
    {
        return;
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &g_window_line_history->text);
    WindowLineHistoryRead read = {path, 0};
    (void)EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = key, .each = window_line_history_text,
                     .context = &read);
    window->editor.history = read.read ? g_window_line_history : NULL;
}

// Whether `name` is one of the File menu's commands. They make a folder or a repository in the tree, and open a folder
// or a cloned repository in a window of its own. They begin a project from a template, and keep the tree as one. Then
// come the trust question, and auto save as a switch and setting. Then the plugins read again and the tree's
// environment set. Last, a file or a folder from another place added beside the tree or taken away, and the code
// page of a zip's names
int window_file_is(const GuiWindowCtx *args)
{
    static const char *const s_file_commands[] = {"create-file",    "create-folder",   "create-repository",
                                                  "open-file",      "open-folder",     "open-folder-window",
                                                  "create-project", "retain-template", "manage-workspace-trust",
                                                  "auto-save",      "auto-save-delay", "format-on-save",
                                                  "trim",           "final-newline",   "reload-plugins",
                                                  "environment",    "open-remote",     "open-repository",
                                                  "add-file",       "add-folder",      "file-remove",
                                                  "open-workspace", "file-names"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_file_commands,
                      .count = sizeof(s_file_commands) / sizeof(s_file_commands[0]));
}

// the path `name` as a whole path into `value_out`, sized CLI_PATH_MAX_LEN: as it is where it starts at a root, else
// under the tree's top. Another path with no tree open is empty, as cli_full makes it
void window_path_whole(const GuiWindowCtx *args)
{
    const char *const name = args->name;
    const int whole = EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = name) != 0ULL;
    const char *const root = cli_command_line_root();
    VerbaLinea line = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
    if (whole || (root != NULL))
    {
        mmgr_line_put(&line, whole ? "" : root);
        mmgr_line_put(&line, whole ? "" : "/");
        mmgr_line_put(&line, name);
    }
    (void)mmgr_line_finish(&line);
}

// a notice of the message with the ID `key`, with `name` in its place {name}. The notice is a failure where `on` is 1
void window_joined_notice(const GuiWindowCtx *args)
{
    char said[CLI_ERR_MSG_MAX_LEN + 256u];
    VerbaLinea line = {said, sizeof(said), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = args->key,
                                     .out = &line,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    (void)mmgr_line_finish(&line);
    cli_notice_post(&(CliNoticesCfg){.text = said, .failed = args->on});
}

// a notice of the failure with the message ID `key`, with why, `name`, in its place {name}
void window_failed_notice(const GuiWindowCtx *args)
{
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = args->key, .name = args->name, .on = 1);
}

// The folder `at` of the workspace file at `name`, a file in the .code-workspace form. That is the `path` of the item
// `at` of its `folders` array, a whole path or one from the file's own folder. It goes into `value_out`, sized for
// CLI_PATH_MAX_LEN. 1, or 0 where the file has no such folder
int window_workspace_folder(const GuiWindowCtx *args)
{
    CliJson json;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int top =
        EMBED_CALL(cli_json_tree_err_msg.json_file_alloc, CliJsonTreeErrMsgCfg, .json = &json, .path = args->name,
                   .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_view_owner);
    const unsigned int folders = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = top, .name = "folders");
    const unsigned int item = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = &json, .array = folders, .index = args->at);
    unsigned long long length = 0ULL;
    const char *const path =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                      .object = item, .name = "path"),
                   .length_pointer = &length);
    char given[CLI_PATH_MAX_LEN];
    VerbaLinea given_line = {given, sizeof(given), 0ULL};
    if (path != NULL)
    {
        mmgr_line_put_n(&given_line, path, length);
    }
    int found = (path != NULL) && (length != 0ULL) && (mmgr_line_finish(&given_line) != 0ULL);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    if (found)
    {
        VerbaLinea line = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
        // a path that is not whole starts at the workspace file's own folder, the file's path to its last separator
        if (EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = given) == 0ULL)
        {
            const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_PATH_MAX_LEN});
            mmgr_line_put_n(
                &line, args->name,
                whole - cellul.span_not_last(&(CatenaFinitaCfg){.src = args->name, .cap = whole, .other = "/\\"}));
        }
        mmgr_line_put(&line, given);
        found = mmgr_line_finish(&line) != 0ULL;
    }
    return found;
}

// The folders after the first of the workspace file that ORIOR_WORKSPACE names, each beside the tree as a mount. The
// window that Open Workspace starts reads them as it starts. A folder that is not there gets a notice
void window_workspace_mounted(void)
{
    char workspace[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_WORKSPACE",
                    .value_out = workspace, .capacity = sizeof(workspace)) ||
        (workspace[0] == '\0'))
    {
        return;
    }
    char folder[CLI_PATH_MAX_LEN];
    for (unsigned int at = 1u;
         EMBED_CALL(window_workspace_folder, GuiWindowCtx, .name = workspace, .at = at, .value_out = folder); at += 1u)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        char mounted[CLI_NAME_MAX_LEN];
        if (!EMBED_CALL(cli_path_err_msg_name_internal.mount, CliPathErrMsgNameCtx, .path = folder, .err_msg = &err_msg,
                        .name_out = mounted))
        {
            why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-cannot-add-workspace",
                       .name = why);
        }
    }
}

// The file that ORIOR_FILE names, opened in `window` as it starts. Open in New Window starts the window with it
void window_file_started(const GuiWindowCtx *args)
{
    char file[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_FILE",
                   .value_out = file, .capacity = sizeof(file)) &&
        (file[0] != '\0'))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = file, .place = NULL);
    }
}

// This program started again on the tree at `name`, a window of its own. Where `value` is not NULL, it is the workspace
// file that the window reads its other folders from. Where `count` is 1, the first of `words` is a file that the window
// opens at its start. 1, or 0 with a notice
int window_folder_window_open(const GuiWindowCtx *args)
{
    char program[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("window.no-executable"), .failed = 1});
        return 0;
    }
    // The program starts with no words, and thus no window on the tree takes its start. The start takes out a setting
    // with no value, and the new window does not get this window's setting
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[3] = {{"ORIOR_ROOT", args->name},
                                         {"ORIOR_WORKSPACE", args->value},
                                         {"ORIOR_FILE", (args->count != 0u) ? args->words[0] : NULL}};
    PlatformProgram spawned;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .words = words, .folder = args->name,
                    .settings = settings, .count = 3u, .detached = 1, .spawned = &spawned, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-could-not-open", .name = why);
        return 0;
    }
    return 1;
}

// This program started again on the far tree that the first word names, in a window of its own in the remote mode. The
// word is `user@host:folder`, `docker:container:folder` or `wsl:distribution:folder`. 1, or 0 with a notice
int window_remote_window_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliLinkAddress address;
    if (args->count == 0u)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("remote.address-needed"), .failed = 1});
        return 0;
    }
    if (!EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = args->words[0], .address_out = &address,
                    .err_msg = &err_msg) ||
        (address.way == CLI_LINK_LOCAL))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("remote.address-needed"), .failed = 1});
        return 0;
    }
    char program[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_capacity_internal.program_own, CliPathCapacityCtx, .path_out = program,
                    .capacity_bytes = sizeof(program)))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("window.no-executable"), .failed = 1});
        return 0;
    }
    const char *const words[2] = {program, NULL};
    const PlatformSetting settings[1] = {{"ORIOR_REMOTE", args->words[0]}};
    PlatformProgram spawned;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .words = words, .settings = settings,
                    .count = 1u, .detached = 1, .spawned = &spawned, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-could-not-open", .name = why);
        return 0;
    }
    return 1;
}

// the folder `name` picked by the reader where no word named one, into `value_out`: 1, or 0 where the reader chose none
int window_folder_wanted(const GuiWindowCtx *args)
{
    if (args->count != 0u)
    {
        EMBED_CALL(window_path_whole, GuiWindowCtx, .name = args->words[0], .value_out = args->value_out);
        return 1;
    }
    return EMBED_CALL(cli_path_capacity_internal.file_pick, CliPathCapacityCtx, .path_out = args->value_out,
                      .capacity_bytes = CLI_PATH_MAX_LEN, .type = CLI_PICK_FOLDER);
}

// A file of orior's own outside the tree, at the whole path `name`, opened in a tab. The file goes beside the tree as a
// mount, and the tab opens it as `@` and the mount's name. A file mounted before keeps its name. The call posts a
// notice where it cannot mount the file
void window_own_file_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char mounted[CLI_NAME_MAX_LEN + 1u];
    mounted[0] = '@';
    if (!EMBED_CALL(cli_path_err_msg_name_internal.mount, CliPathErrMsgNameCtx, .path = args->name, .err_msg = &err_msg,
                    .name_out = mounted + 1))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-cannot-open-file", .name = why);
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = mounted, .place = NULL);
}

// the places of the ring of the ended threads as a shift
#define GUI_WINDOW_ENDS_SHIFT 2u

// The ended threads of the clone and the picker: a ticket ring of embedded_types over its places, behind its
// turnstiles. A thread pushes its record under the next ticket as its last act, and the window's step pops them in
// order. The wake moves at each pop. The window's thread alone reads and writes the next ticket that it pops
static EmbedTicketRingSlot s_end_slots[1u << GUI_WINDOW_ENDS_SHIFT];
static EmbedTicketRing s_ends = {.mask = (1u << GUI_WINDOW_ENDS_SHIFT) - 1u, .slots = s_end_slots};
static EmbedTurnstiles s_end_turnstiles;
static embed_atomic_u32 s_end_ticket;
static embed_u32 s_end_taken;
static CliWake s_end_wake = CLI_WAKE_INIT;

// The record `record` pushed on the ring of the ended threads under the next ticket. The thread waits while the place
// of the ticket holds the ticket of one lap before. Then the window wakes
static void window_end_pushed(void *record)
{
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_end_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_end_wake);
        // A clone and a picker each push one record and start no other until the step takes it. Thus two records
        // wait at most, and the ring's four places always hold room
        if (ticket_order_room(&s_ends, ticket)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_end_wake, // GCOVR_EXCL_LINE
                   .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the record as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)record;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, record, &found);
    if (g_window_woken != NULL)
    {
        g_window_woken();
    }
}

// The record of the next ended thread on the ring, which the window's step pops, and its place released. The record, or
// NULL where no thread ended
static void *window_end_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_ends, s_end_taken, &stamp))
    {
        return NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_end_turnstiles, address, &s_ends, stamp,
                     &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_end_turnstiles, &s_ends, stamp,
                     &found);
    s_end_taken += 1u;
    // the thread that waits for the room of its place
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_end_wake);
    return popped;
}

// The clone of File, Open, Repository, on a thread of its own: the address, and the folder that it clones into. Also
// why it failed, whether it cloned, its thread, and whether it is out until the step takes it. The window's thread
// alone reads and writes `out`. It writes the rest only while the clone is not out. The clone's thread writes `why`
// and `cloned`, and then pushes the record
typedef struct
{
    char url[CLI_PATH_MAX_LEN];
    char target[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    int cloned;
    CliThread thread;
    int out;
} GuiWindowClone;

static GuiWindowClone s_clone;

// a line of the progress of git, which the window does not show
static void window_clone_line(const CliEachLineEndedCfg *args)
{
    (void)args;
}

// the clone run on its own thread, with its record pushed on the ring of the ended threads as its last act
static void window_clone_run(void *context)
{
    GuiWindowClone *const clone = (GuiWindowClone *)context;
    VerbaLinea err_msg = {clone->why, sizeof(clone->why), 0ULL};
    clone->cloned = EMBED_CALL(cli_git_err_msg.clone, CliGitErrMsgCfg, .url = clone->url, .target = clone->target,
                               .progress_line = window_clone_line, .context = NULL, .err_msg = &err_msg);
    clone->why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
    window_end_pushed(clone);
}

// The repository at the address `name` cloned into its own folder under the repositories' folder of orior. Then it
// opens in a window of its own. A clone made before opens as it is. The clone runs on a thread of its own, and
// window_runs_ended_step opens it. 1, or 0 with a notice
int window_clone_open(const GuiWindowCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (s_clone.out)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("git.clone-running"), .failed = 1});
        return 0;
    }
    char parent[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_git_err_msg_folder.opened_parent, CliGitErrMsgFolderCfg, .folder = parent,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(cli_git_err_msg_folder.clone_folder, CliGitErrMsgFolderCfg, .url = args->name, .parent = parent,
                    .folder = s_clone.target, .err_msg = &err_msg))
    {
        why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-cannot-clone-repository",
                   .name = why);
        return 0;
    }
    char git[CLI_PATH_MAX_LEN];
    VerbaLinea git_line = {git, sizeof(git), 0ULL};
    mmgr_line_put(&git_line, s_clone.target);
    mmgr_line_put(&git_line, "/.git");
    if ((mmgr_line_finish(&git_line) != 0ULL) &&
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git))
    {
        return EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = s_clone.target);
    }
    // the copy cuts a text past its room and counts what it kept. Thus the length, read up to the room, says whether
    // the address fits
    if (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = sizeof(s_clone.url)}) == sizeof(s_clone.url))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("git.url-too-long"), .failed = 1});
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_clone.url, .src = args->name, .cap = sizeof(s_clone.url)});
    s_clone.thread = (CliThread){window_clone_run, &s_clone};
    s_clone.out = 1;
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_clone.thread))
    {
        s_clone.out = 0;
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("git.clone-not-started"), .failed = 1});
        return 0;
    }
    EMBED_CALL(window_joined_notice, GuiWindowCtx, .key = "window-runs.window-clones-repository-into",
               .name = s_clone.target, .on = 0);
    return 1;
}

// The system's picker for a command of File with no words, on a thread of its own. It holds the command, the kind of
// pick, the path that the user chose, and whether the user chose one. Then its thread, and whether it is out until the
// step takes it. The window's thread alone reads and writes `out`. It writes the rest only while the picker is not out.
// The picker's thread writes the path and `chosen`, and then pushes the record
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned int type;
    int chosen;
    CliThread thread;
    int out;
} GuiWindowPick;

static GuiWindowPick s_pick;

// the picker run on its own thread, with its record pushed on the ring of the ended threads as its last act
static void window_pick_run(void *context)
{
    GuiWindowPick *const pick = (GuiWindowPick *)context;
    pick->chosen = EMBED_CALL(cli_path_capacity_internal.file_pick, CliPathCapacityCtx, .path_out = pick->path,
                              .capacity_bytes = sizeof(pick->path), .type = pick->type);
    window_end_pushed(pick);
}

// The system's picker opened for the command `name` of File, with the kind of pick in `at`. The window goes on while
// the picker is open, and window_runs_ended_step runs the command on the path that the user chose. 1, or 0 with a
// notice
int window_pick_open(const GuiWindowCtx *args)
{
    if (s_pick.out)
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("window-runs.system-s-picker-open"), .failed = 1});
        return 0;
    }
    // a command's name past its room would run another command, and so it runs none
    if (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = sizeof(s_pick.name)}) == sizeof(s_pick.name))
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_pick.name, .src = args->name, .cap = sizeof(s_pick.name)});
    s_pick.type = args->at;
    s_pick.thread = (CliThread){window_pick_run, &s_pick};
    s_pick.out = 1;
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_pick.thread))
    {
        s_pick.out = 0;
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("dialog.picker-failed"), .failed = 1});
        return 0;
    }
    return 1;
}

void window_runs_ended_step(const GuiWindowCtx *args)
{
    for (const void *record = window_end_taken(); record != NULL; record = window_end_taken())
    {
        // The clone's end opens the repository in its own window, or tells why it failed
        if (record == &s_clone)
        {
            s_clone.out = 0;
            if (s_clone.cloned)
            {
                (void)EMBED_CALL(window_folder_window_open, GuiWindowCtx, .name = s_clone.target);
            }
            else
            {
                EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.window-cannot-clone-repository",
                           .name = s_clone.why);
            }
        }
        // The picker's end runs its command on the path that the user chose. A picker that the user closed with no
        // path ends with no notice. The clone and the picker alone push their records, and so this record is the
        // picker's
        else if (record == &s_pick) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            s_pick.out = 0;
            if (s_pick.chosen)
            {
                const char *const words[1] = {s_pick.path};
                (void)EMBED_CALL(window_file_run, GuiWindowCtx, .window = args->window, .name = s_pick.name,
                                 .words = words, .count = 1u);
                args->window->pending = 1;
            }
        }
    }
}

// the trust question asked in the dialog: Trust or Do not trust, the answer taken at the next tick
int window_trust_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const s_labels[2] = {cli_message("window-runs.trust"), cli_message("window-runs.do-not-trust")};
    int trusted = 0;
    const int answered = cli_trust_answer(&(CliTrustTreeCfg){.tree = cli_command_line_root(), .trusted = &trusted});
    const char *const body = !answered ? cli_message("window-runs.trust-ask")
                                       : cli_message(trusted ? "window-runs.trust-on" : "window-runs.trust-off");
    if (!EMBED_CALL(gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window,
                    .owner = (window->preferences.displayed && window->preferences.focused) ? CLI_VIEW_PREFERENCES
                                                                                            : CLI_VIEW_MAIN,
                    .title = cli_message("window-runs.trust-project"), .body = body, .labels = s_labels, .count = 2u,
                    .preferred = (answered && !trusted) ? 1u : 0u, .held = 0, .error = 0))
    {
        return 0;
    }
    window->trust_asked = 1;
    return 1;
}

// The trust question's answer, taken once the dialog ends. Trust or Do not trust goes into the store for the tree, and
// a close stores nothing
void window_trust_answered(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->trust_asked || (window->dialog_answer.type == GUI_DIALOG_NOTHING))
    {
        return;
    }
    const GuiDialogChange answer = window->dialog_answer;
    window->trust_asked = 0;
    window->dialog_answer = (GuiDialogChange){GUI_DIALOG_NOTHING, GUI_DIALOG_BUTTONS_MAX};
    if (answer.type != GUI_DIALOG_ANSWERED)
    {
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_trust_folder.answer_set, CliTrustFolderCfg, .folder = cli_command_line_root(),
                    .trusted_value = answer.button == 0u, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-runs.answer-could-not-retained", .name = why);
        return;
    }
    cli_notice_post(&(CliNoticesCfg){.text = (answer.button == 0u) ? cli_message("window-notice.trusted")
                                                                   : cli_message("window-notice.not-trusted"),
                                     .failed = 0});
    window->pending = 1;
}

// A script plugin's question of a right asked in the dialog: Allow or Do not allow. The window asks only while no
// dialog shows and no trust question waits. A dialog that does not open refuses the calls of that right
void window_rights_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (window->rights_asked || window->trust_asked || window->dialog.displayed)
    {
        return;
    }
    char title[CLI_NAME_MAX_LEN + 64u];
    char body[512];
    VerbaLinea titled = {title, sizeof(title), 0ULL};
    VerbaLinea bodied = {body, sizeof(body), 0ULL};
    if (!EMBED_CALL(cli_scripts_question_table.question, CliScriptsQuestionCfg, .title = &titled, .body = &bodied))
    {
        return;
    }
    (void)mmgr_line_finish(&titled);
    (void)mmgr_line_finish(&bodied);
    const char *const s_labels[2] = {cli_message("window-runs.allow"), cli_message("window-runs.do-not-allow")};
    window->rights_asked = EMBED_CALL(
        gui_window_dialog_asking.ask, GuiWindowDialogAskCfg, .window = window,
        .owner = (window->preferences.displayed && window->preferences.focused) ? CLI_VIEW_PREFERENCES : CLI_VIEW_MAIN,
        .title = title, .body = body, .labels = s_labels, .count = 2u, .preferred = 1u, .held = 0, .error = 0);
    if (!window->rights_asked)
    {
        EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = CLI_SCRIPTS_UNASKED);
    }
}

// The question's answer, taken once the dialog ends. Allow or Do not allow goes into the plugin's store, and a close
// stores nothing. Each call that waits on the right gets its answer
void window_rights_answered(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!window->rights_asked || (window->dialog_answer.type == GUI_DIALOG_NOTHING))
    {
        return;
    }
    const GuiDialogChange answer = window->dialog_answer;
    window->rights_asked = 0;
    window->dialog_answer = (GuiDialogChange){GUI_DIALOG_NOTHING, GUI_DIALOG_BUTTONS_MAX};
    const unsigned int given = (answer.type != GUI_DIALOG_ANSWERED) ? CLI_SCRIPTS_UNASKED
                               : (answer.button == 0u)              ? CLI_SCRIPTS_ALLOWED
                                                                    : CLI_SCRIPTS_REFUSED;
    EMBED_CALL(cli_scripts_question_table.answered, CliScriptsQuestionCfg, .answer = given);
    EMBED_CALL(window_preference_rights_read, GuiWindowCtx, .window = window);
    window->pending = 1;
}

// A script plugin's open, taken where one waits: the file opened in the editor at the place that the plugin named
void window_plugin_opened(const GuiWindowCtx *args)
{
    char path[CLI_PATH_MAX_LEN];
    CliPosition place = {0ULL, 0ULL};
    if (!EMBED_CALL(cli_scripts_window.opened, CliScriptsWindowCfg, .path_out = path, .line_out = &place.line,
                    .column_out = &place.col))
    {
        return;
    }
    EMBED_CALL(window_file_open, GuiWindowCtx, .window = args->window, .name = path, .place = &place);
    args->window->pending = 1;
}

// the Run pane's row commands run here: whether `name` is one
int window_jobs_is(const GuiWindowCtx *args)
{
    static const char *const s_jobs_commands[] = {
        "stop",          "job-start",   "job-stop",        "job-edit",
        "job-copy-path", "output-copy", "output-copy-all", "output-select-all"};
    return EMBED_CALL(window_name_among, GuiWindowCtx, .name = args->name, .words = s_jobs_commands,
                      .count = sizeof(s_jobs_commands) / sizeof(s_jobs_commands[0]));
}

// The Run menu's Stop stops the displayed run where it goes on.
//
// A job's commands with its id as the first of `words`, `count` of them. Start chooses the job, saves the tabs and
// starts it. Stop chooses it and stops its run. Edit opens the job's file, and Copy path copies the file's path.
//
// A line's Copy copies the line of the row that the word numbers. Copy all copies each line of the displayed run, each
// ended. Select all selects each line of the displayed run, and Copy then copies them all. 1 where one ran, 0 where
// the window refused it with a notice
int window_jobs_run(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const name = args->name;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "stop"))
    {
        return EMBED_CALL(cli_job_runs_run.stop, CliJobRunsRunCfg, .root = cli_command_line_root());
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-select-all"))
    {
        cli_job_runs_select_all();
        if (!cli_job_runs_selected())
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("runs.none-shown"), .failed = 1});
        }
        window->pending = 1;
        return cli_job_runs_selected();
    }
    // Copy of a line while Select all holds the lines copies each line, as Copy all does
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy-all") ||
        (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy") && cli_job_runs_selected()))
    {
        // the lines go in a cell of the temporary tier for this call alone
        PlatformText text;
        platform_text_begun(&text, GUI_WINDOW_CLIPBOARD_BYTES, platform_place_g_cli_view_owner,
                            PLATFORM_TIER_TEMPORARY);
        const unsigned int rows = EMBED_CALL(cli_job_runs_row.rows, CliJobRunsRowCfg, .row_at = 0u);
        for (unsigned int row = 0u; (text.cell != NULL) && (row < rows); row += 1u)
        {
            CliJobRunLine line;
            if (EMBED_CALL(cli_job_runs_row.line, CliJobRunsRowCfg, .row_at = row, .line_out = &line))
            {
                mmgr_line_put_n(&text.line, line.text, line.length);
                mmgr_line_ch(&text.line, '\n');
            }
        }
        const unsigned long long length = (text.cell != NULL) ? mmgr_line_finish(&text.line) : 0ULL;
        if (length != 0ULL)
        {
            (void)cli_clipboard_text_write(&(CliSizeTextCtx){.size = length, .text = platform_text_bytes(&text)});
        }
        platform_text_ended(&text);
        if (length == 0ULL)
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("runs.nothing-to-copy"), .failed = 1});
        }
        return length != 0ULL;
    }
    if (args->count == 0u)
    {
        return EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = name);
    }
    const char *const first = args->words[0];
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "output-copy"))
    {
        const char *stop = NULL;
        const unsigned long long row = cellul.to_ulong(&(TransfiguroCfg){.src = first, .end = &stop});
        CliJobRunLine line;
        // the row's number is far inside what an unsigned int counts where the store has such a row
        if ((stop == first) || (row > 0xffffffffULL) ||
            !EMBED_CALL(cli_job_runs_row.line, CliJobRunsRowCfg, .row_at = (unsigned int)row, .line_out = &line))
        {
            cli_notice_post(&(CliNoticesCfg){.text = cli_message("runs.not-output-line"), .failed = 1});
            return 0;
        }
        (void)cli_clipboard_text_write(&(CliSizeTextCtx){.size = line.length, .text = line.text});
        return 1;
    }
    const int copy_path = EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-copy-path");
    char path[CLI_PATH_MAX_LEN];
    path[0] = '\0';
    // the job already chosen keeps its form, the values typed in it among them
    const int chosen_already =
        cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_job_runs_run.chosen, CliJobRunsRunCfg, .root = NULL),
                                     .other = first,
                                     .cap = CLI_PATH_MAX_LEN});
    if (!EMBED_CALL(cli_job_runs_row.choose, CliJobRunsRowCfg, .id = first, .path_out = path,
                    .chosen_stays = copy_path || chosen_already))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("jobs.unknown-id"), .failed = 1});
        return 0;
    }
    if (copy_path)
    {
        EMBED_CALL(window_clipboard_put, GuiWindowCtx, .name = path);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-edit"))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = path, .place = NULL);
        return 1;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = name, .key = "job-stop"))
    {
        return EMBED_CALL(cli_job_runs_run.stop, CliJobRunsRunCfg, .root = cli_command_line_root());
    }
    window_save_all(window);
    return EMBED_CALL(cli_job_runs_run.start, CliJobRunsRunCfg, .root = cli_command_line_root());
}
