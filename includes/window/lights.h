// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lights.h: the window's lights, the places that every lit thing in the window reflects. The key light is over the
// program's mark at the top menu's head. A dim fill light is beyond the largest monitor's bottom right corner
// (lights.c)
#ifndef WINDOW_LIGHTS_H
#define WINDOW_LIGHTS_H
#include "../graphics/glass/bead.h"
#include "embed_dispatch_layout.h"
#include "frame.h"

typedef struct LightsCfg LightsCfg;

// The lights of the window, into `lights`, LIGHTS_MAX of them: how many. The lights stay where they are over the
// largest monitor's size, whatever the size of the window. Thus a bead's bake stays as the window's size changes.
//
// The key light hangs over the mark of the program, half the larger side of the largest monitor above the glass. Thus
// every reflection points to that corner, and a pressed bead sinks away from it. The fill light is beyond the bottom
// right corner of the largest monitor, and thus the far rims are not black. The placed lights are the same with the
// key light over `key_x`, `key_y`, for a window of its own with no frame. The display call keeps the largest monitor's
// `width` and `height` for the lights, once, as the window begins
unsigned int window_lights(const LightsCfg *args);
unsigned int lights_placed(const LightsCfg *args);
void lights_display(const LightsCfg *args);

struct LightsCfg
{
    Light *lights;
    const WindowFrame *frame;
    unsigned int width;
    unsigned int height;
    double key_x;
    double key_y;
};

typedef struct
{
    unsigned int (*lights)(const LightsCfg *args);
    unsigned int (*placed)(const LightsCfg *args);
    void (*display)(const LightsCfg *args);
} LightsNs;
EMBED_TABLE_LAYOUT(LightsNs, lights, placed, display);
EMBED_TABLE_STORAGE LightsNs lights_table EMBED_UNUSED = {
    .lights = window_lights,
    .placed = lights_placed,
    .display = lights_display,
};

#endif
