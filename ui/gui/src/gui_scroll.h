// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_scroll.h: the scroll of the editor's first split. It holds the eased scroll, the flick of the wheel and the
// autoscroll of a middle press. The scroll is static state of gui_scroll.c, one for each program. The caller gives the
// height of a line and the width of a cell to each call. It takes the view's frame anew and draws (gui_scroll.c)
#ifndef GUI_SCROLL_H
#define GUI_SCROLL_H
#include "../../../includes/window/scroll_ease.h"
#include "embed_dispatch_layout.h"

typedef struct GuiScrollCfg GuiScrollCfg;

// The rows that one notch of the wheel moves
#define GUI_SCROLL_NOTCH_ROWS 3
// The flick of the wheel. A turn later than the gap after the last one starts its speed again. The flick goes on once
// the turns stop for the gap. Then the milliseconds in which friction takes all but 1/e of its speed. A flick
// starts at the start speed and more, in pixels a millisecond, and stops below the stop speed
#define GUI_FLICK_GAP_MS 60ULL
#define GUI_FLICK_FRICTION_MS 325.0
#define GUI_FLICK_START 0.4
#define GUI_FLICK_STOP 0.02
// The autoscroll that a middle press in the text starts. The pixels either side of the press point scroll nothing, down
// and across apart. Past them, each pixel of the pointer's distance moves the scroll this many pixels a second
#define GUI_AUTOSCROLL_REST_PIXELS 8
#define GUI_AUTOSCROLL_PIXELS_A_SECOND 8.0

// The editor's scroll in pixels down and across the file's grid: where it is and where it goes. Each frame moves it
// a share of the way to where it goes. Then the top line and the first cell column that the view last got. Then the
// clock of the last step in milliseconds, and whether the scroll moves.
//
// Down, the scroll counts pixels from any start. The view gets the whole rows it moves, as a wheel moves them past the
// folds. Across, it counts pixels from the grid's first cell column. Then the line where a thumb's drag puts the view
// at the next frame, ~0 for none. Then whether the scroll eases, the View menu's switch and its setting
//
// Then the flick: whether it is on, its speed down in pixels a millisecond, 0 for no flick, and the time of the wheel's
// last turn.
//
// Last, the autoscroll: whether it runs, the press point, and the pointer's place as it last moved. Then whether the
// pointer moved past the rest pixels while it ran, and the clock of its last step. It runs from a middle press in the
// text to the next press. It also ends where the middle button goes up after such a move
typedef struct
{
    double down;
    double down_to;
    double across;
    double across_to;
    unsigned long long top_sent;
    unsigned long long left_sent;
    unsigned long long stepped_ms;
    int moving;
    unsigned long long drag_top;
    int smooth;
    int flick_on;
    double flick_down;
    unsigned long long wheel_turned_ms;
    int autoscroll;
    int autoscroll_x;
    int autoscroll_y;
    int autoscroll_pointer_x;
    int autoscroll_pointer_y;
    int autoscroll_dragged;
    unsigned long long autoscroll_stepped_ms;
} GuiScroll;

// The key of the view that scrolls. The height of a line, the width of a cell and the columns in view, in the frame's
// pixels. Then the place that a scroll goes to, or the turn of the wheel, in pixels down and across. `on` is a switch,
// or whether the scroll eases. Then a line, a point, and the first cell column that a step gives
struct GuiScrollCfg
{
    const char *key;
    int line;
    float cell;
    unsigned int columns;
    double down;
    double across;
    int on;
    unsigned long long row;
    int x;
    int y;
    unsigned long long left;
    unsigned long long *left_out;
};

const GuiScroll *gui_scroll_state(void);
// the scroll begun: no drag waits for a frame, and the first frame of the view sets where the scroll is
void gui_scroll_begin(void);
// the scroll takes the place of the view's next frame, as the window shows another view
void gui_scroll_stale(void);
// The scroll put where the view's frame is, where the view moved on its own. A key, find or the map moved its top line
// or its first cell column. The scroll stays there, on a whole line and a whole cell
void gui_scroll_adopt(const GuiScrollCfg *args);
// The scroll sent toward `down` and `across` pixels. Across stays inside the grid, from its first cell column to where
// the widest line's last columns fill the view. Down has no bound here: the view stops the rows at the text's ends.
// With `on` 0 the scroll is there at the next frame, with no ease
void gui_scroll_to(const GuiScrollCfg *args);
// The scroll moved by a turn of the wheel, `down` and `across` pixels. The turn's speed starts a flick where the flick
// is on. `on` is 1 for a turn that moves across
void gui_scroll_wheel(const GuiScrollCfg *args);
// the view put at the line `row` at the next frame, as a thumb's drag asks
void gui_scroll_dragged(const GuiScrollCfg *args);
// The line of a thumb's drag sent to the view `key`. 1 where the view got one, and the caller then takes its frame
int gui_scroll_drag_send(const GuiScrollCfg *args);
// One step of the scroll at a frame. Each way moves the share of its distance that the time since the last step gives.
// The view gets the whole rows that the scroll crossed down, and the cell column it is at across. Where the view's top
// does not move for rows sent, the text ends there, and the scroll stops on that line. The column goes into `left_out`.
// 1 where the view moved, and the caller then takes its frame
int gui_scroll_step(const GuiScrollCfg *args);
// the part of a line and of a cell past the view's top line and the cell column `left`, given to the editor's draw
void gui_scroll_placed(const GuiScrollCfg *args);
// the scroll stopped where no view or no size is there to scroll
void gui_scroll_stop(void);

