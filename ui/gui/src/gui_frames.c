// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_frames.c: the frames that the window reads for one call (gui_frames.h)
#include "gui_frames.h"
#include "window_internal.h"

// The cells of the frames, each EMBED_NULL where there is none: the editor, the two panes of the terminal and the
// second split. Then the depth of the calls of the window, and the two keys
typedef struct
{
    void *cell[4];
    unsigned int depth;
    char displayed_key[NAME_MAX_LEN];
    char beside_key[NAME_MAX_LEN];
} GuiFrames;
static GuiFrames s_frames;

// the key of the view at `at` copied into `out`, EMBED_NULL where no view is there
static const char *frames_key(int at, char *out)
{
    // Explicit cast is safe: a view that is on display has a place of 0 or more
    return ((at >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)at, .key_out = out})) ? out : EMBED_NULL;
}

const char *gui_frames_displayed_key(void)
{
    return frames_key(editor_view_displayed(), s_frames.displayed_key);
}

const char *gui_frames_beside_key(void)
{
    return frames_key(view_beside(), s_frames.beside_key);
}

// The frame at `at` read anew for the view `key`, and the cell before it goes back. The answer is EMBED_NULL where
// `key` is EMBED_NULL, where the view has no frame, or where no cell is there
static const ViewFrame *frames_read(unsigned int at, const char *key)
{
    g_platform_guard->buf_release(s_frames.cell[at], g_view_owner);
    s_frames.cell[at] = EMBED_NULL;
    const unsigned long long bytes = (key != EMBED_NULL) ? view_frame_bytes(&(ViewAtCfg){.key = key}) : 0ULL;
    void *const cell = (bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_view_owner) : EMBED_NULL;
    const ViewFrame *const frame = (cell != EMBED_NULL)
                                       ? view_frame_read(&(ViewAtCfg){.key = key, .frame_out = cell, .capacity = bytes})
                                       : EMBED_NULL;
    if (frame == EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_view_owner);
        return EMBED_NULL;
    }
    s_frames.cell[at] = cell;
    return frame;
}

void gui_frames_editor(void)
{
    EMBED_CALL(gui_editor_set.frame, GuiEditorSetCfg, .frame = frames_read(0u, gui_frames_displayed_key()));
}

void gui_frames_beside(const GuiFramesCfg *args)
{
    EMBED_CALL(gui_editor_set.frame, GuiEditorSetCfg, .split = GUI_EDITOR_SECOND,
               .frame = frames_read(3u, args->split ? gui_frames_beside_key() : EMBED_NULL));
}

void gui_frames_terminal(const GuiFramesCfg *args)
{
    const GuiTerminal *const terminal = gui_terminal.state();
    const char *const key = terminal->framed[args->at] ? terminal->view[args->at].key : EMBED_NULL;
    EMBED_CALL(gui_terminal.frame_set, GuiTerminalCfg, .view = args->at, .text_frame = frames_read(1u + args->at, key));
}

void gui_frames_taken(const GuiFramesCfg *args)
{
    s_frames.depth += 1u;
    if (s_frames.depth != 1u)
    {
        return;
    }
    gui_frames_editor();
    EMBED_CALL(gui_frames_terminal, GuiFramesCfg, .at = 0u);
    EMBED_CALL(gui_frames_terminal, GuiFramesCfg, .at = 1u);
    gui_frames_beside(args);
}

void gui_frames_given(void)
{
    s_frames.depth = (s_frames.depth != 0u) ? s_frames.depth - 1u : 0u;
    if (s_frames.depth != 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        g_platform_guard->buf_release(s_frames.cell[at], g_view_owner);
        s_frames.cell[at] = EMBED_NULL;
    }
    EMBED_CALL(gui_editor_set.frame, GuiEditorSetCfg, .frame = EMBED_NULL);
    EMBED_CALL(gui_terminal.frame_set, GuiTerminalCfg, .view = 0u, .text_frame = EMBED_NULL);
    EMBED_CALL(gui_terminal.frame_set, GuiTerminalCfg, .view = 1u, .text_frame = EMBED_NULL);
    EMBED_CALL(gui_editor_set.frame, GuiEditorSetCfg, .split = GUI_EDITOR_SECOND, .frame = EMBED_NULL);
}
