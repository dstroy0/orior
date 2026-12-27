// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_frames.h: the frames that the window reads for one call. They are the frame of the editor, of the two panes of
// the terminal and of the second split. Each stands in a cell of the call, and every cell goes back as the outermost
// call ends. The keys of the two views on display are here too (gui_frames.c)
#ifndef GUI_FRAMES_H
#define GUI_FRAMES_H
#include "embed_dispatch_layout.h"

typedef struct GuiFramesCfg GuiFramesCfg;

// the pane `at` of the terminal, 0 or 1, and whether the second split has a rectangle
struct GuiFramesCfg
{
    unsigned int at;
    int split;
};

// the key of the view on display, EMBED_NULL for none. The text is good until the next call
const char *gui_frames_displayed_key(void);
// the key of the view of the second split, EMBED_NULL for none. The text is good until the next call
const char *gui_frames_beside_key(void);
// The frame of the editor read anew, in place of the frame that the call read before
void gui_frames_editor(void);
// The frame of the second split read anew. There is none where `split` is 0
void gui_frames_beside(const GuiFramesCfg *args);
// the frame of the pane `at` of the terminal read anew, where the pane has one
void gui_frames_terminal(const GuiFramesCfg *args);
// A call of the window begins. The outermost call reads the four frames
void gui_frames_taken(const GuiFramesCfg *args);
// A call of the window ends. As the outermost call ends, each frame goes back
void gui_frames_given(void);

typedef struct
{
    const char *(*displayed_key)(void);
    const char *(*beside_key)(void);
    void (*editor)(void);
    void (*beside)(const GuiFramesCfg *args);
    void (*terminal)(const GuiFramesCfg *args);
    void (*taken)(const GuiFramesCfg *args);
    void (*given)(void);
} GuiFramesNs;
EMBED_TABLE_LAYOUT(GuiFramesNs, displayed_key, beside_key, editor, beside, terminal, taken, given);
EMBED_TABLE_STORAGE GuiFramesNs gui_frames EMBED_UNUSED = {
    .displayed_key = gui_frames_displayed_key,
    .beside_key = gui_frames_beside_key,
    .editor = gui_frames_editor,
    .beside = gui_frames_beside,
    .terminal = gui_frames_terminal,
    .taken = gui_frames_taken,
    .given = gui_frames_given,
};

#endif
