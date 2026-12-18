// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// input_event.h: one input: its type, the pointer's place, the button, the modifier keys, the wheel's rows, and a key's
// name or the typed text. The system fills it in. Each window has one table that tells which of its functions answers
// which type (input_event.c)
#ifndef INPUT_EVENT_H
#define INPUT_EVENT_H
#include "embed_dispatch_layout.h"
typedef struct InputEventCfg InputEventCfg;

// the types of input: the pointer moved, a button pressed, a button let go, and the pointer gone off the window. Also
// the wheel turned, a key pressed, text typed, and the system's gesture for a menu at the pointer. That gesture is the
// right button let go on Windows and pressed on X11, as a browser on each opens one. Then the keys gone to another
// window and come back, and the mouse's own motion while the window reads raw input. Then a key pressed and a key let
// go, by the bare name of the key, for a game.
//
// Then a button and an axis of a pad, a pad joined and a pad gone (gamepad.h). Last, the modifier keys down, as bits
#define INPUT_MOVED 0u
#define INPUT_DOWN 1u
#define INPUT_UP 2u
#define INPUT_LEFT 3u
#define INPUT_WHEEL 4u
#define INPUT_KEY 5u
#define INPUT_TEXT 6u
#define INPUT_MENU 7u
#define INPUT_BLUR 8u
#define INPUT_FOCUS 9u
#define INPUT_RELATIVE 10u
#define INPUT_KEY_PRESSED 11u
#define INPUT_KEY_RELEASED 12u
#define INPUT_PAD_BUTTON 13u
#define INPUT_PAD_AXIS 14u
#define INPUT_PAD_JOINED 15u
#define INPUT_PAD_LEFT 16u
#define INPUT_TYPES 17u
#define MOD_SHIFT 1u
#define MOD_CONTROL 2u
#define MOD_ALT 4u
// the buttons a press names: the left, the middle and the right
#define BUTTON_LEFT 0u
#define BUTTON_MIDDLE 1u
#define BUTTON_RIGHT 2u

// An input: the type, the pointer at x, y of the client, and the button, 0 for the left. Also the modifier keys down,
// and the wheel's rows, down where positive. Then the key's name as the editor names a key, `Mod+Shift+Left`, with Mod
// the control key, and Alt and Shift before the key's own name. Also `size` bytes of text typed as UTF-8.
//
// Last, the wheel's turn as the system gave it, in WHEEL_UNITS a notch, down and to the right where positive. A
// touchpad and a free wheel turn by parts of a notch, and `rows` counts only the whole notches that the parts come
// to. A relative input's x and y are the mouse's own counts, with no speed curve of the system's, right and down where
// positive.
//
// A key pressed or let go has the bare name of the key in `name`, with no modifier before it, `Left` or `A`. A modifier
// key is a key here, `Shift`, `Control` or `Alt`. A key, and a key pressed, have `repeat` 1 where the system sends the
// press again while the reader holds the key down, else 0.
//
// An input of a pad has the pad in `pad`, from 0, and its button or its axis in `control`, in the order of the standard
// pad. `value` holds a button from 0 to GAMEPAD_FULL, or an axis from -GAMEPAD_FULL to GAMEPAD_FULL. A pad
// joined has the name of its device in `name`, which lasts while its handler runs
typedef struct
{
    unsigned int type;
    int x;
    int y;
    unsigned int button;
    unsigned int mods;
    int rows;
    const char *name;
    const char *text;
    unsigned long long size;
    int wheel_down;
    int wheel_across;
    // the pointer the input moves: 0 for the window's own, else one of the hands driven through the door, counted
    // from 1
    unsigned int hand;
    unsigned int repeat;
    unsigned int pad;
    unsigned int control;
    int value;
} Input;

// the wheel's units in one notch, as Win32 counts them; X11 turns a whole notch at a press of a wheel button
#define WHEEL_UNITS 120

// an input of each type as a compound literal at the call: any member not named is zero
#define MOVED_INPUT(x_, y_) (&(Input){.type = INPUT_MOVED, .x = (x_), .y = (y_)})
#define DOWN_INPUT(x_, y_, mods_) (&(Input){.type = INPUT_DOWN, .x = (x_), .y = (y_), .mods = (mods_)})
#define UP_INPUT(x_, y_) (&(Input){.type = INPUT_UP, .x = (x_), .y = (y_)})
#define LEFT_INPUT() (&(Input){.type = INPUT_LEFT})
#define WHEEL_INPUT(x_, y_, rows_, down_, across_)                                                                 \
    (&(Input){.type = INPUT_WHEEL,                                                                              \
                 .x = (x_),                                                                                            \
                 .y = (y_),                                                                                            \
                 .rows = (rows_),                                                                                      \
                 .wheel_down = (down_),                                                                                \
                 .wheel_across = (across_)})
#define KEY_INPUT(name_) (&(Input){.type = INPUT_KEY, .name = (name_)})
#define TEXT_INPUT(text_, size_) (&(Input){.type = INPUT_TEXT, .text = (text_), .size = (size_)})
#define KEY_PRESSED_INPUT(name_, mods_, repeat_)                                                                   \
    (&(Input){.type = INPUT_KEY_PRESSED, .name = (name_), .mods = (mods_), .repeat = (repeat_)})
#define KEY_RELEASED_INPUT(name_, mods_)                                                                           \
    (&(Input){.type = INPUT_KEY_RELEASED, .name = (name_), .mods = (mods_)})

// What answers an input: the window's own record and the input
struct WindowWindow;
typedef struct
{
    struct WindowWindow *window;
    const Input *input;
} InputHandlerCfg;

typedef void (*InputHandler)(const InputHandlerCfg *args);

// the function that answers each type, none where a type goes unanswered
typedef struct
{
    InputHandler by_type[INPUT_TYPES];
} InputHandlers;

// `input` handed to the function that `handlers` names for its type. A type that is unknown or unanswered goes nowhere
void input_event_handle(const InputEventCfg *args);
struct InputEventCfg
{
    const InputHandlers *handlers;
    struct WindowWindow *window;
    const Input *input;
};

typedef struct
{
    void (*handle)(const InputEventCfg *args);
} InputEventNs;
EMBED_TABLE_LAYOUT(InputEventNs, handle);
EMBED_TABLE_STORAGE InputEventNs input_event EMBED_UNUSED = {
    .handle = input_event_handle,
};

#endif
