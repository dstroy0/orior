// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gamepad_devices_test.c: the check of the pads of a system. A pad joins with the mapping of its device, its raw state
// goes on as inputs, and it leaves. The controls of a DualShock 4, as its HID gives them, take the order of SDL. An
// Xbox 360 pad of evdev has the bits and the ranges that xpad of Linux gives it. It takes the mapping of its line in
// the gamecontrollerdb, and its events put its raw state
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/window/gamepad.h"
#include "../cli/cli_check.h"

// the line of the gamecontrollerdb for the Xbox 360 pad of xpad
static const char s_xbox[] = "030000005e0400008e02000014010000,Xbox 360 Controller,a:b0,b:b1,back:b6,dpdown:h0.4,"
                             "dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b8,leftshoulder:b4,leftstick:b9,lefttrigger:a2,"
                             "leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b10,righttrigger:a5,rightx:a3,righty:a4,"
                             "start:b7,x:b2,y:b3,platform:Linux,";

// the inputs that the pads gave, at most sixteen
static GuiInput s_inputs[16];
static unsigned int s_inputs_count;
static GuiGamepads s_pads;

static void devices_input_taken(void *context, const GuiInput *input)
{
    (void)context;
    if (s_inputs_count < 16u)
    {
        s_inputs[s_inputs_count] = *input;
        s_inputs_count += 1u;
    }
}

// the bit `code` of `bits` put on
static void devices_bit_on(unsigned char *bits, unsigned int code)
{
    bits[code / 8u] = (unsigned char)(bits[code / 8u] | (1u << (code % 8u)));
}

// one event of evdev at `bytes`, as Linux writes it: the time, then the type, the code and the value
static void devices_event_put(unsigned char *bytes, unsigned short type, unsigned short code, int value)
{
    const unsigned int time_bytes = (unsigned int)(2u * sizeof(void *));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bytes, .val = 0, .bytes = time_bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + time_bytes, .src = &type, .bytes = 2u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + time_bytes + 2u, .src = &code, .bytes = 2u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + time_bytes + 4u, .src = &value, .bytes = 4u);
}

// 1 where two sources name the same raw control
static unsigned int devices_same(const GuiGamepadSource *one, const GuiGamepadSource *other)
{
    return (one->kind == other->kind) && (one->index == other->index) && (one->part == other->part) &&
           (one->inverted == other->inverted);
}

