// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// input_event.h: one input: its type, the pointer's place, the button, the modifier keys, the wheel's rows, and a key's
// name or the typed text. The system fills it in. Each window has one table that tells which of its functions answers
// which type (input_event.c)
#ifndef GUI_INPUT_EVENT_H
#define GUI_INPUT_EVENT_H
#include "embed_dispatch_layout.h"
typedef struct GuiInputEventCfg GuiInputEventCfg;

// the types of input: the pointer moved, a button pressed, a button let go, and the pointer gone off the window. Also
// the wheel turned, a key pressed, text typed, and the system's gesture for a menu at the pointer. That gesture is the
// right button let go on Windows and pressed on X11, as a browser on each opens one. Then the keys gone to another
// window and come back, and the mouse's own motion while the window reads raw input. Then a key pressed and a key let
// go, by the bare name of the key, for a game.
//
// Then a button and an axis of a pad, a pad joined and a pad gone (gamepad.h). Last, the modifier keys down, as bits
#define GUI_INPUT_MOVED 0u
#define GUI_INPUT_DOWN 1u
#define GUI_INPUT_UP 2u
#define GUI_INPUT_LEFT 3u
#define GUI_INPUT_WHEEL 4u
#define GUI_INPUT_KEY 5u
#define GUI_INPUT_TEXT 6u
#define GUI_INPUT_MENU 7u
#define GUI_INPUT_BLUR 8u
#define GUI_INPUT_FOCUS 9u
#define GUI_INPUT_RELATIVE 10u
#define GUI_INPUT_KEY_PRESSED 11u
#define GUI_INPUT_KEY_RELEASED 12u
#define GUI_INPUT_PAD_BUTTON 13u
#define GUI_INPUT_PAD_AXIS 14u
#define GUI_INPUT_PAD_JOINED 15u
#define GUI_INPUT_PAD_LEFT 16u
#define GUI_INPUT_TYPES 17u
#define GUI_MOD_SHIFT 1u
#define GUI_MOD_CONTROL 2u
#define GUI_MOD_ALT 4u
// the buttons a press names: the left, the middle and the right
#define GUI_BUTTON_LEFT 0u
#define GUI_BUTTON_MIDDLE 1u
#define GUI_BUTTON_RIGHT 2u

// An input: the type, the pointer at x, y of the client, and the button, 0 for the left. Also the modifier keys down,
// and the wheel's rows, down where positive. Then the key's name as the editor names a key, `Mod+Shift+Left`, with Mod
// the control key, and Alt and Shift before the key's own name. Also `size` bytes of text typed as UTF-8.
//
// Last, the wheel's turn as the system gave it, in GUI_WHEEL_UNITS a notch, down and to the right where positive. A
// touchpad and a free wheel turn by parts of a notch, and `rows` counts only the whole notches that the parts come
// to. A relative input's x and y are the mouse's own counts, with no speed curve of the system's, right and down where
// positive.
//
// A key pressed or let go has the bare name of the key in `name`, with no modifier before it, `Left` or `A`. A modifier
// key is a key here, `Shift`, `Control` or `Alt`. A key, and a key pressed, have `repeat` 1 where the system sends the
// press again while the reader holds the key down, else 0.
//
// An input of a pad has the pad in `pad`, from 0, and its button or its axis in `control`, in the order of the standard
// pad. `value` holds a button from 0 to GUI_GAMEPAD_FULL, or an axis from -GUI_GAMEPAD_FULL to GUI_GAMEPAD_FULL. A pad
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
} GuiInput;

// the wheel's units in one notch, as Win32 counts them; X11 turns a whole notch at a press of a wheel button
#define GUI_WHEEL_UNITS 120

// an input of each type as a compound literal at the call: any member not named is zero
#define GUI_MOVED_INPUT(x_, y_) (&(GuiInput){.type = GUI_INPUT_MOVED, .x = (x_), .y = (y_)})
#define GUI_DOWN_INPUT(x_, y_, mods_) (&(GuiInput){.type = GUI_INPUT_DOWN, .x = (x_), .y = (y_), .mods = (mods_)})
#define GUI_UP_INPUT(x_, y_) (&(GuiInput){.type = GUI_INPUT_UP, .x = (x_), .y = (y_)})
#define GUI_LEFT_INPUT() (&(GuiInput){.type = GUI_INPUT_LEFT})
#define GUI_WHEEL_INPUT(x_, y_, rows_, down_, across_)                                                                 \
    (&(GuiInput){.type = GUI_INPUT_WHEEL,                                                                              \
                 .x = (x_),                                                                                            \
                 .y = (y_),                                                                                            \
                 .rows = (rows_),                                                                                      \
                 .wheel_down = (down_),                                                                                \
                 .wheel_across = (across_)})
#define GUI_KEY_INPUT(name_) (&(GuiInput){.type = GUI_INPUT_KEY, .name = (name_)})
#define GUI_TEXT_INPUT(text_, size_) (&(GuiInput){.type = GUI_INPUT_TEXT, .text = (text_), .size = (size_)})
#define GUI_KEY_PRESSED_INPUT(name_, mods_, repeat_)                                                                   \
    (&(GuiInput){.type = GUI_INPUT_KEY_PRESSED, .name = (name_), .mods = (mods_), .repeat = (repeat_)})
#define GUI_KEY_RELEASED_INPUT(name_, mods_)                                                                           \
    (&(GuiInput){.type = GUI_INPUT_KEY_RELEASED, .name = (name_), .mods = (mods_)})

// What answers an input: the window's own record and the input
struct GuiWindow;
typedef struct
{
    struct GuiWindow *window;
    const GuiInput *input;
} GuiInputHandlerCfg;

typedef void (*GuiInputHandler)(const GuiInputHandlerCfg *args);

// the function that answers each type, none where a type goes unanswered
typedef struct
{
    GuiInputHandler by_type[GUI_INPUT_TYPES];
} GuiInputHandlers;

// `input` handed to the function that `handlers` names for its type. A type that is unknown or unanswered goes nowhere
void gui_input_event_handle(const GuiInputEventCfg *args);
struct GuiInputEventCfg
{
    const GuiInputHandlers *handlers;
    struct GuiWindow *window;
    const GuiInput *input;
};

typedef struct
{
    void (*handle)(const GuiInputEventCfg *args);
} GuiInputEventNs;
EMBED_TABLE_LAYOUT(GuiInputEventNs, handle);
EMBED_TABLE_STORAGE GuiInputEventNs gui_input_event EMBED_UNUSED = {
    .handle = gui_input_event_handle,
};

#endif
