// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_item_states.c: whether an item of the menus is off and whether it has its check mark, from the view on
// display and the panes (window_item_states.h)
#include "window_item_states.h"
#include "gui_chrome.h"
#include "gui_frames.h"
#include "gui_work.h"
#include "window_frame.h"
#include "window_own.h"

// The displayed view's file under the tree into `value_out`, sized for PATH_MAX_LEN, and its cursor's line from 0
// into `row`. 1, or 0 where the window shows no file's view
int window_displayed_place(const GuiWindowCtx *args)
{
    const int displayed = editor_view_displayed();
    const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    // the view displayed is among the views where it is not negative
    if ((displayed < 0) || (frame == EMBED_NULL) ||
        !view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = args->value_out}))
    {
        return 0;
    }
    *args->row_out = frame->cursor.line;
    return 1;
}

// whether the file on display opens as the language `name`, by the table of the plugins
static int window_displayed_language(const GuiWindowCtx *args)
{
    char path[PATH_MAX_LEN];
    char language[NAME_MAX_LEN];
    unsigned long long row = 0ULL;
    return (window_own_read() != EMBED_NULL) &&
           EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window_own_read(), .value_out = path,
                      .row_out = &row) &&
           EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language) &&
           cellul.eq(&(CatenaFinitaCfg){.src = language, .other = args->name, .cap = NAME_MAX_LEN});
}

// whether the window shows the view of a file, as Go to Symbol in File reads its outline
static int window_displayed_file(const GuiWindowCtx *args)
{
    (void)args;
    char path[PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    return (window_own_read() != EMBED_NULL) &&
           EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window_own_read(), .value_out = path,
                      .row_out = &row);
}

// whether the view on display has changes against its file as the last commit has it
static int window_displayed_changes(const GuiWindowCtx *args)
{
    (void)args;
    const char *const displayed = gui_frames.displayed_key();
    unsigned int count = 0u;
    if (displayed != EMBED_NULL)
    {
        (void)EMBED_CALL(cli_document_change.find, CliChangeCfg, .key = displayed, .at = 0u, .count_out = &count);
    }
    return count != 0u;
}

// whether the view over the editor is the diff view or the merge view, which step from change to change
int window_work_compares(const GuiWindowCtx *args)
{
    (void)args;
    return (window_own_read() != EMBED_NULL) && ((gui_work.view()->open == gui_diffview_work_table()) ||
                                                 (gui_work.view()->open == gui_mergeview_work_table()));
}

