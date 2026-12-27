// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_starts.c: what the window reads back from the last session as it starts (window_starts.h)
#include "window_starts.h"
#include "gui_chrome.h"
#include "window_file_opens.h"
#include "window_frame.h"
#include "window_own.h"
#include "window_pane_events.h"
#include "window_starts.h"
#include "wordmark.h"

#include "../../cli/src/print/print_form.h"
#include "../../cli/src/requests/requests.h"

// What the name does in this session: it is on the first start in it, and goes home on any start after. The session on
// disk is `seconds logon`, and the boot time reads a few seconds either way from one start to the next
void window_wordmark_read(const GuiWindowCtx *args)
{
    char logon[GUI_WINDOW_LOGON_MAX_LEN];
    EMBED_CALL(capacity_logon_internal.logon_by_name, CapacityLogonCtx, .logon = logon,
               .capacity_bytes = EMBED_SIZEOF(logon));
    const unsigned long long booted = booted_seconds();
    char saved_text[GUI_WINDOW_LOGON_MAX_LEN + 64u];
    const char *const saved = state_entry_value(&(StateEntryCfg){.entries = args->entries,
                                                                 .key = GUI_WINDOW_WORDMARK_KEY,
                                                                 .out = saved_text,
                                                                 .capacity = EMBED_SIZEOF(saved_text)});
    int same = 0;
    if (saved != EMBED_NULL)
    {
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = POOL_BYTES});
        unsigned long long end = 0ULL;
        const unsigned long long then =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = saved, .at = 0ULL, .size = size, .end = &end);
        const unsigned long long apart = (then > booted) ? (then - booted) : (booted - then);
        same = (end < size) && (saved[end] == ' ') && (apart < GUI_WINDOW_SESSION_SECONDS) &&
               cellul.eq(&(CatenaFinitaCfg){.src = saved + end + 1ULL, .other = logon, .cap = EMBED_SIZEOF(logon)});
    }
    if (same)
    {
        EMBED_CALL(wordmark_still_table.land, WordmarkStillCfg);
    }
    else
    {
        EMBED_CALL(wordmark_frame.are, WordmarkFrameCfg, .now_ms = clock_milliseconds());
    }
    char text[GUI_WINDOW_LOGON_MAX_LEN + 32u];
    VerbaLinea now = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_decimal(&now, booted, 1u);
    mmgr_line_ch(&now, ' ');
    mmgr_line_put(&now, logon);
    if (mmgr_line_finish(&now) != 0ULL)
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_WORDMARK_KEY, .value = text);
    }
}

// the side_menu's group saved displayed, the tool of that name where its window is the side
void window_group_read(const GuiWindowCtx *args)
{
    char group_text[64];
    const char *const group = state_entry_value(&(StateEntryCfg){.entries = args->entries,
                                                                 .key = GUI_WINDOW_GROUP_KEY,
                                                                 .out = group_text,
                                                                 .capacity = EMBED_SIZEOF(group_text)});
    for (unsigned int at = 0u; (group != EMBED_NULL) && (at < cli_view_tools_count); at += 1u)
    {
        if ((EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &gui_chrome_record.state()->side_menu,
                        .at = at) == TOOL_DOCK_LEFT) &&
            cellul.eq(&(CatenaFinitaCfg){.src = cli_view_tools[at].name, .other = group, .cap = 32ULL}))
        {
            if (!EMBED_CALL(cli_view_panes_table.shown, CliViewPanesCfg, .at = at))
            {
                EMBED_CALL(cli_view_panes_table.turn, CliViewPanesCfg, .at = at);
            }
            // the pane is there as the window opens, with no slide
            (void)EMBED_CALL(gui_chrome_sides.follow, SidesCfg, .still = 1, .time_ms = clock_milliseconds());
        }
    }
    EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window_read = window_own_read(), .event = GUI_PANE_DISPLAYED);
}

void window_modules_begin(const WindowModulesCfg *args)
{
    cli_macro_commands_read(args->entries);
    EMBED_CALL(cli_view_layout.status_read, CliViewLayoutCfg, .entries = args->entries);
    cli_project_commands_begin(args->woken);
    cli_project_commands_mounted();
    EMBED_CALL(cli_tests_pane.begin, CliTestsPaneCfg, .woken = args->woken, .entries = args->entries);
    EMBED_CALL(cli_runs_pane.begin, CliRunsPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_search_pane.begin, CliSearchPaneCfg, .woken = args->woken, .entries = args->entries);
    EMBED_CALL(cli_git_log.begin, CliGitLogCfg, .woken = args->woken, .entries = args->entries);
    EMBED_CALL(cli_changes.begin, CliGitChangesCfg, .woken = args->woken);
    EMBED_CALL(cli_pane_commands.views, CliPaneCommandsCfg, .file_reread = window_file_reread);
    cli_save_commands_reread(window_file_reread);
    EMBED_CALL(cli_preview.begin, CliPreviewCfg, .entries = args->entries);
    EMBED_CALL(cli_crumbs.begin, CliCrumbsCfg, .entries = args->entries);
    EMBED_CALL(job_runs_woken.begin, JobRunsWokenCfg, .woken = args->woken);
    EMBED_CALL(debug_pane_view.begin, DebugPaneViewCfg, .root = args->root, .woken = args->woken);
    EMBED_CALL(cli_profile_pane.begin, CliProfilePaneCfg, .woken = args->woken);
    EMBED_CALL(cli_containers_pane.begin, CliContainersPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_requests_pane.begin, CliRequestsPaneCfg, .woken = args->woken);
    EMBED_CALL(cli_db_pane.begin, CliDbPaneCfg, .woken = args->woken);
    cli_print_form_begin(args->woken);
    EMBED_CALL(cli_breakpoints.begin, CliBreakpointsCfg, .root = args->root, .entries = args->entries);
    EMBED_CALL(cli_marks.begin, CliMarksCfg, .root = args->root, .entries = args->entries);
    EMBED_CALL(cli_bookmarks.begin, CliBookmarksCfg, .root = args->root, .entries = args->entries);
    EMBED_CALL(cli_comments.begin, CliCommentsCfg, .root = args->root, .entries = args->entries);
    EMBED_CALL(cli_forge_comments.begin, CliForgeCommentsCfg, .woken = args->woken);
    EMBED_CALL(cli_diff_view_option_on.begin, CliDiffViewOptionOnCfg, .entries = args->entries);
}
