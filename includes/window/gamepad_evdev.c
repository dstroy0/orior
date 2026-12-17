// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gamepad_evdev.c: the order of a device of evdev and the read of its events (gamepad.h). The file holds no call of the
// system: linux_pad.c reads the bits, the ranges and the events, and these calls take them as bytes. Thus a check on
// any system gives them the bytes of a device as Linux gave them
#include "gamepad.h"
#include "memoria_operor/memoria_operor.h"

// the types and the codes of evdev that the order and the read use, as input-event-codes.h of Linux names them
#define EVDEV_SYN 0x00u
#define EVDEV_KEY 0x01u
#define EVDEV_ABSOLUTE 0x03u
#define EVDEV_SYN_REPORT 0u
#define EVDEV_SYN_DROPPED 3u
#define EVDEV_BTN_JOYSTICK 0x120u
#define EVDEV_BTN_SOUTH 0x130u
#define EVDEV_BTN_EAST 0x131u
#define EVDEV_BTN_NORTH 0x133u
#define EVDEV_BTN_WEST 0x134u
#define EVDEV_BTN_TL 0x136u
#define EVDEV_BTN_TR 0x137u
#define EVDEV_BTN_TL2 0x138u
#define EVDEV_BTN_TR2 0x139u
#define EVDEV_BTN_SELECT 0x13au
#define EVDEV_BTN_START 0x13bu
#define EVDEV_BTN_MODE 0x13cu
#define EVDEV_BTN_THUMBL 0x13du
#define EVDEV_BTN_THUMBR 0x13eu
#define EVDEV_BTN_DPAD_UP 0x220u
#define EVDEV_BTN_DPAD_DOWN 0x221u
#define EVDEV_BTN_DPAD_LEFT 0x222u
#define EVDEV_BTN_DPAD_RIGHT 0x223u
#define EVDEV_ABS_X 0x00u
#define EVDEV_ABS_Y 0x01u
#define EVDEV_ABS_Z 0x02u
#define EVDEV_ABS_RX 0x03u
#define EVDEV_ABS_RY 0x04u
#define EVDEV_ABS_RZ 0x05u
#define EVDEV_ABS_HAT0X 0x10u
#define EVDEV_ABS_HAT3Y 0x17u
// the vendor of Sony, whose pads give the left button as BTN_WEST and the top one as BTN_NORTH
#define EVDEV_VENDOR_SONY 0x054cu

// 1 where the bit `code` of `bits` is on
static unsigned int evdev_bit(const unsigned char *bits, unsigned int code)
{
    return (bits[code / 8u] >> (code % 8u)) & 1u;
}

// each key from `first` up to `last` that the device has: it takes the next raw button
static void evdev_keys_laid(const GuiGamepadEvdevCfg *args, unsigned int first, unsigned int last,
                            unsigned int *buttons)
{
    for (unsigned int code = first; code < last; code += 1u)
    {
        const unsigned int has = (evdev_bit(args->key_bits, code) == 1u) && (*buttons < GUI_GAMEPAD_RAW_BUTTONS);
        // a raw button and 1 is at most 64, inside a byte
        args->evdev->keys[code] = (has == 1u) ? (unsigned char)(*buttons + 1u) : 0u;
        *buttons += has;
    }
}

// the raw control of the key `code` in the source `source`, kept as none where the device does not have it
static void evdev_button_mapped(const GuiGamepadEvdev *evdev, unsigned int code, GuiGamepadSource *source)
{
    if (evdev->keys[code] != 0u)
    {
        *source = (GuiGamepadSource){.kind = GUI_GAMEPAD_BUTTON, .index = (unsigned char)(evdev->keys[code] - 1u)};
    }
}

// the raw axis of the absolute `code` in the source `source`, kept as none where the device does not have it
static void evdev_axis_mapped(const GuiGamepadEvdev *evdev, unsigned int code, GuiGamepadSource *source)
{
    if (evdev->absolute_kinds[code] == GUI_GAMEPAD_AXIS)
    {
        *source = (GuiGamepadSource){.kind = GUI_GAMEPAD_AXIS, .index = evdev->absolute_places[code]};
    }
}

