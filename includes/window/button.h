// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// button.h: a group of buttons as beads of water on the glass. It is the tools of the side menu, the tools of the top
// menu, or the window controls. The atlas of their beads lies over a segment of the bead part of the block. The call
// bakes it in the bead colors of the palette, under the lights of the window. Each button has its press, a slide from
// which the frame reads the frame of the bead. Also the button that the user keeps pressed.
//
// A press sinks and flattens the own bead of the button over BUTTONS_PRESS_MS. The release springs it back with a
// wobble over BUTTONS_RELEASE_MS (button.c)
#ifndef WINDOW_BUTTON_H
#define WINDOW_BUTTON_H
#include "../graphics/glass/bead.h"
#include "claim.h"
#include "embed_dispatch_layout.h"
#include "palette.h"

typedef struct ButtonsCfg ButtonsCfg;
typedef struct ButtonsBakeCfg ButtonsBakeCfg;
typedef struct ButtonsMoveCfg ButtonsMoveCfg;
typedef struct ButtonsDrawCfg ButtonsDrawCfg;

// the press and the release, in milliseconds
#define BUTTONS_PRESS_MS 90ULL
#define BUTTONS_RELEASE_MS 320ULL

// The buttons: the atlas of their beads. The press of each button, FIXED_ONE at rest to twice that pressed, below
// rest in the wobble. Then the button that stays pressed, BEAD_TOOLS_MAX for none
typedef struct
{
    BeadAtlas atlas;
    Slide press[BEAD_TOOLS_MAX];
    unsigned int pressed;
} Buttons;

// buttons at rest with nothing baked
void buttons_init(const ButtonsCfg *args);
// the bytes that the atlas of the beads takes for `tools` buttons `width` by `height` pixels at max. The margin `pad`
// goes round each, with the reach `reach`. The result is 0 where the bead refuses the sizes.
//
// Then the atlas arranged for them, over `pixels`, which the caller passes with the bytes in it:
//   - their beads are of `shape`, with the corner `radius`.
//   - the top lefts of their cells in the window are `cells`, with the own width and height of each button, 0 for the
//     max.
//   - `light_count` lights of `lights` light them in the bead colors of the palette.
//
// The result is 1, or 0 where there are no pixels or the bead refuses the sizes. A button whose frames had a bake for
// the same sizes, shape, place, lights and colors keeps them
unsigned long long buttons_bytes(const ButtonsBakeCfg *args);
int buttons_bake(const ButtonsBakeCfg *args);
// the button `tool` pressed at `time_ms`, and it stays pressed. Then the pressed button let go at `time_ms`, which
// springs its bead back with a wobble
void buttons_press(const ButtonsMoveCfg *args);
void buttons_release(const ButtonsMoveCfg *args);
// when the buttons' presses end at `time_ms`, 0 where none runs
unsigned long long buttons_end_ms(const ButtonsCfg *args);
// the bead of the button `tool`, drawn as its press is at `time_ms`, with the top left of its cell at x, y, inside
// `clip`. The draw takes `fade` of 255 off its opacity, 0 for the bead whole
void buttons_draw(const ButtonsDrawCfg *args);

struct ButtonsCfg
{
    Buttons *buttons;
    const Buttons *buttons_read;
    unsigned long long time_ms;
};
struct ButtonsBakeCfg
{
    Buttons *buttons;
    const Palette *palette;
    unsigned int width;
    unsigned int height;
    unsigned int pad;
    unsigned int reach;
    unsigned int shape;
    unsigned int radius;
    const Rect *cells;
    unsigned int tools;
    const Light *lights;
    unsigned int light_count;
    Color *pixels;
};
struct ButtonsMoveCfg
{
    Buttons *buttons;
    unsigned int tool;
    unsigned long long time_ms;
};
struct ButtonsDrawCfg
{
    Buttons *buttons;
    Raster *raster;
    unsigned int tool;
    int x;
    int y;
    unsigned int fade;
    unsigned long long time_ms;
    Rect clip;
};
typedef struct
{
    void (*init)(const ButtonsCfg *args);
    unsigned long long (*end_ms)(const ButtonsCfg *args);
} ButtonsNs;
EMBED_TABLE_LAYOUT(ButtonsNs, init, end_ms);
EMBED_TABLE_STORAGE ButtonsNs window_buttons EMBED_UNUSED = {
    .init = buttons_init,
    .end_ms = buttons_end_ms,
};
typedef struct
{
    unsigned long long (*bytes)(const ButtonsBakeCfg *args);
    int (*bake)(const ButtonsBakeCfg *args);
} ButtonsBakeNs;
EMBED_TABLE_LAYOUT(ButtonsBakeNs, bytes, bake);
EMBED_TABLE_STORAGE ButtonsBakeNs buttons_bake_table EMBED_UNUSED = {
    .bytes = buttons_bytes,
    .bake = buttons_bake,
};
typedef struct
{
    void (*press)(const ButtonsMoveCfg *args);
    void (*release)(const ButtonsMoveCfg *args);
} ButtonsMoveNs;
EMBED_TABLE_LAYOUT(ButtonsMoveNs, press, release);
EMBED_TABLE_STORAGE ButtonsMoveNs buttons_move EMBED_UNUSED = {
    .press = buttons_press,
    .release = buttons_release,
};
typedef struct
{
    void (*draw)(const ButtonsDrawCfg *args);
} ButtonsDrawNs;
EMBED_TABLE_LAYOUT(ButtonsDrawNs, draw);
EMBED_TABLE_STORAGE ButtonsDrawNs buttons_draw_table EMBED_UNUSED = {
    .draw = buttons_draw,
};
#endif
