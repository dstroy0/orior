// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_steps.c: the steps of a pass that write nothing to the window (window_steps.h)
#include "window_steps.h"
#include "gui_chrome.h"
#include "gui_frames.h"
#include "gui_given.h"
#include "gui_work.h"
#include "window_file_opens.h"
#include "window_frame.h"
#include "window_item_states.h"
#include "window_own.h"
#include "window_results.h"
#include "window_steps.h"
#include "window_view_frames.h"
#include "window_view_inputs.h"
#include "wordmark.h"

#include "../../cli/src/comms/cli_comms_command.h"
#include "../../cli/src/print/print_form.h"

void window_comments_step(const GuiWindowCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    unsigned long long length = 0ULL;
    if (!EMBED_CALL(cli_forge_comments.step, CliForgeCommentsCfg, .why_out = why, .length_out = &length))
    {
        return;
    }
    if (length != 0ULL)
    {
        notice_post(&(NoticesCfg){.text = why, .failed = 1});
    }
    gui_redraw.owe();
}

// The formatter's line width of the editor's file read again where the file is not the one it is for. The file's
// language comes from its extension, and the width from the project's settings for that language's formatter. A file
// with no formatter, or no file, has no width
void window_margin_step(const GuiWindowCtx *args)
{
    static char s_margin_path[PATH_MAX_LEN];
    const GuiEditor *const editor = EMBED_CALL(gui_editor_table.state, GuiEditorCfg);
    const char *const path = (editor->path != EMBED_NULL) ? editor->path : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = s_margin_path, .other = path, .cap = PATH_MAX_LEN}))
    {
        return;
    }
    VerbaLinea retained = {s_margin_path, EMBED_SIZEOF(s_margin_path), 0ULL};
    mmgr_line_put(&retained, path);
    (void)mmgr_line_finish(&retained);
    EMBED_CALL(gui_editor_set.margin, GuiEditorSetCfg, .value = 0u);
    const char *const root = command_line_root();
    if ((path[0] == '\0') || (root == EMBED_NULL))
    {
        return;
    }
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = full);
    char language[NAME_MAX_LEN];
    unsigned int width = 0u;
    if (EMBED_CALL(cli_format_table.language_get, CliFormatCfg, .path = full, .id = language) &&
        EMBED_CALL(cli_format_path_language.width, CliFormatPathLanguageCfg, .path = full, .language = language,
                   .width = &width))
    {
        EMBED_CALL(gui_editor_set.margin, GuiEditorSetCfg, .value = width);
    }
    gui_redraw.owe();
}

// The plugins' panels taken where one changed, and the window draws again. Where a panel came that did not show
// before, the Plugins tool opens in the panel at the work's foot
void window_plugin_panels(const GuiWindowCtx *args)
{
    const unsigned int changes = cli_scripts_panels_step();
    if (changes == 0u)
    {
        return;
    }
    gui_redraw.owe();
    for (unsigned int at = 0u; ((changes & CLI_SCRIPTS_PANELS_CAME) != 0u) && (at < cli_view_tools_count); at += 1u)
    {
        // the tools are fewer than an int counts
        if (cellul.eq(&(CatenaFinitaCfg){.src = cli_view_tools[at].name, .other = "plugins", .cap = 16ULL}) &&
            (gui_chrome_record.state()->side_menu.panes->foot != (int)at))
        {
            EMBED_CALL(window_own_tool_toggle, GuiWindowCtx, .at = at);
        }
    }
}