// The mapping of the codes of the device, as SDL maps a pad of evdev with no line. The left and the top buttons of Sony
// are BTN_WEST and BTN_NORTH, and of others BTN_NORTH and BTN_WEST. The d-pad is its keys, else hat 0. A trigger is its
// axis, else its key
static void evdev_mapping_made(const GuiGamepadEvdevCfg *args)
{
    const GuiGamepadEvdev *const evdev = args->evdev;
    GuiGamepadMapping *const mapping = args->mapping_out;
    GuiGamepadSource *const buttons = mapping->buttons;
    const unsigned int sony = args->vendor == EVDEV_VENDOR_SONY;
    const unsigned int codes[GUI_GAMEPAD_BUTTONS] = {EVDEV_BTN_SOUTH,
                                                     EVDEV_BTN_EAST,
                                                     sony ? EVDEV_BTN_WEST : EVDEV_BTN_NORTH,
                                                     sony ? EVDEV_BTN_NORTH : EVDEV_BTN_WEST,
                                                     EVDEV_BTN_TL,
                                                     EVDEV_BTN_TR,
                                                     EVDEV_BTN_TL2,
                                                     EVDEV_BTN_TR2,
                                                     EVDEV_BTN_SELECT,
                                                     EVDEV_BTN_START,
                                                     EVDEV_BTN_THUMBL,
                                                     EVDEV_BTN_THUMBR,
                                                     EVDEV_BTN_DPAD_UP,
                                                     EVDEV_BTN_DPAD_DOWN,
                                                     EVDEV_BTN_DPAD_LEFT,
                                                     EVDEV_BTN_DPAD_RIGHT,
                                                     EVDEV_BTN_MODE};
    for (unsigned int button = 0u; button < GUI_GAMEPAD_BUTTONS; button += 1u)
    {
        evdev_button_mapped(evdev, codes[button], &buttons[button]);
    }
    const unsigned char hat_bits[4] = {GUI_GAMEPAD_HAT_UP, GUI_GAMEPAD_HAT_DOWN, GUI_GAMEPAD_HAT_LEFT,
                                       GUI_GAMEPAD_HAT_RIGHT};
    for (unsigned int side = 0u; side < 4u; side += 1u)
    {
        const unsigned int has_hat = (evdev->absolute_kinds[EVDEV_ABS_HAT0X] == GUI_GAMEPAD_HAT) &&
                                     (buttons[GUI_GAMEPAD_UP + side].kind == GUI_GAMEPAD_NONE);
        buttons[GUI_GAMEPAD_UP + side] =
            (has_hat == 1u) ? (GuiGamepadSource){.kind = GUI_GAMEPAD_HAT, .index = 0u, .part = hat_bits[side]}
                            : buttons[GUI_GAMEPAD_UP + side];
    }
    evdev_axis_mapped(evdev, EVDEV_ABS_X, &mapping->axes[GUI_GAMEPAD_LEFT_X][0]);
    evdev_axis_mapped(evdev, EVDEV_ABS_Y, &mapping->axes[GUI_GAMEPAD_LEFT_Y][0]);
    // A pad with RX and RY has its right stick there, and its triggers on Z and RZ. A pad with no RX has its stick on Z
    const unsigned int right = (evdev->absolute_kinds[EVDEV_ABS_RX] == GUI_GAMEPAD_AXIS) &&
                               (evdev->absolute_kinds[EVDEV_ABS_RY] == GUI_GAMEPAD_AXIS);
    evdev_axis_mapped(evdev, (right == 1u) ? EVDEV_ABS_RX : EVDEV_ABS_Z, &mapping->axes[GUI_GAMEPAD_RIGHT_X][0]);
    evdev_axis_mapped(evdev, (right == 1u) ? EVDEV_ABS_RY : EVDEV_ABS_RZ, &mapping->axes[GUI_GAMEPAD_RIGHT_Y][0]);
    if (right == 1u)
    {
        evdev_axis_mapped(evdev, EVDEV_ABS_Z, &buttons[GUI_GAMEPAD_LEFT_TRIGGER]);
        evdev_axis_mapped(evdev, EVDEV_ABS_RZ, &buttons[GUI_GAMEPAD_RIGHT_TRIGGER]);
    }
}

