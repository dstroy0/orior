// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_wakes.c: the time until the next work of the window (window_wakes.h)
#include "window_wakes.h"
#include "gui_chrome.h"
#include "gui_preferences.h"
#include "gui_tab_beads.h"
#include "window_frame.h"
#include "wordmark.h"

// the deadline that set the last wait, its place among gui_window_timeout_ms's deadlines, GUI_WINDOW_WAKES for none
static unsigned int s_wake_source = GUI_WINDOW_WAKES;

unsigned int gui_window_timeout_source(void)
{
    return s_wake_source;
}

unsigned long long window_timeout_ms_called(const GuiWindowInputCfg *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned long long now_ms = clock_milliseconds();
    // the chrome's deadlines, the tab beads with the chrome's beads
    unsigned long long chrome[WINDOW_CHROME_WAKES];
    EMBED_CALL(gui_chrome.deadlines, WindowChromeCfg, .buttons_more_read = gui_tab_beads.state(),
               .deadlines_out = chrome, .time_ms = now_ms);
    const unsigned long long deadlines[] = {
        chrome[WINDOW_CHROME_WAKE_CLAIM],
        // the editor's scroll steps at the next frame while it moves or the autoscroll runs
        (gui_scroll.state()->moving || gui_scroll.state()->autoscroll) ? now_ms + 1ULL : 0ULL,
        chrome[WINDOW_CHROME_WAKE_SLIDE],
        chrome[WINDOW_CHROME_WAKE_GROUND],
        gui_preferences_record.state()->preferences.displayed
            ? EMBED_CALL(window_preferences_view.deadline_ms, WindowPreferencesViewCfg)
            : 0ULL,
        EMBED_CALL(gui_dialog_window.deadline_ms, DialogWindowCfg),
        EMBED_CALL(wordmark_reads.next_deadline_ms, WordmarkReadCfg, .now_ms = now_ms),
        gui_caret.deadline_ms(),
        chrome[WINDOW_CHROME_WAKE_SIDES],
        // the circle's clock stops while the window is off screen, and a wake from a module's thread starts it as any
        // wake does
        gui_chrome_record.state()->off_screen
            ? 0ULL
            : EMBED_CALL(window_busy.next_deadline_ms, BusyCfg, .now_ms = clock_milliseconds()),
        servers_panels_due_ms(),
        terminal_tabs_next_ms(),
        notices_due_ms(),
        menus_rest_due(),
        EMBED_CALL(cli_runs_pane.deadline_ms, CliRunsPaneCfg, .root = command_line_root(),
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = gui_runs_pane_table())),
        EMBED_CALL(cli_search_pane.deadline_ms, CliSearchPaneCfg, .at = 0u),
        EMBED_CALL(cli_git_log.deadline_ms, CliGitLogCfg, .at = 0u),
        EMBED_CALL(cli_preview.deadline_ms, CliPreviewCfg, .now_ms = now_ms),
        EMBED_CALL(comms_pane.deadline_ms, CommsPaneCfg,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = gui_comms_pane_table())),
        EMBED_CALL(debug_pane_view.deadline_ms, DebugPaneViewCfg, .now_ms = now_ms),
        EMBED_CALL(cli_profile_pane.deadline_ms, CliProfilePaneCfg, .now_ms = now_ms),
        EMBED_CALL(window_tip_read.deadline_ms, TipCfg),
        chrome[WINDOW_CHROME_WAKE_BEAD],
        // the overseer's next tick while it has a record, or the next half blink while a dot blinks
        EMBED_CALL(process_overseer.due_ms, OverseerCfg, .now_ms = now_ms),
        window_hands.due_ms(),
        // the quick open asks for its rows again while the read of the tree runs
        EMBED_CALL(cli_quick.deadline_ms, CliQuickCfg, .at = 0u),
        // the Database tool's grid reads the rows the view reaches
        EMBED_CALL(cli_db_grid_step.deadline_ms, CliDbGridStepCfg, .now_ms = now_ms),
        // a save that goes on, or the end of the rest of auto save
        cli_save_commands_due_ms(now_ms),
    };
    _Static_assert((EMBED_SIZEOF(deadlines) / EMBED_SIZEOF(deadlines[0])) == GUI_WINDOW_WAKES,
                   "each deadline of the window needs its name in gui_window_wake_names");
    unsigned long long earliest = 0ULL;
    s_wake_source = GUI_WINDOW_WAKES;
    for (unsigned int index = 0u; index < (EMBED_SIZEOF(deadlines) / EMBED_SIZEOF(deadlines[0])); index += 1u)
    {
        if ((deadlines[index] != 0ULL) && ((earliest == 0ULL) || (deadlines[index] < earliest)))
        {
            earliest = deadlines[index];
            s_wake_source = index;
        }
    }
    if (earliest == 0ULL)
    {
        return 0ULL;
    }
    return (earliest > now_ms) ? earliest - now_ms : 1ULL;
}