// The frame's telemetry line to the error stream: `frame <key> <view> line <cursor line> runs <count>`. Then up to
// eight of the cursor's row's runs as column:name, where `key` names what moved the frame. The harness reads it as it
// drives the window
void window_frame_telemetry(const GuiWindowCtx *args)
{
    const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    const char *const view = gui_frames.displayed_key();
    if (!cli_door_commands_telemetry() || (frame == EMBED_NULL) || (view == EMBED_NULL))
    {
        return;
    }
    const int on_frame = (frame->cursor.line >= frame->from) && ((frame->cursor.line - frame->from) < frame->count);
    // a row of the frame is far fewer than an int counts
    const unsigned int row = on_frame ? (unsigned int)(frame->cursor.line - frame->from) : 0u;
    // the cursor's row's runs read from the document by the row's line
    const unsigned long long row_line = on_frame ? frame->row[row].number : 0ULL;
    const unsigned int runs = on_frame ? EMBED_CALL(document_line_run_table.count, DocumentLineRunCfg,
                                                    .key = frame->key, .line = row_line, .mirrored = 1)
                                       : 0u;
    char text[ERR_MSG_MAX_LEN];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "frame ");
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, view);
    mmgr_line_put(&line, " line ");
    mmgr_line_decimal(&line, frame->cursor.line, 1u);
    mmgr_line_put(&line, " runs ");
    mmgr_line_decimal(&line, runs, 1u);
    for (unsigned int at = 0u; (at < runs) && (at < 8u); at += 1u)
    {
        unsigned int column = 0u;
        unsigned int name = 0u;
        (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = frame->key, .line = row_line,
                         .mirrored = 1, .run = at, .column = &column, .name = &name);
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, column, 1u);
        mmgr_line_ch(&line, ':');
        mmgr_line_decimal(&line, name, 1u);
    }
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_finish(&line));
}

// What the command line, the scripts, the servers and the terminal brought since the last pass, each shown where it is
// new. A menu that rests under the pointer opens its own rows
void window_answers_step(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = cli_door_commands_step());
    if (cli_scripts_marks_step())
    {
        gui_redraw.owe();
    }
    if (servers_problems_step())
    {
        const unsigned int problems = 1u << EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "problems");
        const unsigned int marks = gui_chrome_record.state()->side_menu.marks_error & ~problems;
        EMBED_CALL(gui_chrome_set.tools_error, GuiChromeCfg,
                   .value = marks | ((servers_problems_counts().errors != 0u) ? problems : 0u));
        gui_redraw.owe();
    }
    if (servers_panels_step())
    {
        EMBED_CALL(window_panels_take, GuiWindowCtx, .window_read = window);
        gui_redraw.owe();
    }
    if (terminal_tabs_step())
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
    }
    EMBED_CALL(window_own_notebook_follow, GuiWindowCtx);
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = notices_step());
    if (menus_rest())
    {
        EMBED_CALL(window_own_menus_positioned, GuiWindowCtx);
    }
}

// The panes of the tests and of the query runs and the explorer, each drawn anew where its list changed. `time_ms` is
// the time of the pass
void window_lists_step(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned long long now_ms = args->time_ms;
    // a run of tests reported on its own thread: the pane drawn anew
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = EMBED_CALL(cli_tests_pane.changed, CliTestsPaneCfg, .at = 0u));
    // the query runs listed and the opened live runs read on their beats, and the side_menu's Runs mark goes with them
    if (EMBED_CALL(cli_runs_pane.step, CliRunsPaneCfg, .root = command_line_root(), .now_ms = now_ms,
                   .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                           .table_read = gui_runs_pane_table())))
    {
        // the mark of the Runs tool is in signal while a run is live. Where a live run panicked, the mark is in the
        // color of the error
        unsigned int live = 0u;
        unsigned int panicked = 0u;
        EMBED_CALL(cli_runs_pane.marks, CliRunsPaneCfg, .live_out = &live, .panicked_out = &panicked);
        const unsigned int runs = 1u << EMBED_CALL(window_tool_named, GuiWindowCtx, .name = "runs");
        const SideMenu *const side_menu = &gui_chrome_record.state()->side_menu;
        EMBED_CALL(gui_chrome_set.tools_signal, GuiChromeCfg,
                   .value = (side_menu->marks_signal & ~runs) | ((live != 0u) ? runs : 0u));
        EMBED_CALL(gui_chrome_set.tools_error, GuiChromeCfg,
                   .value = (side_menu->marks_error & ~runs) | (((live != 0u) && (panicked != 0u)) ? runs : 0u));
        gui_redraw.owe();
    }
    // the explorer's folders listed again as the watch reports entries that came and went
    if (cli_files_explorer_changed())
    {
        cli_files_explorer_refresh();
        gui_redraw.owe();
    }
}