static void devices_pads_checked(void)
{
    cli_check(EMBED_CALL(gui_gamepads.begun, GuiGamepadsCfg, .pads = &s_pads, .platform = "Windows",
                         .each = devices_input_taken, .owner = g_cli_view_owner) == GUI_GAMEPAD_READ,
              "the pads of Windows begin");
    cli_check(s_pads.built_in_count == 5u, "the system's own lines of Windows read, one for each device");
    s_inputs_count = 0u;
    const unsigned int pad =
        EMBED_CALL(gui_gamepads.joined, GuiGamepadsCfg, .pads = &s_pads, .handle = 77u, .vendor = 0x054cu,
                   .product = 0x05c4u, .version = 0x0100u, .name = "Wireless Controller");
    cli_check((pad == 0u) && (s_inputs_count == 1u) && (s_inputs[0].type == GUI_INPUT_PAD_JOINED) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_inputs[0].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                             .other = "Wireless Controller"),
              "a pad joins in the first place, with its name");
    cli_check(s_pads.slots[0].mapping.buttons[GUI_GAMEPAD_SOUTH].index == 1u,
              "a DualShock 4 takes the system's line for it, of version 0");
    const unsigned int other = EMBED_CALL(gui_gamepads.joined, GuiGamepadsCfg, .pads = &s_pads, .handle = 78u,
                                          .vendor = 0x1234u, .product = 0x0001u);
    cli_check((other == 1u) && (s_pads.slots[1].mapping.buttons[GUI_GAMEPAD_HOME].index == 10u),
              "a device that no line names takes the fallback");
    cli_check(EMBED_CALL(gui_gamepads.found, GuiGamepadsCfg, .pads = &s_pads, .handle = 78u) == 1u,
              "a find gives the pad of a handle");

    // The controls of a DualShock 4 in the order of its report. First X, Y, Z and Rz, the hat and fourteen buttons.
    // Then Rx and Ry, and a control of the vendor
    GuiGamepadElement elements[22];
    unsigned int count = 0u;
    const unsigned int sticks[4] = {0x30u, 0x31u, 0x32u, 0x35u};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        elements[count] = (GuiGamepadElement){.page = GUI_GAMEPAD_PAGE_DESKTOP, .usage = sticks[at], .most = 255};
        count += 1u;
    }
    elements[count] = (GuiGamepadElement){.page = GUI_GAMEPAD_PAGE_DESKTOP, .usage = GUI_GAMEPAD_USAGE_HAT, .most = 7};
    count += 1u;
    for (unsigned int usage = 1u; usage <= 14u; usage += 1u)
    {
        elements[count] = (GuiGamepadElement){.page = GUI_GAMEPAD_PAGE_BUTTON, .usage = usage, .most = 1};
        count += 1u;
    }
    elements[count] = (GuiGamepadElement){.page = GUI_GAMEPAD_PAGE_DESKTOP, .usage = 0x33u, .most = 255};
    elements[count + 1u] = (GuiGamepadElement){.page = GUI_GAMEPAD_PAGE_DESKTOP, .usage = 0x34u, .most = 255};
    elements[count + 2u] = (GuiGamepadElement){.page = 0xff00u, .usage = 0x20u, .most = 255};
    count += 3u;
    cli_check(EMBED_CALL(gui_gamepads.laid, GuiGamepadsCfg, .elements = elements, .count = count) == 21u,
              "each control of a kind takes a raw control");
    cli_check((elements[0].kind == GUI_GAMEPAD_BUTTON) && (elements[0].usage == 1u) &&
                  (elements[14].kind == GUI_GAMEPAD_AXIS) && (elements[14].usage == 0x30u) &&
                  (elements[17].usage == 0x33u) && (elements[17].index == 3u) && (elements[19].usage == 0x35u) &&
                  (elements[19].index == 5u),
              "the buttons go first, then the axes by usage, as SDL orders them");
    cli_check((elements[20].kind == GUI_GAMEPAD_HAT) && (elements[21].kind == GUI_GAMEPAD_NONE),
              "the hat goes after the axes, and a control of the vendor has no kind");
    const GuiGamepadElement *const cross =
        EMBED_CALL(gui_gamepads.element_found, GuiGamepadsCfg, .elements_read = elements, .count = count,
                   .page = GUI_GAMEPAD_PAGE_BUTTON, .usage = 2u);
    const GuiGamepadElement *const rx =
        EMBED_CALL(gui_gamepads.element_found, GuiGamepadsCfg, .elements_read = elements, .count = count,
                   .page = GUI_GAMEPAD_PAGE_DESKTOP, .usage = 0x33u);
    const GuiGamepadElement *const hat = &elements[20];
    cli_check((cross != NULL) && (cross->index == 1u) && (rx != NULL) && (rx->index == 3u),
              "a find gives the control of a page and a usage");

    GuiGamepadRaw *const raw = &s_pads.slots[0].raw;
    EMBED_CALL(gui_gamepads.element_put, GuiGamepadsCfg, .element = cross, .raw = raw, .value = 1);
    EMBED_CALL(gui_gamepads.element_put, GuiGamepadsCfg, .element = rx, .raw = raw, .value = 255);
    EMBED_CALL(gui_gamepads.element_put, GuiGamepadsCfg, .element = hat, .raw = raw, .value = 6);
    cli_check((raw->buttons == 2ULL) && (raw->axes[3] == 32767) && (raw->hats[0] == GUI_GAMEPAD_HAT_LEFT),
              "a report puts a button, an axis and a hat in the raw state");
    s_inputs_count = 0u;
    EMBED_CALL(gui_gamepads.raw_given, GuiGamepadsCfg, .pads = &s_pads, .pad = 0u);
    unsigned int south = 0u;
    unsigned int trigger = 0u;
    unsigned int left = 0u;
    for (unsigned int at = 0u; at < s_inputs_count; at += 1u)
    {
        const GuiInput *const input = &s_inputs[at];
        const unsigned int button = input->type == GUI_INPUT_PAD_BUTTON;
        south |= button && (input->control == GUI_GAMEPAD_SOUTH) && (input->value == GUI_GAMEPAD_FULL);
        trigger |= button && (input->control == GUI_GAMEPAD_LEFT_TRIGGER) && (input->value == GUI_GAMEPAD_FULL);
        left |= button && (input->control == GUI_GAMEPAD_LEFT) && (input->value == GUI_GAMEPAD_FULL);
    }
    cli_check((south == 1u) && (trigger == 1u) && (left == 1u),
              "the cross, the left trigger and the left of the d-pad go on as the pad's inputs");

    GuiGamepadElement sign = {.kind = GUI_GAMEPAD_AXIS, .least = -127, .most = 127, .bits = 8u};
    EMBED_CALL(gui_gamepads.element_put, GuiGamepadsCfg, .element = &sign, .raw = raw, .value = 0x81);
    cli_check(raw->axes[0] == -32768, "a value of 8 bits whose least is below 0 takes its sign");

    s_inputs_count = 0u;
    EMBED_CALL(gui_gamepads.left, GuiGamepadsCfg, .pads = &s_pads, .handle = 77u);
    cli_check((s_inputs_count == 1u) && (s_inputs[0].type == GUI_INPUT_PAD_LEFT) && (s_inputs[0].pad == 0u) &&
                  (s_pads.slots[0].joined == 0u),
              "a pad that leaves goes on as an input, and its place is free");
}

