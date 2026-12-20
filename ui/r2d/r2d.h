// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d.h: r2d, the skeleton editor of reddo2d in a window of its own. Tab starts it on the file of a tab. The window
// holds the viewport, the tree, the Dopesheet and the Graph, and no control of the IDE.
//
// The window has the chrome of tab: the lattice, the glass and the outline of the work. It also has the bar with its
// title, the controls and the eye, and the claim. The strip down the left holds the tools of r2d, and the status bar
// shows the state of the editor.
//
// R2d opens a view of the file and runs the skeleton editor on that view. Each edit of the editor goes to tab over the
// link, and tab keeps the text and its undo. The whole text that tab sends takes the place of the text of the view.
// Where the text of the view changes, r2d bakes its sheet again, and the editor reads that sheet.
//
// Four threads run. The window thread takes the inputs, applies each whole text, steps the editor, and draws. The
// reader thread takes the messages of tab. The grounds' thread paints the lattice. The pacer wakes the window at the
// next deadline of the chrome and the editor (main.c, r2d_frame.c, r2d_chrome.c, r2d_link.c)
#ifndef R2D_H
#define R2D_H
#include "../../includes/comms/comms.h"
#include "../../includes/comms/interface.h"
#include "../../includes/editor/view.h"
#include "../../includes/messages/messages.h"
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
#include "../../includes/window/pointer.h"
#include "../../includes/window/system.h"
#include "../../includes/window/tip.h"
#include "../../includes/window/work.h"
#include "../cli/src/servers/sheets.h"
#include "../cli/src/skeleton/skeleton_editor.h"
#include "../gui/src/chrome.h"
#include "../gui/src/skeletonview.h"
#include "../gui/src/window_ground.h"
#include "r2d_link.h"

// the bytes of the cell that holds each message of tab: the head, and a text as large as the sheet bakes
#define R2D_RECEIVED_BYTES ((unsigned long long)R2D_HEAD_BYTES + CLI_SHEETS_TEXT)

// The word of the pacer: 0 while nothing is due, and else the milliseconds until the next deadline plus 1. The
// greatest value ends the pacer as r2d ends
#define R2D_PACER_STILL 0u
#define R2D_PACER_ENDED ((embed_atomic_word_value) ~(embed_atomic_word_value)0u)

// The tools of the strip at their places. First come the two modes and the two views at the foot of animate mode.
// Then come the play, the floating Preview and the floating Preferences
#define R2D_TOOL_SETUP 0u
#define R2D_TOOL_ANIMATE 1u
#define R2D_TOOL_DOPESHEET 2u
#define R2D_TOOL_GRAPH 3u
#define R2D_TOOL_PLAY 4u
#define R2D_TOOL_PREVIEW 5u
#define R2D_TOOL_PREFERENCES 6u
#define R2D_TOOLS 7u

// the rectangles of the hit test that the caption gives way to: the eye in the bar
#define R2D_HIT_CLIENTS 1u

// what holds the view: nothing, a press of the left button, or a press of the right button
#define R2D_HELD_NONE 0u
#define R2D_HELD_LEFT 1u
#define R2D_HELD_RIGHT 2u

// The state of r2d. First the file: the top of the tree, the path from that top, and the whole path. Then the link:
// the address of tab, the key of the part of r2d, the number of the link and its two channels. Then the view of the
// file, its key and its place among the views.
//
// Then the window: the largest monitor, the system window and its title, its rasters and the raster that it draws
// into, and its frame. Then the glyphs, the icons and the colors. Then the chrome, the tip of the tool that the pointer
// rests on, and whether the window owes a frame.
//
// Then the pointer that r2d draws, and the shape, the count of bakes and the place last sent to its surface
// (pointer.h). Then the host of the skeleton view and what holds it, and what the editor showed at the last frame. Then
// the count of presses in a row, with the time and place of the last press. Then the serial of the text last baked, and
// the count of the bakes.
//
// Last, the threads. The client of the link, and the cell of the messages of tab with the line over it. The sequence of
// the last edit sent.
//
// Then four words. The word that is 1 while a whole text waits for the window thread. The word that is 1 where the
// link ended, by the quit of tab or by its loss. The word that stops the reader. The word of the pacer, R2D_PACER_*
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
    // the width of the window of tab, which r2d opens at, 0 where tab gave none
    unsigned int tab_width;
    System *system;
    const char *title;
    Framebuffer framebuffer;
    Raster *raster;
    WindowFrame frame;
    Glyphs glyphs;
    Icons icons;
    const Palette *palette;
    GuiChrome chrome;
    Tip tip;
    int owed;
    Pointer pointer;
    unsigned int pointer_shape_sent;
    unsigned int pointer_bakes_sent;
    int pointer_scale_sent;
    int pointer_shown_sent;
    Work work;
    unsigned int held;
    CliSkeletonEditorShown shown;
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
    embed_atomic_word paced;
    PlatformWorker reader;
    PlatformWorker pacer;
} R2d;

// the one r2d of the program (main.c)
extern R2d g_r2d;

// the events of the window of r2d (r2d_frame.c)
extern const SystemEvents g_r2d_events;

