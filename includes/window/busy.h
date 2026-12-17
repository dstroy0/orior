// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// busy.h: the busy circle at the foot of the editor. It shows past a wait while an ask of the CLI has no answer, or
// while work that the CLI reports on runs. It is a fuse bent into the ring of the regular busy indicator, with the fire
// in a swirl round it. Ash lies ahead of the fire and the burnt trail behind it. At its head is the burn: five pixels,
// two crossed lines of three that twitch and pulse, dithered.
//
// The stages of a swirl are pictures that the call makes once as the circle comes, and gives back as it goes. The step
// of a stage puts back the saved pixels from under the circle and blits the next picture over them (busy.c)
#ifndef GUI_WINDOW_BUSY_H
#define GUI_WINDOW_BUSY_H
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "palette.h"

typedef struct GuiBusyFrameCfg GuiBusyFrameCfg;
typedef struct GuiBusyRunningCfg GuiBusyRunningCfg;
typedef struct GuiBusyCfg GuiBusyCfg;
typedef struct GuiBusyStillCfg GuiBusyStillCfg;
typedef struct GuiBusySinceCfg GuiBusySinceCfg;

// the milliseconds of a request before the circle comes, and the least time of the circle once it comes. Then the
// stages of a swirl, a power of two, and the shift from milliseconds to a stage.
// Then the sizes in the pixels of the page. The first is the side of the circle. The second is how far the middle of
// the ring reaches from its center. Last, how far the circle keeps from the corner of the editor
#define GUI_BUSY_SHOW_DELAY_MS 200ULL
#define GUI_BUSY_MIN_VISIBLE_MS 256ULL
#define GUI_BUSY_STAGES 64u
#define GUI_BUSY_STAGE_SHIFT 4u
#define GUI_BUSY_STAGE_MS (1ULL << GUI_BUSY_STAGE_SHIFT)
#define GUI_BUSY_SIDE 20
#define GUI_BUSY_REACH 7
#define GUI_BUSY_EDGE 8

// The circle:
//   - when the window last found a request in place, one past the millisecond, and 0 where none is.
//   - whether the circle shows, since when, and whether it stays at one stage for less motion.
//   - the one cell of its pictures, their side and stages, and the three lanes of a blit of each stage, side by side
//     pixels.
//   - the pixels kept from under it, the rectangle that they came from, and whether the code kept any.
typedef struct
{
    unsigned long long work_start_ms;
    int displayed;
    unsigned long long visible_start_ms;
    int still;
    unsigned char *cell;
    unsigned long long cell_bytes;
    unsigned int side;
    unsigned int stages;
    unsigned int *red_blue;
    unsigned int *green;
    unsigned int *rest;
    GuiColor *under;
    GuiRect under_rect;
    GuiRect positioned_rect;
    int under_saved;
    unsigned int stage_drawn;
} GuiBusy;

// a circle with nothing asked; and its cell given back
void gui_busy_init(const GuiBusyStillCfg *args);
// whether an ask is; and when it began to, in `*since`: 1, or 0 where none is
void gui_busy_work(const GuiBusyRunningCfg *args);
int gui_busy_waiting(const GuiBusySinceCfg *args);
// a tick. The circle comes where a request is past the wait. It goes where none is and its least time is past. The
// result is 1 where it came or went. Then the milliseconds from `now` until the next tick, 0 where none is due
int gui_busy_tick(const GuiBusyRunningCfg *args);
unsigned long long gui_busy_next_deadline_ms(const GuiBusyCfg *args);
// the stage located, the first while it is stationary; and whether it is stationary, its pictures made again
// for it
unsigned int gui_busy_stage_at(const GuiBusyCfg *args);
void gui_busy_still(const GuiBusyStillCfg *args);
// the circle's rectangle in `frame`, at the editor's foot on its right
GuiRect gui_busy_rect(const GuiBusyFrameCfg *args);
// the circle positioned at the end of a whole frame, with its pictures made where the frame needs them. The code first
// keeps the pixels under it. Then a step of its stage alone: the kept pixels go back and the stage blits over them.
// The result is the rectangle to show again, empty where the code kept none
void gui_busy_draw(const GuiBusyFrameCfg *args);
GuiRect gui_busy_redrawn(const GuiBusyFrameCfg *args);
struct GuiBusyFrameCfg
{
    unsigned long long now_ms;
    GuiBusy *busy;
    const GuiFrame *frame;
    GuiRaster *raster;
    const GuiPalette *palette;
};

struct GuiBusyRunningCfg
{
    unsigned long long now_ms;
    GuiBusy *busy;
    int running;
};

struct GuiBusyCfg
{
    unsigned long long now_ms;
    const GuiBusy *busy_read;
};

struct GuiBusyStillCfg
{
    GuiBusy *busy;
    int still;
};

struct GuiBusySinceCfg
{
    const GuiBusy *busy_read;
    unsigned long long *since;
};

typedef struct
{
    void (*init)(const GuiBusyStillCfg *args);
    void (*still)(const GuiBusyStillCfg *args);
} GuiBusyStillNs;
EMBED_TABLE_LAYOUT(GuiBusyStillNs, init, still);
EMBED_TABLE_STORAGE GuiBusyStillNs gui_busy_still_table EMBED_UNUSED = {
    .init = gui_busy_init,
    .still = gui_busy_still,
};

typedef struct
{
    void (*work)(const GuiBusyRunningCfg *args);
    int (*tick)(const GuiBusyRunningCfg *args);
} GuiBusyRunningNs;
EMBED_TABLE_LAYOUT(GuiBusyRunningNs, work, tick);
EMBED_TABLE_STORAGE GuiBusyRunningNs gui_busy_running EMBED_UNUSED = {
    .work = gui_busy_work,
    .tick = gui_busy_tick,
};

typedef struct
{
    int (*waiting)(const GuiBusySinceCfg *args);
} GuiBusySinceNs;
EMBED_TABLE_LAYOUT(GuiBusySinceNs, waiting);
EMBED_TABLE_STORAGE GuiBusySinceNs gui_busy_since EMBED_UNUSED = {
    .waiting = gui_busy_waiting,
};

typedef struct
{
    unsigned long long (*next_deadline_ms)(const GuiBusyCfg *args);
    unsigned int (*stage_at)(const GuiBusyCfg *args);
} GuiBusyNs;
EMBED_TABLE_LAYOUT(GuiBusyNs, next_deadline_ms, stage_at);
EMBED_TABLE_STORAGE GuiBusyNs gui_busy EMBED_UNUSED = {
    .next_deadline_ms = gui_busy_next_deadline_ms,
    .stage_at = gui_busy_stage_at,
};

typedef struct
{
    GuiRect (*rect)(const GuiBusyFrameCfg *args);
    void (*draw)(const GuiBusyFrameCfg *args);
    GuiRect (*redrawn)(const GuiBusyFrameCfg *args);
} GuiBusyFrameNs;
EMBED_TABLE_LAYOUT(GuiBusyFrameNs, rect, draw, redrawn);
EMBED_TABLE_STORAGE GuiBusyFrameNs gui_busy_frame EMBED_UNUSED = {
    .rect = gui_busy_rect,
    .draw = gui_busy_draw,
    .redrawn = gui_busy_redrawn,
};

#endif
