// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d.h: r2d, the skeleton editor of reddo2d in a window of its own. Tab starts it on the file of a tab. The window
// holds the viewport, the tree, the Dopesheet and the Graph, and no control of the IDE.
//
// R2d opens a view of the file and runs the skeleton editor on that view. Each edit of the editor goes to tab over the
// link, and tab keeps the text and its undo. The whole text that tab sends takes the place of the text of the view.
// Where the text of the view changes, r2d bakes its sheet again, and the editor reads that sheet.
//
// Three threads run. The window thread takes the inputs, applies each whole text, steps the editor, and draws. The
// reader thread takes the messages of tab. The pacer wakes the window at each refresh while an animation plays
// (main.c, r2d_frame.c, r2d_link.c)
#ifndef R2D_H
#define R2D_H
#include "../../includes/comms/comms.h"
#include "../../includes/comms/interface.h"
#include "../../includes/editor/view.h"
#include "../../includes/pool/pool.h"
#include "../../includes/raster/raster.h"
#include "../../includes/system_calls/query_calls.h"
#include "../../includes/system_calls/system_calls.h"
#include "../../includes/text/text.h"
#include "../../includes/window/block.h"
#include "../../includes/window/frame.h"
#include "../../includes/window/glyphs.h"
#include "../../includes/window/icons.h"
#include "../../includes/window/input_event.h"
#include "../../includes/window/palette.h"
#include "../../includes/window/system.h"
#include "../../includes/window/work.h"
#include "../cli/src/servers/sheets.h"
#include "../cli/src/skeleton/skeleton_editor.h"
#include "../gui/src/skeletonview.h"
#include "r2d_link.h"

// the bytes of the cell that holds each message of tab: the head, and a text as large as the sheet bakes
#define R2D_RECEIVED_BYTES ((unsigned long long)R2D_HEAD_BYTES + CLI_SHEETS_TEXT)

// what holds the view: nothing, a press of the left button, or a press of the right button
#define R2D_HELD_NONE 0u
#define R2D_HELD_LEFT 1u
#define R2D_HELD_RIGHT 2u

// The state of r2d. First the file: the top of the tree, the path from that top, and the whole path. Then the link:
// the address of tab, the key of the part of r2d, the number of the link and its two channels. Then the view of the
// file, its key and its place among the views.
//
// Then the window: the largest monitor, the system window, its raster and frame, the glyphs, the icons and the colors.
// Then the host of the skeleton view and what holds it. Then the count of presses in a row, with the time and place of
// the last press. Then the serial of the text last baked, and the count of the bakes.
//
// Last, the threads. The client of the link, and the cell of the messages of tab with the line over it. The sequence of
// the last edit sent.
//
// Then four words. The word that is 1 while a whole text waits for the window thread. The word that is 1 where the
// link ended, by the quit of tab or by its loss. The word that stops the reader and the pacer. The word of the pacer:
// 1 while an animation plays, 0 while none plays, and 2 as r2d ends
typedef struct
{
    char root[PATH_MAX_LEN];
    const char *relative;
    char path[PATH_MAX_LEN];
    char address[PATH_MAX_LEN];
    char key[COMMS_KEY];
    unsigned int link;
    char channel_edits[R2D_CHANNEL_BYTES];
    char channel_text[R2D_CHANNEL_BYTES];
    char view_key[NAME_MAX_LEN];
    int view_place;
    unsigned int monitor_width;
    unsigned int monitor_height;
    System *system;
    Raster raster;
    WindowFrame frame;
    Glyphs glyphs;
    Icons icons;
    const Palette *palette;
    Work work;
    unsigned int held;
    unsigned int clicks;
    int clicked_x;
    int clicked_y;
    unsigned long long double_click_deadline_ms;
    unsigned long long baked_serial;
    unsigned long long bakes;
    IpcClient *client;
    char *received_cell;
    VerbaLinea received;
    unsigned long long received_size;
    embed_atomic_word sent;
    embed_atomic_word waiting;
    embed_atomic_word ended;
    embed_atomic_word stopped;
    embed_atomic_word playing;
    PlatformWorker reader;
    PlatformWorker pacer;
} R2d;

// the one r2d of the program (main.c)
extern R2d g_r2d;

// the events of the window of r2d (r2d_frame.c)
extern const SystemEvents g_r2d_events;

typedef struct
{
    R2d *r2d;
    unsigned int mark;
    const char *text;
} R2dCfg;

// the text `text` written to the standard error (main.c)
void r2d_said(const R2dCfg *args);
// The frame of the window: the sheet baked again where the text changed, the editor stepped, the view drawn, and the
// raster shown. The pacer wakes where an animation begins to play (r2d_frame.c)
void r2d_framed(const R2dCfg *args);
// the pacer, which wakes the window at each refresh while an animation plays, until r2d ends (r2d_frame.c)
void r2d_paced(void *context);
// The link joined: the cell of the messages taken, the part of r2d joined to tab, and its text channel listened on.
// Then the watch of the replaces begun, the reader started, and the opened mark sent. 1, or 0 with the reason said
// (r2d_link.c)
int r2d_link_joined(const R2dCfg *args);
// the closed mark sent, the reader stopped, the link let go, and the cell given back (r2d_link.c)
void r2d_link_left(const R2dCfg *args);
// the undo or the redo that `mark` names sent to tab, R2D_MARK_UNDO or R2D_MARK_REDO (r2d_link.c)
void r2d_link_sent(const R2dCfg *args);
// The whole text that waits, put in the place of the text of the view where it differs, with the cursor kept. Then the
// reader goes on. On the window thread alone (r2d_link.c)
void r2d_text_taken(const R2dCfg *args);

#endif
