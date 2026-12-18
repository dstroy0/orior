// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pad.c: the fold of the inputs of pads into the records of a tick (pad.h). A button sets or clears its bit, and marks
// it pressed or released where the bit changes. A stick takes its dead zone round its middle, as XInput advises.
// Thus a stick at a slant moves as fast as a stick straight out
#include "pad.h"
#include "../../arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The stick of the axis `axis` set past the dead zone `dead`: both of its axes, as the distance of the stick from its
// middle. A distance inside the zone is the middle, and past it the stick runs from 0 to full along its direction
static void pad_stick_set(Reddo2dPad *pad, unsigned int axis, int dead)
{
    const unsigned int across = axis - (axis % 2u);
    const float x = (float)pad->axes_given[across];
    const float y = (float)pad->axes_given[across + 1u];
    const float distance = arith_hypot_f32(x, y);
    const float full = (float)GUI_GAMEPAD_FULL;
    const float zone = (float)dead;
    if (distance <= zone)
    {
        pad->axes[across] = 0;
        pad->axes[across + 1u] = 0;
        return;
    }
    const float past = ((distance > full) ? full : distance) - zone;
    const float scale = (past / (full - zone)) * (full / distance);
    // each axis stays inside the full range, which an int holds
    pad->axes[across] = (int)(x * scale);
    pad->axes[across + 1u] = (int)(y * scale);
}

void reddo2d_pad_folded(const Reddo2dPadCfg *args)
{
    const GuiInput *const input = args->input;
    if (input->pad >= GUI_GAMEPADS)
    {
        return;
    }
    Reddo2dPad *const pad = &args->pads->pads[input->pad];
    if (input->type == GUI_INPUT_PAD_JOINED)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pad, .val = 0, .bytes = sizeof(*pad));
        pad->joined = 1u;
        const size_t name = (input->name == NULL) ? 0u
                                                  : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = input->name,
                                                               .cap = GUI_GAMEPAD_NAME_BYTES - 1u);
        if (name != 0u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pad->name, .src = input->name, .bytes = name);
        }
    }
    else if (input->type == GUI_INPUT_PAD_LEFT)
    {
        const embed_u32 released = pad->released | pad->down;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pad, .val = 0, .bytes = sizeof(*pad));
        pad->released = released;
    }
    else if ((input->type == GUI_INPUT_PAD_BUTTON) && (input->control < GUI_GAMEPAD_BUTTONS))
    {
        const embed_u32 bit = 1u << input->control;
        const embed_u32 down = (input->value >= GUI_GAMEPAD_PRESS) ? bit : 0u;
        pad->pressed |= down & ~pad->down;
        pad->released |= ~down & pad->down & bit;
        pad->down = (pad->down & ~bit) | down;
        pad->buttons[input->control] = input->value;
    }
    else if ((input->type == GUI_INPUT_PAD_AXIS) && (input->control < GUI_GAMEPAD_AXES))
    {
        pad->axes_given[input->control] = input->value;
        pad_stick_set(pad, input->control, (args->dead_zone == 0) ? REDDO2D_PAD_DEAD_ZONE : args->dead_zone);
    }
}

void reddo2d_pad_ticked(const Reddo2dPadCfg *args)
{
    for (unsigned int at = 0u; at < GUI_GAMEPADS; at += 1u)
    {
        args->pads->pads[at].pressed = 0u;
        args->pads->pads[at].released = 0u;
    }
}
