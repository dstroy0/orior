// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_skeleton.c: a tab's .skeleton as its skeleton editor. The tab stays a view of the file's text, and the CLI's
// editor keeps the key of each tab open as a skeleton. The skeleton editor shows over the editor while such a tab
// shows. Each edit of the editor writes the text of the tab's view, and Open As Text gives the text back. While the
// editor plays an animation, the window wakes at its next frame
#include "../../../includes/messages/messages.h"
#include "../../cli/src/skeleton/skeleton_editor.h"
#include "skeletonview.h"
#include "window_internal.h"

// The tab under `key` open as a skeleton where `on` is 1, and back to its text where it is 0. 1, or 0 with a notice
// where the editor holds CLI_SKELETON_EDITOR_TABS tabs
int window_skeleton_set(const GuiWindowCtx *args)
{
    if (!args->on)
    {
        EMBED_CALL(window_skeleton_closed, GuiWindowCtx, .window = args->window, .key = args->key);
        return 1;
    }
    if (!EMBED_CALL(cli_skeleton_editor.opened, CliSkeletonEditorCfg, .key = args->key))
    {
        cli_notice_post(&(CliNoticesCfg){.text = cli_message("window-notice.cannot-open-file"), .failed = 1});
        return 0;
    }
    return 1;
}

// The tab under `key` closed, or back to its text. The skeleton editor over it closes with it
void window_skeleton_closed(const GuiWindowCtx *args)
{
    if (!EMBED_CALL(cli_skeleton_editor.is_open, CliSkeletonEditorCfg, .key = args->key))
    {
        return;
    }
    CliSkeletonEditorShown shown;
    EMBED_CALL(cli_skeleton_editor.view, CliSkeletonEditorCfg, .shown_out = &shown);
    if ((g_window_work.open == &gui_skeletonview_table) &&
        cellul.eq(&(CatenaFinitaCfg){.src = shown.key, .other = args->key, .cap = CLI_NAME_MAX_LEN}))
    {
        EMBED_CALL(gui_work.close, GuiWorkCfg, .work = &g_window_work, .frame = &args->window->frame);
    }
    EMBED_CALL(cli_skeleton_editor.closed, CliSkeletonEditorCfg, .key = args->key);
}

// The step of the editor, and the view that follows the tab on display. The skeleton editor opens over the tab open as
// a skeleton, where no other view is over the editor. It closes where the tab on display is not open as a skeleton. A
// new tab on display sets the editor to its file once
void window_skeleton_follow(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const char *const key = EMBED_CALL(window_displayed_key, GuiWindowCtx, .at = 0u);
    const int skeleton = (key != NULL) && EMBED_CALL(cli_skeleton_editor.is_open, CliSkeletonEditorCfg, .key = key);
    const int shown = g_window_work.open == &gui_skeletonview_table;
    if (!skeleton)
    {
        if (shown)
        {
            EMBED_CALL(gui_work.close, GuiWorkCfg, .work = &g_window_work, .frame = &window->frame);
            window->pending = 1;
        }
        return;
    }
    CliSkeletonEditorShown on;
    EMBED_CALL(cli_skeleton_editor.view, CliSkeletonEditorCfg, .shown_out = &on);
    char path[CLI_PATH_MAX_LEN];
    if (!cellul.eq(&(CatenaFinitaCfg){.src = on.key, .other = key, .cap = CLI_NAME_MAX_LEN}) &&
        cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)cli_view_displayed(), .path_out = path}))
    {
        EMBED_CALL(cli_skeleton_editor.shown, CliSkeletonEditorCfg, .key = key, .root = cli_command_line_root(),
                   .path = path);
    }
    if (EMBED_CALL(cli_skeleton_editor.step, CliSkeletonEditorCfg, .key = key, .now_ms = cli_clock_milliseconds()))
    {
        window->pending = 1;
    }
    if (!shown && (g_window_work.open == NULL))
    {
        EMBED_CALL(gui_work.open, GuiWorkCfg, .work = &g_window_work, .table = &gui_skeletonview_table,
                   .frame = &window->frame);
        window->pending = 1;
    }
}

// the next frame of the play while the skeleton editor shows, in the main window or the floated one
unsigned long long window_skeleton_due_ms(void)
{
    return (g_window_work.open == &gui_skeletonview_table)
               ? EMBED_CALL(cli_skeleton_editor.deadline_ms, CliSkeletonEditorCfg, .key = NULL)
               : 0ULL;
}
