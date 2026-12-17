// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ground.h: the window's background: the lattice drawn into a raster every frame starts from. It is redrawn only when
// the lattice next changes on screen, and its clock stops while the window is off screen (ground.c)
#ifndef GUI_BACKGROUND_H
#define GUI_BACKGROUND_H
#include "embed_dispatch_layout.h"
#include "lattice.h"
#include "palette.h"

typedef struct GuiBackgroundRasterCfg GuiBackgroundRasterCfg;
typedef struct GuiBackgroundCfg GuiBackgroundCfg;
typedef struct GuiBackgroundClockCfg GuiBackgroundClockCfg;
typedef struct GuiBackgroundPaintCfg GuiBackgroundPaintCfg;

// How the order of a dot shades it: ink from the least ordered to the max, and radius in page pixels
#define GUI_BACKGROUND_DIM 0.85
#define GUI_BACKGROUND_FAINTEST (0.426 * GUI_BACKGROUND_DIM)
#define GUI_BACKGROUND_BRIGHTEST 0.42
#define GUI_BACKGROUND_RADIUS 0.59
#define GUI_BACKGROUND_RADIUS_SPREAD 0.16
// how many times slower than the window's clock the lattice moves
#define GUI_LATTICE_SLOWING 2.0

// The stamps of the dots. A dot's center goes to the nearest of GUI_BACKGROUND_STAMP_STEPS places in its pixel each
// way, the step at which the lattice shows a move. Then the most pixels of one stamp. A layout whose dots pass it
// draws each dot at its place whole, to the same pixels
#define GUI_BACKGROUND_STAMP_STEPS 4u
#define GUI_BACKGROUND_STAMP_PIXELS 81u
#define GUI_BACKGROUND_STAMP_PLACES (GUI_BACKGROUND_STAMP_STEPS * GUI_BACKGROUND_STAMP_STEPS)

// The clock is `now - start_ms`, or `paused_ms - start_ms` while paused. `paused_ms` is 0 while it runs. `next_draw_ms`
// is on that clock.
//
// The stamps hold a stamp of a dot of the largest shade for each place of its center in its pixel. Each has its count
// of pixels. A dot of any shade draws from them. `stamped` is 1 where the layout made them.
//
// `next` is the raster that a paint off the window's thread draws into, while the window draws from `raster`. Its
// pixels are NULL where the ground has none, and then the ground draws on the window's thread. `painting` is 1 while a
// paint is out. The window's thread alone reads and writes it
typedef struct
{
    GuiRaster raster;
    GuiRaster next;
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
    unsigned char stamp_counts[GUI_BACKGROUND_STAMP_PLACES];
    GuiRasterStampPixel stamps[GUI_BACKGROUND_STAMP_PLACES][GUI_BACKGROUND_STAMP_PIXELS];
} GuiBackground;

// Takes a lattice instance and starts the clock. Returns 0 when no instance is free.
int gui_background_init(const GuiBackgroundCfg *args);
// Lets go of the rasters, which the caller owns, and of the lattice instance.
void gui_background_free(const GuiBackgroundCfg *args);
// Lets go of the pages of the lattice instance, and keeps the instance. The next layout takes the pages again.
void gui_background_given(const GuiBackgroundCfg *args);
// Stops the clock when `paused` is 1, and restarts it where it stopped when 0.
void gui_background_pause(const GuiBackgroundCfg *args);
// Lays the lattice over a `width` by `height` window at `scale` and draws into `raster`, which the caller owns. Returns
// 0 when the call could not position the lattice. The raster then holds the deep color alone. `raster_next` is the
// ground's next raster at the same size, or NULL for none. The caller owns it too. No paint is out during the call.
int gui_background_layout(const GuiBackgroundRasterCfg *args);
// Draws the deep color and every dot at the clock's time.
void gui_background_draw(const GuiBackgroundRasterCfg *args);
// Redraws when the clock reached `next_draw_ms`. Returns 1 when it drew.
int gui_background_tick(const GuiBackgroundRasterCfg *args);
// The next draw's deadline, or 0 for none while paused, not positioned or a paint is out.
unsigned long long gui_background_next_deadline_ms(const GuiBackgroundClockCfg *args);
// Milliseconds that the clock ran.
unsigned long long gui_background_elapsed_ms(const GuiBackgroundClockCfg *args);
// 1 where the clock reached `next_draw_ms` while the lattice has its place, the clock runs and no paint is out.
int gui_background_due(const GuiBackgroundClockCfg *args);
// The deep color `deep` and every dot at `elapsed_ms` of the clock, drawn into `next`. The result is the moment on the
// clock at which the lattice next shows a change. The call reads only what the layout set, and writes only `next` and
// the dots of the lattice. Thus a thread other than the window's can make it while the window draws from `raster`.
// The window's thread then changes nothing that the layout set until the paint ends.
unsigned long long gui_background_paint(const GuiBackgroundPaintCfg *args);
// The paint shown: `next` in place of `raster`, the moment `next_draw_ms` the next to draw at, and no paint out.
void gui_background_shown(const GuiBackgroundPaintCfg *args);
struct GuiBackgroundCfg
{
    unsigned long long now_ms;
    GuiBackground *background_fill;
    int paused;
};

