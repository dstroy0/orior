// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pad.h: the pads of a game, as one tick sees them. The inputs of the window's pads fold into one record for each pad.
// A record holds the buttons down, the presses and the releases of the tick, and the value of each button. It also
// holds each stick past its dead zone. A tick reads the records, then ends, which clears its presses and releases.
// The fold takes no memory: the records are the caller's (pad.c)
#ifndef REDDO2D_PAD_H
#define REDDO2D_PAD_H
#include "../../window/gamepad.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

// The dead zone of a stick where the game gives none. It is the distance from the middle that the stick goes before it
// moves, in the units of an axis
#define REDDO2D_PAD_DEAD_ZONE 8000

// A pad as a tick sees it: 1 where a device is in it, and the name of its device. Then a bit for each button of the
// standard pad, in its order: the buttons down, the presses of the tick and its releases. Then the value of
// each button from 0 to GUI_GAMEPAD_FULL, and of each axis from -GUI_GAMEPAD_FULL to GUI_GAMEPAD_FULL past the dead
// zone. Last, each axis as its input gave it, which the dead zone of its stick reads
typedef struct
{
    unsigned int joined;
    char name[GUI_GAMEPAD_NAME_BYTES];
    embed_u32 down;
    embed_u32 pressed;
    embed_u32 released;
    int buttons[GUI_GAMEPAD_BUTTONS];
    int axes[GUI_GAMEPAD_AXES];
    int axes_given[GUI_GAMEPAD_AXES];
} Reddo2dPad;

// The pads of a game, one for each pad of the window
typedef struct
{
    Reddo2dPad pads[GUI_GAMEPADS];
} Reddo2dPads;

typedef struct Reddo2dPadCfg Reddo2dPadCfg;

// The input `input` folded into `pads`. A pad joined takes its name, and a pad gone releases each button down and
// centers its sticks. A button is down at GUI_GAMEPAD_PRESS and above. A stick inside `dead_zone` of its middle, 0 for
// REDDO2D_PAD_DEAD_ZONE, is at its middle, and past it runs from 0 to full along its direction. An input of another
// type, or of a pad past GUI_GAMEPADS, changes nothing
void reddo2d_pad_folded(const Reddo2dPadCfg *args);
// the tick of `pads` ended: the next tick has no press and no release until an input comes
void reddo2d_pad_ticked(const Reddo2dPadCfg *args);

struct Reddo2dPadCfg
{
    Reddo2dPads *pads;
    const GuiInput *input;
    int dead_zone;
};

typedef struct
{
    void (*folded)(const Reddo2dPadCfg *args);
    void (*ticked)(const Reddo2dPadCfg *args);
} Reddo2dPadNs;
EMBED_TABLE_LAYOUT(Reddo2dPadNs, folded, ticked);
EMBED_TABLE_STORAGE Reddo2dPadNs reddo2d_pad EMBED_UNUSED = {
    .folded = reddo2d_pad_folded,
    .ticked = reddo2d_pad_ticked,
};

#endif