// The r2d of a call, a mark of the link and a text. Then an input of the window, and the size and scale of the client
typedef struct
{
    R2d *r2d;
    unsigned int mark;
    const char *text;
    const Input *input;
    unsigned int width;
    unsigned int height;
    int scale;
} R2dCfg;

// the text `text` written to the standard error (main.c)
void r2d_said(const R2dCfg *args);
// The refusal `text` said after the path of the file, by the message r2d.refused, with the end of a line. The answer is
// 1, the exit of a refusal (main.c)
int r2d_refused(const R2dCfg *args);
// The command `text` of the menu R2D_MENU run, as the strip, a key or tab gives it. Undo and redo go to tab. A tool's
// command sets the mode, the view at the foot or the play, or opens and closes Preview or Preferences. 1 where r2d ran
// it, and 0 where r2d has no such command (r2d_chrome.c)
int r2d_command_run(const R2dCfg *args);
// The frame of the window: the sheet baked again where the text changed, the editor stepped, and the chrome ticked.
// Where the window owes a frame, the chrome and the view drawn and the raster shown. Then the pacer told the next
// deadline (r2d_frame.c)
void r2d_framed(const R2dCfg *args);
// the pacer, which wakes the window at each deadline that the window gives it, until r2d ends (r2d_chrome.c)
void r2d_paced(void *context);
// the word of the pacer for the next wake: each refresh, a wait to the next deadline, or still (r2d_chrome.c)
embed_atomic_word_value r2d_chrome_paced(const R2dCfg *args);
// the pacer told the word of the next wake, where the word changed and r2d does not end (r2d_chrome.c)
void r2d_pace_told(const R2dCfg *args);
// The chrome begun with the tools of r2d, its eye home in the bar and the claim's switch on. The frame holds one view,
// with no tools in the bar. The paint of the lattice wakes the window. 1, or 0 where the lattice has no place
// (r2d_chrome.c)
int r2d_chrome_begun(const R2dCfg *args);
// the chrome let go and the rasters given back (r2d_chrome.c)
void r2d_chrome_ended(const R2dCfg *args);
// The rasters, the chrome and the frame at the client's `width` by `height` and `scale`. The first size makes the
// claim. 1, or 0 where the rasters have no room for the size, which then stays as it was (r2d_chrome.c)
int r2d_chrome_sized(const R2dCfg *args);
// The press `input` where the chrome takes it: the top band, a control, the caption, a border and the strip's tools.
// A tool of the strip runs its command of the menu R2D_MENU. 1 where the chrome took the press (r2d_chrome.c)
int r2d_chrome_pressed(const R2dCfg *args);
// The release `input`: the beads spring back, and a control pressed and let go over itself acts (r2d_chrome.c)
void r2d_chrome_released(const R2dCfg *args);
// A move of the pointer to the place of `input`, or the pointer gone from the window where `input` is NULL. The tip
// follows the tool, the control or the eye that the pointer is on, as the tip of tab does (ui/gui/src/window_input.c).
// The window then owes a frame where the chrome moved or a tip went (r2d_chrome.c)
void r2d_chrome_moved(const R2dCfg *args);
// the tip gone, as a press or a key takes it. The window owes a frame where a tip showed (r2d_chrome.c)
void r2d_chrome_tip_cleared(const R2dCfg *args);
// The chrome's tick. The window owes a frame where the chrome moved, the lattice painted or the rest of a tip ended
// (r2d_chrome.c)
void r2d_chrome_ticked(const R2dCfg *args);
// the base of the frame under the view, then the corners of the panes (r2d_chrome.c)
void r2d_chrome_ground(const R2dCfg *args);
// The parts over the view: the outline, and the strip with the tools of the editor's state lit. Then the bar, the
// controls, the status bar, and the eye. Last the tip, over every part (r2d_chrome.c)
void r2d_chrome_parts(const R2dCfg *args);
// where the place of `input` is on the window, one of HIT_* (r2d_chrome.c)
unsigned int r2d_chrome_hit(const R2dCfg *args);
// The pointer of r2d put at the place of `input`, or off the window where `input` is NULL. Its shape is that of the
// chrome on a side or a control, the hand on a tool of the strip, and else the arrow. 1 where the pointer changed
// (r2d_chrome.c)
int r2d_chrome_pointed(const R2dCfg *args);
// The pointer sent to its own surface, as tab sends it (ui/gui/src/thread.c). A new shape or bake sends the picture,
// and a move sends the place alone. On the window thread alone (r2d_frame.c)
void r2d_pointer_sent(const R2dCfg *args);
// The link joined: the cell of the messages taken, the part of r2d joined to tab, and its text channel listened on.
// Then the watch of the replaces begun, the reader started, and the opened mark sent. 1, or 0 with the reason said
// (r2d_link.c)
int r2d_link_joined(const R2dCfg *args);
// the closed mark sent, the reader stopped, the link let go, and the cell given back (r2d_link.c)
void r2d_link_left(const R2dCfg *args);
// the undo or the redo that `mark` names sent to tab, R2D_MARK_UNDO or R2D_MARK_REDO (r2d_link.c)
void r2d_link_sent(const R2dCfg *args);
// The message of tab that waits. A command runs. A whole text goes in the place of the text of the view where it
// differs, with the cursor kept. Then the reader goes on. On the window thread alone (r2d_link.c)
void r2d_message_taken(const R2dCfg *args);

#endif