// The steps of the search, the quick open, the Database tool and the Git tools, and the lines that the editor shows
// from them. `time_ms` is the time of the pass
void window_tools_step(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned long long now_ms = args->time_ms;
    // The Search pane's query runs as its rest passes, or as the watch marks what it found stale. The Git pane's graph
    // and the Changes read again the same way while each is in sight
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(cli_search_pane.step, CliSearchPaneCfg, .root = command_line_root(), .now_ms = now_ms));
    // the quick open's rows asked for again while the read of the tree runs
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = EMBED_CALL(cli_quick.again, CliQuickCfg, .now_ms = now_ms));
    // A statement that the Database pane ran on its thread adopted as it ends. Its grid then opens over the editor. The
    // grid reads the rows the view reaches
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = EMBED_CALL(cli_db_pane.step, CliDbPaneCfg, .now_ms = now_ms));
    static int s_db_running;
    const int db_running = EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .at = 0u);
    if (s_db_running && !db_running)
    {
        EMBED_CALL(window_work.open, WorkCfg, .work = gui_work.view(), .table = gui_dbgrid_work_table(),
                   .frame = &window->frame);
        gui_redraw.owe();
    }
    s_db_running = db_running;
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(cli_db_grid_step.step, CliDbGridStepCfg, .now_ms = now_ms));
    // Git Blame follows the displayed view
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = cli_line_history_step());
    EMBED_CALL(gui_editor_set.history, GuiEditorSetCfg, .history = cli_line_history());
    // the displayed file's path, which the editor's rows read their breakpoints by
    static char s_editor_path[PATH_MAX_LEN];
    unsigned long long editor_row = 0ULL;
    EMBED_CALL(gui_editor_set.path, GuiEditorSetCfg,
               .path = EMBED_CALL(window_displayed_place, GuiWindowCtx, .window_read = window,
                                  .value_out = s_editor_path, .row_out = &editor_row)
                           ? s_editor_path
                           : EMBED_NULL);
    EMBED_CALL(window_margin_step, GuiWindowCtx, .window_read = window);
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(cli_git_log.step, CliGitLogCfg, .root = command_line_root(), .now_ms = now_ms,
                                .on = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                 .table_read = gui_git_pane_table())));
    // an act of git that ended asks for the changes, which the step after it gives to a worker
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg, .on = cli_pane_commands_step());
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(cli_changes.step, CliGitChangesCfg, .root = command_line_root(),
                                .on = EMBED_CALL(window_table_displayed, GuiWindowCtx, .window_read = window,
                                                 .table_read = gui_changes_pane_table())));
    // A picker that ended runs its command, whose result shows as that of any command. So does a declaration that
    // waited for the tree's first reading, a review that a worker read, and what git ended for the other commands
    const int picked = cli_project_commands_step();
    const int reviewed = EMBED_CALL(cli_view_commands.step, CliViewCommandsCfg, .root = command_line_root());
    const int merged = cli_compare_commands_step(command_line_root());
    const int committed = cli_history_commands_step();
    if (cli_symbol_commands_step() || picked || reviewed || merged || committed)
    {
        EMBED_CALL(window_view_result_shown, GuiWindowCtx, .window_read = window);
    }
}

