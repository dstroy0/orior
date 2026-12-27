// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ground.h: the window's background: the lattice drawn into a raster every frame starts from. It is redrawn only when
// the lattice next changes on screen, and its clock stops while the window is off screen (ground.c)
#ifndef BACKGROUND_H
#define BACKGROUND_H
#include "embed_dispatch_layout.h"
#include "lattice.h"
#include "palette.h"

typedef struct BackgroundRasterCfg BackgroundRasterCfg;
typedef struct BackgroundCfg BackgroundCfg;
typedef struct BackgroundClockCfg BackgroundClockCfg;
typedef struct BackgroundPaintCfg BackgroundPaintCfg;

// How the order of a dot shades it: ink from the least ordered to the max, and radius in page pixels
#define BACKGROUND_DIM 0.85
#define BACKGROUND_FAINTEST (0.426 * BACKGROUND_DIM)
#define BACKGROUND_BRIGHTEST 0.42
#define BACKGROUND_RADIUS 0.59
#define BACKGROUND_RADIUS_SPREAD 0.16
// how many times slower than the window's clock the lattice moves
#define LATTICE_SLOWING 2.0

// The stamps of the dots. A dot's center goes to the nearest of BACKGROUND_STAMP_STEPS places in its pixel each
// way, the step at which the lattice shows a move. Then the most pixels of one stamp. A layout whose dots pass it
// draws each dot at its place whole, to the same pixels
#define BACKGROUND_STAMP_STEPS 4u
#define BACKGROUND_STAMP_PIXELS 81u
#define BACKGROUND_STAMP_PLACES (BACKGROUND_STAMP_STEPS * BACKGROUND_STAMP_STEPS)

// The clock is `now - start_ms`, or `paused_ms - start_ms` while paused. `paused_ms` is 0 while it runs. `next_draw_ms`
// is on that clock.
//
// The stamps hold a stamp of a dot of the largest shade for each place of its center in its pixel. Each has its count
// of pixels. A dot of any shade draws from them. `stamped` is 1 where the layout made them.
//
// `next` is the raster that a paint off the window's thread draws into, while the window draws from `raster`. Its
// pixels are EMBED_NULL where the ground has none, and then the ground draws on the window's thread. `painting` is 1
// while a paint is out. The window's thread alone reads and writes it
typedef struct
{
    Raster raster;
    Raster next;
    int painting;
    embed_u32 lattice_index;
    unsigned int width;
    unsigned int height;
    int scale;
    int positioned;
    LatticeShades shades;
    unsigned long long start_ms;
    unsigned long long paused_ms;
    unsigned long long next_draw_ms;
    unsigned int frames;
    int stamped;
    unsigned char stamp_counts[BACKGROUND_STAMP_PLACES];
    RasterStampPixel stamps[BACKGROUND_STAMP_PLACES][BACKGROUND_STAMP_PIXELS];
} Background;