unsigned int gui_gamepad_evdev_laid(const GuiGamepadEvdevCfg *args)
{
    GuiGamepadEvdev *const evdev = args->evdev;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = evdev, .val = 0, .bytes = sizeof(*evdev));
    unsigned int buttons = 0u;
    evdev_keys_laid(args, EVDEV_BTN_JOYSTICK, GUI_GAMEPAD_EVDEV_KEYS, &buttons);
    evdev_keys_laid(args, 0u, EVDEV_BTN_JOYSTICK, &buttons);
    unsigned int axes = 0u;
    unsigned int hats = 0u;
    for (unsigned int code = 0u; code < GUI_GAMEPAD_EVDEV_ABSOLUTES; code += 1u)
    {
        evdev->least[code] = args->least[code];
        evdev->most[code] = args->most[code];
        const unsigned int hat = (code >= EVDEV_ABS_HAT0X) && (code <= EVDEV_ABS_HAT3Y);
        // a hat is a pair of codes, across then down, and either one of them makes the hat
        const unsigned int pair =
            hat && ((code % 2u) == 0u) &&
            ((evdev_bit(args->absolute_bits, code) | evdev_bit(args->absolute_bits, code + 1u)) == 1u);
        const unsigned int axis = !hat && (evdev_bit(args->absolute_bits, code) == 1u) && (axes < GUI_GAMEPAD_RAW_AXES);
        if (pair == 1u)
        {
            // the hats are at most four, inside a byte
            evdev->absolute_kinds[code] = GUI_GAMEPAD_HAT;
            evdev->absolute_kinds[code + 1u] = GUI_GAMEPAD_HAT;
            evdev->absolute_places[code] = (unsigned char)hats;
            evdev->absolute_places[code + 1u] = (unsigned char)hats;
            hats += 1u;
        }
        else if (axis == 1u)
        {
            // the axes are at most sixteen, inside a byte
            evdev->absolute_kinds[code] = GUI_GAMEPAD_AXIS;
            evdev->absolute_places[code] = (unsigned char)axes;
            axes += 1u;
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->mapping_out, .val = 0, .bytes = sizeof(*args->mapping_out));
    const unsigned int pad = evdev->keys[EVDEV_BTN_SOUTH] != 0u;
    if (pad == 1u)
    {
        evdev_mapping_made(args);
    }
    return pad;
}

// The absolute `code` at `value` put in `raw`: an axis scaled from its least and its most, or a side of a hat. A hat
// takes the left or the right from its first code, and the up or the down from its second
static void evdev_absolute_put(const GuiGamepadEvdev *evdev, unsigned int code, int value, GuiGamepadRaw *raw)
{
    const unsigned int place = evdev->absolute_places[code];
    if (evdev->absolute_kinds[code] == GUI_GAMEPAD_AXIS)
    {
        const long long range = (long long)evdev->most[code] - (long long)evdev->least[code];
        const long long scaled =
            (range <= 0LL) ? 0LL : (((((long long)value - evdev->least[code]) * 65535LL) / range) - 32768LL);
        // the scale lies between -32768 and 32767 once clamped, inside an int
        raw->axes[place] = (int)((scaled < -32768LL) ? -32768LL : ((scaled > 32767LL) ? 32767LL : scaled));
        return;
    }
    if (evdev->absolute_kinds[code] == GUI_GAMEPAD_HAT)
    {
        const unsigned int across = (code % 2u) == 0u;
        const unsigned int low = across ? GUI_GAMEPAD_HAT_LEFT : GUI_GAMEPAD_HAT_UP;
        const unsigned int high = across ? GUI_GAMEPAD_HAT_RIGHT : GUI_GAMEPAD_HAT_DOWN;
        const unsigned int side = (value < 0) ? low : ((value > 0) ? high : 0u);
        raw->hats[place] = (raw->hats[place] & ~(low | high)) | side;
    }
}

unsigned int gui_gamepad_evdev_read(const GuiGamepadEvdevCfg *args)
{
    const GuiGamepadEvdev *const evdev = args->evdev_read;
    GuiGamepadRaw *const raw = args->raw;
    const unsigned int time_bytes = (unsigned int)(2u * sizeof(void *));
    unsigned int answer = GUI_GAMEPAD_EVDEV_NOTHING;
    for (unsigned int at = 0u; (at + GUI_GAMEPAD_EVDEV_EVENT_BYTES) <= args->size; at += GUI_GAMEPAD_EVDEV_EVENT_BYTES)
    {
        unsigned short type = 0u;
        unsigned short code = 0u;
        int value = 0;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &type, .src = args->bytes + at + time_bytes, .bytes = 2u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &code, .src = args->bytes + at + time_bytes + 2u, .bytes = 2u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &value, .src = args->bytes + at + time_bytes + 4u, .bytes = 4u);
        if ((type == EVDEV_KEY) && (code < GUI_GAMEPAD_EVDEV_KEYS) && (evdev->keys[code] != 0u))
        {
            const embed_u64 bit = 1ULL << (evdev->keys[code] - 1u);
            raw->buttons = (value != 0) ? (raw->buttons | bit) : (raw->buttons & ~bit);
        }
        else if ((type == EVDEV_ABSOLUTE) && (code < GUI_GAMEPAD_EVDEV_ABSOLUTES))
        {
            evdev_absolute_put(evdev, code, value, raw);
        }
        else if ((type == EVDEV_SYN) && (code == EVDEV_SYN_DROPPED))
        {
            answer = GUI_GAMEPAD_EVDEV_DROPPED;
        }
        else if ((type == EVDEV_SYN) && (code == EVDEV_SYN_REPORT) && (answer == GUI_GAMEPAD_EVDEV_NOTHING))
        {
            answer = GUI_GAMEPAD_EVDEV_REPORT;
        }
    }
    return answer;
}
