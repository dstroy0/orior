// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_pad.h: the pads of macOS, which the body of the window calls on the main thread (macos_pad.c). A manager of the
// HID on the main run loop gives each pad joined and gone, and each value that changes
#ifndef MACOS_PAD_H
#define MACOS_PAD_H
#include "../../../window/system.h"

typedef struct MacosPadsCfg MacosPadsCfg;

// The pads read, each input given to `each` with `context`, with the mappings of `pads`. The answer is 1, or 0 where
// the system refuses the manager or the pool has no cell
int macos_pads_on(const MacosPadsCfg *args);
// The pads of the window `context` no longer read: each pad goes on as a pad gone. Pads of another window, or no pads,
// change nothing
void macos_pads_off(const MacosPadsCfg *args);

struct MacosPadsCfg
{
    void (*each)(void *context, const GuiInput *input);
    void *context;
    const GuiSystemPadsCfg *pads;
};

#endif
