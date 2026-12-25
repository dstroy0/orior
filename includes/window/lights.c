// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lights.c: the window's lights, placed over the largest monitor's size and the frame's key point
#include "lights.h"

// The height of the key light above the glass, as a share of the larger side of the largest monitor. It is near enough
// that the reflection sits elsewhere on each button, as one light over the pane does. The place of the fill light past
// the monitor's bottom right corner as shares of its width and height, its height, and its strength
#define LIGHTS_KEY_Z 0.5
#define LIGHTS_FILL_X 1.2
#define LIGHTS_FILL_Y 1.2
#define LIGHTS_FILL_Z 0.9
#define LIGHTS_FILL_STRENGTH 0.15

// The largest monitor's width and height, which the lights hang over. The window gives them once as it begins, and a
// size of the window does not move them
static unsigned int s_lights_width;
static unsigned int s_lights_height;

void lights_display(const LightsCfg *args)
{
    s_lights_width = args->width;
    s_lights_height = args->height;
}

unsigned int lights_placed(const LightsCfg *args)
{
    const double width = (double)s_lights_width;
    const double height = (double)s_lights_height;
    const double larger = (width > height) ? width : height;
    args->lights[0] = (Light){args->key_x, args->key_y, LIGHTS_KEY_Z * larger, 1.0};
    args->lights[1] =
        (Light){LIGHTS_FILL_X * width, LIGHTS_FILL_Y * height, LIGHTS_FILL_Z * larger, LIGHTS_FILL_STRENGTH};
    return 2u;
}

unsigned int window_lights(const LightsCfg *args)
{
    const WindowFrame *const frame = args->frame;
    // the key light over the mark in the bar: the middle of the side menu's width across and of the top menu's height
    // down
    return EMBED_CALL(lights_placed, LightsCfg, .lights = args->lights, .key_x = (double)frame->side_menu.width / 2.0,
                      .key_y = (double)frame->top_menu.height / 2.0);
}