typedef struct
{
    const GuiScroll *(*state)(void);
    void (*begin)(void);
    void (*stale)(void);
    void (*adopt)(const GuiScrollCfg *args);
    void (*to)(const GuiScrollCfg *args);
    void (*wheel)(const GuiScrollCfg *args);
    void (*dragged)(const GuiScrollCfg *args);
    int (*drag_send)(const GuiScrollCfg *args);
    int (*step)(const GuiScrollCfg *args);
    void (*placed)(const GuiScrollCfg *args);
    void (*stop)(void);
} GuiScrollNs;
EMBED_TABLE_LAYOUT(GuiScrollNs, state, begin, stale, adopt, to, wheel, dragged, drag_send, step, placed, stop);
EMBED_TABLE_STORAGE GuiScrollNs gui_scroll EMBED_UNUSED = {
    .state = gui_scroll_state,
    .begin = gui_scroll_begin,
    .stale = gui_scroll_stale,
    .adopt = gui_scroll_adopt,
    .to = gui_scroll_to,
    .wheel = gui_scroll_wheel,
    .dragged = gui_scroll_dragged,
    .drag_send = gui_scroll_drag_send,
    .step = gui_scroll_step,
    .placed = gui_scroll_placed,
    .stop = gui_scroll_stop,
};

// whether the scroll eases toward where it goes
void gui_scroll_smooth_set(const GuiScrollCfg *args);
// whether the wheel flicks
void gui_scroll_flick_set(const GuiScrollCfg *args);
// a flick under way ended where the flick is off
void gui_scroll_flick_follow(void);

typedef struct
{
    void (*smooth)(const GuiScrollCfg *args);
    void (*flick)(const GuiScrollCfg *args);
    void (*flick_follow)(void);
} GuiScrollSetNs;
EMBED_TABLE_LAYOUT(GuiScrollSetNs, smooth, flick, flick_follow);
EMBED_TABLE_STORAGE GuiScrollSetNs gui_scroll_set EMBED_UNUSED = {
    .smooth = gui_scroll_smooth_set,
    .flick = gui_scroll_flick_set,
    .flick_follow = gui_scroll_flick_follow,
};

// the autoscroll started by a middle press at x, y
void gui_autoscroll_start(const GuiScrollCfg *args);
// The pointer moved to x, y while the autoscroll runs. A move past the rest pixels either way makes the hold a drag,
// which its button's release ends
void gui_autoscroll_move(const GuiScrollCfg *args);
// the middle button let go: the autoscroll ends where the pointer dragged while it ran, and a click leaves it to run
void gui_autoscroll_release(void);
// the autoscroll ended by the next press: 1 where it ran
int gui_autoscroll_end(void);
// One step of the autoscroll at a frame. The scroll goes toward the side of the press point that the pointer is on. Its
// speed comes from the pointer's distance past the rest pixels, down and across apart. 1 where it moved the scroll. An
// autoscroll with no editor ends
int gui_autoscroll_step(const GuiScrollCfg *args);
// the pixels of the distance `x` past GUI_AUTOSCROLL_REST_PIXELS, its sign kept: 0 inside them
int gui_autoscroll_past(const GuiScrollCfg *args);

typedef struct
{
    void (*start)(const GuiScrollCfg *args);
    void (*move)(const GuiScrollCfg *args);
    void (*release)(void);
    int (*end)(void);
    int (*step)(const GuiScrollCfg *args);
    int (*past)(const GuiScrollCfg *args);
} GuiAutoscrollNs;
EMBED_TABLE_LAYOUT(GuiAutoscrollNs, start, move, release, end, step, past);
EMBED_TABLE_STORAGE GuiAutoscrollNs gui_autoscroll EMBED_UNUSED = {
    .start = gui_autoscroll_start,
    .move = gui_autoscroll_move,
    .release = gui_autoscroll_release,
    .end = gui_autoscroll_end,
    .step = gui_autoscroll_step,
    .past = gui_autoscroll_past,
};

#endif