struct GuiBackgroundRasterCfg
{
    unsigned long long now_ms;
    GuiBackground *background_fill;
    const GuiRaster *raster;
    const GuiRaster *raster_next;
    unsigned int width;
    unsigned int height;
    int scale;
    const GuiPalette *palette;
};

struct GuiBackgroundClockCfg
{
    unsigned long long now_ms;
    const GuiBackground *background_fill;
};

struct GuiBackgroundPaintCfg
{
    GuiBackground *background_fill;
    unsigned long long elapsed_ms;
    GuiColor deep;
    unsigned long long next_draw_ms;
};

typedef struct
{
    int (*init)(const GuiBackgroundCfg *args);
    void (*free)(const GuiBackgroundCfg *args);
    void (*pause)(const GuiBackgroundCfg *args);
    void (*given)(const GuiBackgroundCfg *args);
} GuiBackgroundNs;
EMBED_TABLE_LAYOUT(GuiBackgroundNs, init, free, pause, given);
EMBED_TABLE_STORAGE GuiBackgroundNs gui_background EMBED_UNUSED = {
    .init = gui_background_init,
    .free = gui_background_free,
    .pause = gui_background_pause,
    .given = gui_background_given,
};

typedef struct
{
    int (*layout)(const GuiBackgroundRasterCfg *args);
    void (*draw)(const GuiBackgroundRasterCfg *args);
    int (*tick)(const GuiBackgroundRasterCfg *args);
} GuiBackgroundRasterNs;
EMBED_TABLE_LAYOUT(GuiBackgroundRasterNs, layout, draw, tick);
EMBED_TABLE_STORAGE GuiBackgroundRasterNs gui_background_raster EMBED_UNUSED = {
    .layout = gui_background_layout,
    .draw = gui_background_draw,
    .tick = gui_background_tick,
};

typedef struct
{
    unsigned long long (*next_deadline_ms)(const GuiBackgroundClockCfg *args);
    unsigned long long (*elapsed_ms)(const GuiBackgroundClockCfg *args);
    int (*due)(const GuiBackgroundClockCfg *args);
} GuiBackgroundClockNs;
EMBED_TABLE_LAYOUT(GuiBackgroundClockNs, next_deadline_ms, elapsed_ms, due);
EMBED_TABLE_STORAGE GuiBackgroundClockNs gui_background_clock EMBED_UNUSED = {
    .next_deadline_ms = gui_background_next_deadline_ms,
    .elapsed_ms = gui_background_elapsed_ms,
    .due = gui_background_due,
};

typedef struct
{
    unsigned long long (*paint)(const GuiBackgroundPaintCfg *args);
    void (*shown)(const GuiBackgroundPaintCfg *args);
} GuiBackgroundPaintNs;
EMBED_TABLE_LAYOUT(GuiBackgroundPaintNs, paint, shown);
EMBED_TABLE_STORAGE GuiBackgroundPaintNs gui_background_paint_table EMBED_UNUSED = {
    .paint = gui_background_paint,
    .shown = gui_background_shown,
};

#endif