// What the servers, the jobs, the containers, the debug sessions and the comms layer report on their
// threads. The views and the panes take it. `time_ms` is the time of the pass
void window_reports_step(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned long long now_ms = args->time_ms;
    // the edits that a server asked the window to write, taken and written into the tree's views
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const int written = servers_edits_take(&(ServersEditsCfg){.root = command_line_root(),
                                                                  .rows = gui_given.state()->rows,
                                                                  .columns = gui_given.state()->columns,
                                                                  .err_msg = &err_msg});
        if (written < 0)
        {
            why[(mmgr_line_finish(&err_msg) != 0ULL) ? err_msg.at : 0ULL] = '\0';
            EMBED_CALL(window_failed_notice, GuiWindowCtx, .key = "window-step.language-server-s-edits", .name = why);
        }
        else if (written > 0)
        {
            EMBED_CALL(window_displayed, GuiWindowCtx, .window_read = window);
        }
    }
    // what the jobs' runs reported on their threads, taken into the Run pane's rows, and the pane in the foot goes with
    // its last row
    if (EMBED_CALL(job_runs_woken.step, JobRunsWokenCfg, .woken = EMBED_NULL))
    {
        if (EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = window) == gui_run_pane_table())
        {
            EMBED_CALL(gui_run_pane.follow, GuiPaneCfg, .table = gui_run_pane_table(),
                       .pane_number = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = window),
                       .frame = &window->frame);
        }
        gui_redraw.owe();
    }
    // the Profile pane's reports read as the profile run writes them
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(cli_profile_pane.step, CliProfilePaneCfg, .now_ms = now_ms));
    // the Review pane's pull request comments taken as a read or an act ends
    EMBED_CALL(window_comments_step, GuiWindowCtx, .window_read = window);
    // the Containers pane's list taken as a read or an act ends
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(cli_containers_pane.step, CliContainersPaneCfg, .kind = 0u));
    // the Debug pane's events read as its sessions' adapters report them
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = EMBED_CALL(debug_pane_view.step, DebugPaneViewCfg, .root = command_line_root(), .now_ms = now_ms));
    // A session that started shown. A session of Debug File with Its C followed until it reports its process, then its
    // native code attached
    if (cli_debug_commands_step())
    {
        EMBED_CALL(window_view_result_shown, GuiWindowCtx, .window_read = window);
    }
    // the prints that ended, each with its notice
    cli_print_form_step();
    // the Comms pane listed again as the comms layer moves while in sight, and a send's answer taken in
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = cli_comms_step(&(CliCommsStepCfg){.root = command_line_root(),
                                                       .now_ms = now_ms,
                                                       .displayed = EMBED_CALL(window_table_displayed, GuiWindowCtx,
                                                                               .window_read = window,
                                                                               .table_read = gui_comms_pane_table())}));
}

void window_ink_step(const GuiWindowCtx *args)
{
    // The caret where its ink changed, and the circle where its stage changed. Where nothing else owes a frame, each
    // pays it alone as it draws again, and a frame owed after this tick still pays whole. No caret shows while the
    // view does not draw. A caret under the circle owes the frame whole, as neither knows where the other lies
    const int caret_changed = !EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists &&
                              (gui_caret.ink() != gui_caret.state()->color);
    const Busy *const busy = EMBED_CALL(window_busy.state, BusyCfg);
    const int busy_stepped =
        busy->under_saved && !gui_chrome_record.state()->off_screen &&
        (EMBED_CALL(window_busy.stage_at, BusyCfg, .now_ms = clock_milliseconds()) != busy->stage_drawn);
    const int crossed =
        busy->under_saved && EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->caret_saved &&
        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                    .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = busy->under_rect,
                                       .other = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->caret_rect));
    const int alone = !gui_redraw.state()->pending && !args->on && !crossed;
    // the carets of the other cursors blink with the view's own, and the frame draws them whole
    const int others = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != EMBED_NULL) &&
                       (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->others != 0u);
    EMBED_CALL(gui_redraw.alone, GuiRedrawCfg, .caret = caret_changed && alone && !others,
               .busy = busy_stepped && alone);
    EMBED_CALL(gui_redraw.owe_where, GuiRedrawCfg,
               .on = ((caret_changed || busy_stepped) && !alone) || (caret_changed && others));
}
