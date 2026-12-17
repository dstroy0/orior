// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_pad.h: the pads of Linux, which the body of the window calls on its thread (linux_pad.c). Each pad is a device
// of evdev under /dev/input. Its descriptor and the inotify on the folder join the wait of the window's loop
#ifndef LINUX_PAD_H
#define LINUX_PAD_H
#include "../../../window/system.h"
#include "../posix_kernel.h"

// the descriptors that the pads add to a wait at most: the inotify on the folder and one for each pad
#define LINUX_PADS_WAITS (GUI_GAMEPADS + 1u)

typedef struct LinuxPadsCfg LinuxPadsCfg;

// The pads read, each input given to `each` with `context`, with the mappings of `pads`. The answer is 1, or 0 where
// the pool has no cell
int linux_pads_on(const LinuxPadsCfg *args);
// The pads of the window `context` no longer read: each pad goes on as a pad gone, and each descriptor closes. Pads of
// another window, or no pads, change nothing
void linux_pads_off(const LinuxPadsCfg *args);
// The descriptors of the pads put in `waits`, LINUX_PADS_WAITS at most. The answer is their count
unsigned int linux_pads_waits(const LinuxPadsCfg *args);
// Each of the `count` descriptors of `waits_read` that is ready read: a change of the folder, or the events of a pad
void linux_pads_ready(const LinuxPadsCfg *args);

struct LinuxPadsCfg
{
    void (*each)(void *context, const GuiInput *input);
    void *context;
    const GuiSystemPadsCfg *pads;
    KernelWait *waits;
    const KernelWait *waits_read;
    unsigned int count;
};

#endif
