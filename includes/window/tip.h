// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tip.h: the tooltip. The label of the button that the pointer rests on, and its keys where it has any, in a panel box
// under the button. The label is in the interface face and the keys come after it in the quieter text. A rest starts
// as the pointer comes onto a button. The tip shows as the rest ends, and goes as the pointer leaves the button,
// presses or types (tip.c)
#ifndef WINDOW_TIP_H
#define WINDOW_TIP_H
#include "../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "glyphs.h"
#include "palette.h"

typedef struct TipRasterCfg TipRasterCfg;
typedef struct TipPointCfg TipPointCfg;
typedef struct TipCfg TipCfg;

// the rest on a button before its tip shows, in milliseconds. Then the sizes in the pixels of the page. First the
// padding of the box across and down, then the gap between the label and the keys. Last, how far the box is off the
// button
#define TIP_REST_MS 600ULL
#define TIP_PAD_X 8
#define TIP_PAD_Y 4
#define TIP_GAP 10
#define TIP_OFF 4

// The tip, static state of tip.c:
//   - the label of the button that the pointer is on, EMBED_NULL off each button, and its keys, EMBED_NULL or empty for
//   none.
//   - the rectangle of the button, and whether the box is beside the button in place of under it. Beside is at its
//     right, as the box of a side_menu tool is.
//   - when the rest on it ends, and whether the tip shows.
//   - the rectangle of the box where it was last drawn, empty while it does not show.
typedef struct
{
    const char *label;
    const char *keys;
    Rect anchor;
    int beside;
    unsigned long long due_ms;
    int displayed;
    Rect rect;
} Tip;

// a tip on no button
void tip_init(const TipCfg *args);
// the tip, to read
const Tip *tip_state(const TipCfg *args);
// the pointer at `time_ms` on the button `anchor`, with the label `label` and `keys`. Its box goes `beside` the button
// or under it. The pointer is on no button where `label` is EMBED_NULL.
// Another button starts the rest again, and the same button keeps it. The result is 1 where a tip that showed went
int tip_point(const TipPointCfg *args);
// the clock at `time_ms`: 1 where the rest ended and the tip came to show. With `at_once`, the rest ends now
int tip_tick(const TipCfg *args);
// when the tip next wants a tick, in milliseconds, 0 for never
unsigned long long tip_deadline_ms(const TipCfg *args);
// the tip, drawn inside `bounds` at `scale`. It goes under its button, centered on it, or above the button where below
// has no room. Where the tip is beside the button, it goes at the right of the button, centered on its row.
// The label is in the interface face in the color of the text, and the keys after it in the quieter text. The code
// records the rectangle of the box
void tip_draw(const TipRasterCfg *args);
struct TipRasterCfg
{
    Raster *raster;
    const Palette *palette;
    Rect bounds;
    int scale;
};

struct TipPointCfg
{
    const char *label;
    const char *keys;
    Rect anchor;
    int beside;
    unsigned long long time_ms;
};

struct TipCfg
{
    unsigned long long time_ms;
    int at_once;
};

typedef struct
{
    void (*init)(const TipCfg *args);
} TipNs;
EMBED_TABLE_LAYOUT(TipNs, init);
EMBED_TABLE_STORAGE TipNs window_tip EMBED_UNUSED = {
    .init = tip_init,
};

typedef struct
{
    int (*point)(const TipPointCfg *args);
} TipPointNs;
EMBED_TABLE_LAYOUT(TipPointNs, point);
EMBED_TABLE_STORAGE TipPointNs tip_pointer EMBED_UNUSED = {
    .point = tip_point,
};

typedef struct
{
    int (*tick)(const TipCfg *args);
} TipTimeNs;
EMBED_TABLE_LAYOUT(TipTimeNs, tick);
EMBED_TABLE_STORAGE TipTimeNs tip_time EMBED_UNUSED = {
    .tick = tip_tick,
};

typedef struct
{
    unsigned long long (*deadline_ms)(const TipCfg *args);
    const Tip *(*state)(const TipCfg *args);
} TipReadNs;
EMBED_TABLE_LAYOUT(TipReadNs, deadline_ms, state);
EMBED_TABLE_STORAGE TipReadNs window_tip_read EMBED_UNUSED = {
    .deadline_ms = tip_deadline_ms,
    .state = tip_state,
};

typedef struct
{
    void (*draw)(const TipRasterCfg *args);
} TipRasterNs;
EMBED_TABLE_LAYOUT(TipRasterNs, draw);
EMBED_TABLE_STORAGE TipRasterNs tip_raster EMBED_UNUSED = {
    .draw = tip_draw,
};

#endif