// The menus' answer to whether an item is off. It is off where it needs a file open and none is, or text chosen in the
// terminal and none is. It is off where it needs the view on display changed and it is not, or any view changed and
// none is. It is off where it needs a file of SQL, of requests or of TeX on display and the file is not of it.
//
// It is off where it needs a file's view on display and none is. It is off where it needs changes, the view on display
// has none, and no diff view or merge view is over the editor. It is off where it needs a compare and no diff view or
// merge view is over the editor.
//
// Play and Retain are off with no macro recorded. A step of the Debug pane's bar is off where the bar has it off. Start
// of the Run menu is off with no job chosen, and its Stop with no displayed run that goes on. Else it is off where the
// reader can never choose it
int window_item_disabled(const CommandLineItem *item)
{
    const char *const needs = item->needs;
    const int needs_language = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "sql") ||
                               EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tex") ||
                               EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "http");
    const int needs_editor = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "editor") ||
                             EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tab");
    const int needs_chosen = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "terminal-chosen");
    const int needs_displayed_changed = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changed-active");
    const int needs_changed = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changed");
    const int never = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "never");
    const int needs_tabs = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "tabs");
    const int needs_others = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "others");
    int changed = 0;
    const unsigned int count = editor_view_count();
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        changed = changed || (editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) && cli_tab_commands_changed(key));
    }
    const char *const displayed = gui_frames.displayed_key();
    const int displayed_changed = (displayed != EMBED_NULL) && cli_tab_commands_changed(displayed);
    // a step of the Debug pane's bar is off where the bar has it off
    DebugBarItem step;
    const unsigned int step_at = EMBED_CALL(debug_pane_bar.named, DebugPaneBarCfg, .name = item->command);
    const int step_off = (step_at < DEBUG_STEPS) &&
                         EMBED_CALL(debug_pane_bar.item, DebugPaneBarCfg, .at = step_at, .item = &step) &&
                         !step.enabled;
    // the Run menu's Start needs a chosen job, and its Stop a displayed run that goes on
    const int needs_job = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "job");
    const int needs_live = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "live");
    const int job_off =
        needs_job && (EMBED_CALL(job_runs_run.chosen, JobRunsRunCfg, .root = command_line_root())[0] == '\0');
    const int live_off = needs_live && !EMBED_CALL(job_runs_run.live, JobRunsRunCfg, .root = command_line_root());
    const int needs_file = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "text");
    const int needs_changes = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "changes");
    const int needs_compares = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "compares");
    const int needs_macro = EMBED_CALL(window_is, GuiWindowCtx, .name = needs, .key = "macro");
    const int macro_off = needs_macro && (cli_macro_commands_text()[0] == '\0');
    return never || step_off || job_off || live_off || macro_off || (needs_editor && (count == 0u)) ||
           (needs_file && !EMBED_CALL(window_displayed_file, GuiWindowCtx, .at = 0u)) ||
           (needs_changes && !EMBED_CALL(window_displayed_changes, GuiWindowCtx, .at = 0u) &&
            !EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u)) ||
           (needs_compares && !EMBED_CALL(window_work_compares, GuiWindowCtx, .at = 0u)) ||
           (needs_tabs && (count == 0u)) || (needs_others && (count < 2u)) ||
           (needs_chosen && !terminal_tabs_checked(&(TerminalTabsCfg){.name = needs})) ||
           (needs_displayed_changed && !displayed_changed) || (needs_changed && !changed) ||
           (needs_language && !EMBED_CALL(window_displayed_language, GuiWindowCtx, .name = needs));
}

// The menus' answer to the state an item shows. Reduce Motion shows the saved setting or the system's wish, and Do Not
// Disturb shows while it stops the notices. Then the terminal's own
int window_item_checked(const CommandLineItem *item)
{
    const char *const checks = item->checks;
    int on = 0;
    if ((checks != EMBED_NULL) &&
        EMBED_CALL(cli_view_switches.checked, CliViewSwitchesCfg, .name = checks, .on_out = &on))
    {
        return on;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = WINDOW_PREFERENCES_REDUCE_KEY))
    {
        return (window_own_read() != EMBED_NULL) &&
               (gui_chrome_record.state()->motion_saved || gui_chrome_record.state()->motion_system);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "do-not-disturb"))
    {
        return notices_focused();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_AUTHORS_KEY))
    {
        return EMBED_CALL(cli_git_log.authors, CliGitLogCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = CLI_CRUMBS_KEY))
    {
        return EMBED_CALL(cli_crumbs.displayed, CliCrumbsCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = GUI_WINDOW_FUZZY_KEY))
    {
        return cli_quick_fuzzy();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "git-blame"))
    {
        return cli_line_history_on();
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "split"))
    {
        return view_beside() >= 0;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "tool-shown"))
    {
        // a tool window's row carries the tool's name as its word
        return (window_own_read() != EMBED_NULL) &&
               EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window_own_read(),
                          .at = EMBED_CALL(window_tool_named, GuiWindowCtx, .name = item->args));
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "parallel-tests"))
    {
        return EMBED_CALL(cli_tests_pane.parallel, CliTestsPaneCfg, .at = 0u);
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = checks, .key = "macro-recording"))
    {
        return cli_macro_commands_records();
    }
    return terminal_tabs_checked(&(TerminalTabsCfg){.name = checks});
}