static void devices_evdev_checked(void)
{
    // the bits and the ranges of xpad's Xbox 360 pad
    unsigned char keys[GUI_GAMEPAD_EVDEV_KEY_BYTES] = {0};
    unsigned char absolutes[GUI_GAMEPAD_EVDEV_ABSOLUTE_BYTES] = {0};
    const unsigned int codes[11] = {0x130u, 0x131u, 0x133u, 0x134u, 0x136u, 0x137u,
                                    0x13au, 0x13bu, 0x13cu, 0x13du, 0x13eu};
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        devices_bit_on(keys, codes[at]);
    }
    int least[GUI_GAMEPAD_EVDEV_ABSOLUTES] = {0};
    int most[GUI_GAMEPAD_EVDEV_ABSOLUTES] = {0};
    const unsigned int axes[8] = {0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x10u, 0x11u};
    const int leasts[8] = {-32768, -32768, 0, -32768, -32768, 0, -1, -1};
    const int mosts[8] = {32767, 32767, 255, 32767, 32767, 255, 1, 1};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        devices_bit_on(absolutes, axes[at]);
        least[axes[at]] = leasts[at];
        most[axes[at]] = mosts[at];
    }
    static GuiGamepadEvdev evdev;
    GuiGamepadMapping made;
    cli_check(EMBED_CALL(gui_gamepad_evdev.laid, GuiGamepadEvdevCfg, .evdev = &evdev, .key_bits = keys,
                         .absolute_bits = absolutes, .least = least, .most = most, .vendor = 0x045eu,
                         .mapping_out = &made) == 1u,
              "a device of evdev with BTN_SOUTH is a pad");
    GuiGamepadMapping line;
    (void)EMBED_CALL(gui_gamepad.mapping_read, GuiGamepadCfg, .text = s_xbox,
                     .length = (unsigned int)(sizeof(s_xbox) - 1u), .platform = "Linux", .mapping_out = &line);
    unsigned int same = 1u;
    for (unsigned int button = 0u; button < GUI_GAMEPAD_BUTTONS; button += 1u)
    {
        same &= devices_same(&made.buttons[button], &line.buttons[button]);
    }
    for (unsigned int axis = 0u; axis < GUI_GAMEPAD_AXES; axis += 1u)
    {
        same &= devices_same(&made.axes[axis][0], &line.axes[axis][0]);
    }
    cli_check(same == 1u, "the order of SDL and the mapping of the codes give the line of the gamecontrollerdb");

    unsigned char events[7u * GUI_GAMEPAD_EVDEV_EVENT_BYTES] = {0};
    devices_event_put(events, 0x01u, 0x131u, 1);
    devices_event_put(events + GUI_GAMEPAD_EVDEV_EVENT_BYTES, 0x03u, 0x02u, 255);
    devices_event_put(events + (2u * GUI_GAMEPAD_EVDEV_EVENT_BYTES), 0x03u, 0x10u, 1);
    devices_event_put(events + (3u * GUI_GAMEPAD_EVDEV_EVENT_BYTES), 0x03u, 0x11u, -1);
    devices_event_put(events + (4u * GUI_GAMEPAD_EVDEV_EVENT_BYTES), 0x03u, 0x00u, -32768);
    devices_event_put(events + (5u * GUI_GAMEPAD_EVDEV_EVENT_BYTES), 0x00u, 0x00u, 0);
    GuiGamepadRaw raw = {0};
    cli_check(EMBED_CALL(gui_gamepad_evdev.read, GuiGamepadEvdevCfg, .evdev_read = &evdev, .bytes = events,
                         .size = (6u * GUI_GAMEPAD_EVDEV_EVENT_BYTES) + 3u, .raw = &raw) == GUI_GAMEPAD_EVDEV_REPORT,
              "a read of events to their report ends the report, and a part of an event goes by");
    cli_check((raw.buttons == 2ULL) && (raw.axes[2] == 32767) && (raw.axes[0] == -32768) &&
                  (raw.hats[0] == (GUI_GAMEPAD_HAT_RIGHT | GUI_GAMEPAD_HAT_UP)),
              "the events put a button, a trigger, a stick and both sides of a hat");
    GuiGamepadState state;
    EMBED_CALL(gui_gamepad.mapped, GuiGamepadCfg, .mapping = &made, .raw = &raw, .state_out = &state);
    cli_check((state.buttons[GUI_GAMEPAD_EAST] == GUI_GAMEPAD_FULL) &&
                  (state.buttons[GUI_GAMEPAD_LEFT_TRIGGER] == GUI_GAMEPAD_FULL) &&
                  (state.buttons[GUI_GAMEPAD_RIGHT] == GUI_GAMEPAD_FULL) &&
                  (state.buttons[GUI_GAMEPAD_UP] == GUI_GAMEPAD_FULL) &&
                  (state.axes[GUI_GAMEPAD_LEFT_X] == -GUI_GAMEPAD_FULL),
              "the raw state of the pad goes to the standard pad");
    devices_event_put(events, 0x00u, 0x03u, 0);
    cli_check(EMBED_CALL(gui_gamepad_evdev.read, GuiGamepadEvdevCfg, .evdev_read = &evdev, .bytes = events,
                         .size = GUI_GAMEPAD_EVDEV_EVENT_BYTES, .raw = &raw) == GUI_GAMEPAD_EVDEV_DROPPED,
              "an event that says events were lost asks for a read again");

    // a pad of Sony gives its left button as BTN_WEST, and the standard west takes it
    cli_check(EMBED_CALL(gui_gamepad_evdev.laid, GuiGamepadEvdevCfg, .evdev = &evdev, .key_bits = keys,
                         .absolute_bits = absolutes, .least = least, .most = most, .vendor = 0x054cu,
                         .mapping_out = &made) == 1u,
              "a pad of Sony lays out");
    cli_check((made.buttons[GUI_GAMEPAD_WEST].index == 3u) && (made.buttons[GUI_GAMEPAD_NORTH].index == 2u),
              "the west of Sony is BTN_WEST and its north is BTN_NORTH");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    devices_pads_checked();
    devices_evdev_checked();
    return cli_on_check();
}