// Takes a lattice instance and starts the clock. Returns 0 when no instance is free.
int background_init(const BackgroundCfg *args);
// Lets go of the rasters, which the caller owns, and of the lattice instance.
void background_free(const BackgroundCfg *args);
// Lets go of the pages of the lattice instance, and keeps the instance. The next layout takes the pages again.
void background_given(const BackgroundCfg *args);
// Stops the clock when `paused` is 1, and restarts it where it stopped when 0.
void background_pause(const BackgroundCfg *args);
// Lays the lattice over a `width` by `height` window at `scale` and draws into `raster`, which the caller owns. Returns
// 0 when the call could not position the lattice. The raster then holds the deep color alone. `raster_next` is the
// ground's next raster at the same size, or EMBED_NULL for none. The caller owns it too. No paint is out during the
// call.
int background_layout(const BackgroundRasterCfg *args);
// Draws the deep color and every dot at the clock's time.
void background_draw(const BackgroundRasterCfg *args);
// Redraws when the clock reached `next_draw_ms`. Returns 1 when it drew.
int background_tick(const BackgroundRasterCfg *args);
// The next draw's deadline, or 0 for none while paused, not positioned or a paint is out.
unsigned long long background_next_deadline_ms(const BackgroundClockCfg *args);
// Milliseconds that the clock ran.
unsigned long long background_elapsed_ms(const BackgroundClockCfg *args);
// 1 where the clock reached `next_draw_ms` while the lattice has its place, the clock runs and no paint is out.
int background_due(const BackgroundClockCfg *args);
// The deep color `deep` and every dot at `elapsed_ms` of the clock, drawn into `next`. The result is the moment on the
// clock at which the lattice next shows a change. The call reads only what the layout set, and writes only `next` and
// the dots of the lattice. Thus a thread other than the window's can make it while the window draws from `raster`.
// The window's thread then changes nothing that the layout set until the paint ends.
unsigned long long background_paint(const BackgroundPaintCfg *args);
// The paint shown: `next` in place of `raster`, the moment `next_draw_ms` the next to draw at, and no paint out.
void background_shown(const BackgroundPaintCfg *args);
struct BackgroundCfg
{
    unsigned long long now_ms;
    Background *background_fill;
    int paused;
};

struct BackgroundRasterCfg
{
    unsigned long long now_ms;
    Background *background_fill;
    const Raster *raster;
    const Raster *raster_next;
    unsigned int width;
    unsigned int height;
    int scale;
    const Palette *palette;
};

struct BackgroundClockCfg
{
    unsigned long long now_ms;
    const Background *background_fill;
};

struct BackgroundPaintCfg
{
    Background *background_fill;
    unsigned long long elapsed_ms;
    Color deep;
    unsigned long long next_draw_ms;
};

typedef struct
{
    int (*init)(const BackgroundCfg *args);
    void (*free)(const BackgroundCfg *args);
    void (*pause)(const BackgroundCfg *args);
    void (*given)(const BackgroundCfg *args);
} BackgroundNs;
EMBED_TABLE_LAYOUT(BackgroundNs, init, free, pause, given);
EMBED_TABLE_STORAGE BackgroundNs window_background EMBED_UNUSED = {
    .init = background_init,
    .free = background_free,
    .pause = background_pause,
    .given = background_given,
};

typedef struct
{
    int (*layout)(const BackgroundRasterCfg *args);
    void (*draw)(const BackgroundRasterCfg *args);
    int (*tick)(const BackgroundRasterCfg *args);
} BackgroundRasterNs;
EMBED_TABLE_LAYOUT(BackgroundRasterNs, layout, draw, tick);
EMBED_TABLE_STORAGE BackgroundRasterNs window_background_raster EMBED_UNUSED = {
    .layout = background_layout,
    .draw = background_draw,
    .tick = background_tick,
};

typedef struct
{
    unsigned long long (*next_deadline_ms)(const BackgroundClockCfg *args);
    unsigned long long (*elapsed_ms)(const BackgroundClockCfg *args);
    int (*due)(const BackgroundClockCfg *args);
} BackgroundClockNs;
EMBED_TABLE_LAYOUT(BackgroundClockNs, next_deadline_ms, elapsed_ms, due);
EMBED_TABLE_STORAGE BackgroundClockNs background_clock EMBED_UNUSED = {
    .next_deadline_ms = background_next_deadline_ms,
    .elapsed_ms = background_elapsed_ms,
    .due = background_due,
};

typedef struct
{
    unsigned long long (*paint)(const BackgroundPaintCfg *args);
    void (*shown)(const BackgroundPaintCfg *args);
} BackgroundPaintNs;
EMBED_TABLE_LAYOUT(BackgroundPaintNs, paint, shown);
EMBED_TABLE_STORAGE BackgroundPaintNs background_paint_table EMBED_UNUSED = {
    .paint = background_paint,
    .shown = background_shown,
};

#endif
