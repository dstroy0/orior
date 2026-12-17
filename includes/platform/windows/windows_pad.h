// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_pad.h: the pads of Windows, which the body of the window calls on its thread (windows_pad.c). A pad of the
// HID comes as raw input. An XInput pad comes from a read of XInput at each beat of a timer of the window
#ifndef WINDOWS_PAD_H
#define WINDOWS_PAD_H
#include "../../window/system.h"
#include <windows.h>

// the timer of the window that beats for a read of XInput, and its milliseconds
#define WINDOWS_PADS_TIMER 0x7061u
#define WINDOWS_PADS_TIMER_MS 8u

typedef struct WindowsPadsCfg WindowsPadsCfg;

// The pads read for `window`, each input given to `each` with `context`, with the mappings of `pads`. The answer is 1,
// or 0 where the system refuses the raw input of pads or the pool has no cell
int windows_pads_on(const WindowsPadsCfg *args);
// The pads of `window` no longer read: each pad goes on as a pad gone. A window that does not read pads changes nothing
void windows_pads_off(const WindowsPadsCfg *args);
// The raw input `raw` read where it is of the HID: 1 where it is, which the pads take or pass by, else 0
int windows_pads_read(const WindowsPadsCfg *args);
// The device `device` come where `change` is GIDC_ARRIVAL, else gone
void windows_pads_changed(const WindowsPadsCfg *args);
// each XInput pad read again, at a beat of the timer
void windows_pads_polled(const WindowsPadsCfg *args);

struct WindowsPadsCfg
{
    HWND window;
    void (*each)(void *context, const GuiInput *input);
    void *context;
    const GuiSystemPadsCfg *pads;
    HRAWINPUT raw;
    WPARAM change;
    HANDLE device;
};

#endif
