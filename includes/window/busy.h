// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// busy.h: the busy circle at the foot of the editor. It shows past a wait while an ask of the CLI has no answer, or
// while work that the CLI reports on runs. It is a fuse bent into the ring of the regular busy indicator, with the fire
// in a swirl round it. Ash lies ahead of the fire and the burnt trail behind it. At its head is the burn: five pixels,
// two crossed lines of three that twitch and pulse, dithered.
//
// The stages of a swirl are pictures that the call makes once as the circle comes, and gives back as it goes. The step
// of a stage puts back the saved pixels from under the circle and blits the next picture over them (busy.c)
#ifndef WINDOW_BUSY_H
#define WINDOW_BUSY_H
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "palette.h"

typedef struct BusyFrameCfg BusyFrameCfg;
typedef struct BusyRunningCfg BusyRunningCfg;
typedef struct BusyCfg BusyCfg;
typedef struct BusyStillCfg BusyStillCfg;
typedef struct BusySinceCfg BusySinceCfg;

// the milliseconds of a request before the circle comes, and the least time of the circle once it comes. Then the
// stages of a swirl, a power of two, and the shift from milliseconds to a stage.
// Then the sizes in the pixels of the page. The first is the side of the circle. The second is how far the middle of
// the ring reaches from its center. Last, how far the circle keeps from the corner of the editor
#define BUSY_SHOW_DELAY_MS 200ULL
#define BUSY_MIN_VISIBLE_MS 256ULL
#define BUSY_STAGES 64u
#define BUSY_STAGE_SHIFT 4u
#define BUSY_STAGE_MS (1ULL << BUSY_STAGE_SHIFT)
#define BUSY_SIDE 20
#define BUSY_REACH 7
#define BUSY_EDGE 8

// The circle, static state of busy.c:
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
    Color *under;
    Rect under_rect;
    Rect positioned_rect;
    int under_saved;
    unsigned int stage_drawn;
} Busy;

// a circle with nothing asked; and its cell given back
void busy_init(const BusyStillCfg *args);
// the circle gone, with no cell and no kept pixels
void busy_end(const BusyStillCfg *args);
// the circle, to read
const Busy *busy_state(const BusyCfg *args);
// whether an ask is; and when it began to, in `*since`: 1, or 0 where none is
void busy_work(const BusyRunningCfg *args);
int busy_waiting(const BusySinceCfg *args);
// a tick. The circle comes where a request is past the wait. It goes where none is and its least time is past. The
// result is 1 where it came or went. Then the milliseconds from `now` until the next tick, 0 where none is due
int busy_tick(const BusyRunningCfg *args);
unsigned long long busy_next_deadline_ms(const BusyCfg *args);
// the stage located, the first while it is stationary; and whether it is stationary, its pictures made again
// for it
unsigned int busy_stage_at(const BusyCfg *args);
void busy_still(const BusyStillCfg *args);
// the circle's rectangle in `frame`, at the editor's foot on its right
Rect busy_rect(const BusyFrameCfg *args);
// the circle positioned at the end of a whole frame, with its pictures made where the frame needs them. The code first
// keeps the pixels under it. Then a step of its stage alone: the kept pixels go back and the stage blits over them.
// The result is the rectangle to show again, empty where the code kept none
void window_busy_draw(const BusyFrameCfg *args);
Rect busy_redrawn(const BusyFrameCfg *args);
struct BusyFrameCfg
{
    unsigned long long now_ms;
    const WindowFrame *frame;
    Raster *raster;
    const Palette *palette;
};

struct BusyRunningCfg
{
    unsigned long long now_ms;
    int running;
};

struct BusyCfg
{
    unsigned long long now_ms;
};

struct BusyStillCfg
{
    int still;
};

struct BusySinceCfg
{
    unsigned long long *since;
};

typedef struct
{
    void (*init)(const BusyStillCfg *args);
    void (*still)(const BusyStillCfg *args);
    void (*end)(const BusyStillCfg *args);
} BusyStillNs;
EMBED_TABLE_LAYOUT(BusyStillNs, init, still, end);
EMBED_TABLE_STORAGE BusyStillNs busy_still_table EMBED_UNUSED = {
    .init = busy_init,
    .still = busy_still,
    .end = busy_end,
};

typedef struct
{
    void (*work)(const BusyRunningCfg *args);
    int (*tick)(const BusyRunningCfg *args);
} BusyRunningNs;
EMBED_TABLE_LAYOUT(BusyRunningNs, work, tick);
EMBED_TABLE_STORAGE BusyRunningNs busy_running EMBED_UNUSED = {
    .work = busy_work,
    .tick = busy_tick,
};

typedef struct
{
    int (*waiting)(const BusySinceCfg *args);
} BusySinceNs;
EMBED_TABLE_LAYOUT(BusySinceNs, waiting);
EMBED_TABLE_STORAGE BusySinceNs busy_since EMBED_UNUSED = {
    .waiting = busy_waiting,
};

typedef struct
{
    unsigned long long (*next_deadline_ms)(const BusyCfg *args);
    unsigned int (*stage_at)(const BusyCfg *args);
    const Busy *(*state)(const BusyCfg *args);
} BusyNs;
EMBED_TABLE_LAYOUT(BusyNs, next_deadline_ms, stage_at, state);
EMBED_TABLE_STORAGE BusyNs window_busy EMBED_UNUSED = {
    .next_deadline_ms = busy_next_deadline_ms,
    .stage_at = busy_stage_at,
    .state = busy_state,
};

typedef struct
{
    Rect (*rect)(const BusyFrameCfg *args);
    void (*draw)(const BusyFrameCfg *args);
    Rect (*redrawn)(const BusyFrameCfg *args);
} BusyFrameNs;
EMBED_TABLE_LAYOUT(BusyFrameNs, rect, draw, redrawn);
EMBED_TABLE_STORAGE BusyFrameNs busy_frame EMBED_UNUSED = {
    .rect = busy_rect,
    .draw = window_busy_draw,
    .redrawn = busy_redrawn,
};

#endif
