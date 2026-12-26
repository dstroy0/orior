// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_steps.c: the steps of a pass that write nothing to the window (window_steps.h)
#include "window_steps.h"
#include "gui_chrome.h"
#include "window_own.h"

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
    const char *const path = (editor->path != NULL) ? editor->path : "";
    if (cellul.eq(&(CatenaFinitaCfg){.src = s_margin_path, .other = path, .cap = PATH_MAX_LEN}))
    {
        return;
    }
    VerbaLinea retained = {s_margin_path, sizeof(s_margin_path), 0ULL};
    mmgr_line_put(&retained, path);
    (void)mmgr_line_finish(&retained);
    EMBED_CALL(gui_editor_set.margin, GuiEditorSetCfg, .value = 0u);
    const char *const root = command_line_root();
    if ((path[0] == '\0') || (root == NULL))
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
    const char *const view = window_own_displayed_key();
    if (!cli_door_commands_telemetry() || (frame == NULL) || (view == NULL))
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
    VerbaLinea line = {text, sizeof(text), 0ULL};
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
