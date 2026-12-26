// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gui_hands.h: the pointers that commands drive. They are the hands, the glides, and the queue of the inputs that they
// make. All of it is static state of gui_hands.c, one for each program. The pointer 0 is the window's own, and a hand
// counts from 1. The caller finds the controls and the shapes, and takes the inputs of the queue (gui_hands.c)
#ifndef GUI_HANDS_H
#define GUI_HANDS_H
#include "../../../includes/window/input_event.h"
#include "../../../includes/window/pointer.h"
#include "../../../includes/window/window_calls.h"
#include "../../cli/src/command_line/door_commands.h"
#include "embed_dispatch_layout.h"

typedef struct GuiHandsCfg GuiHandsCfg;

// A hand: its name, whether it is in use, and where its hot point is in the client's pixels. Then its shape, whether
// it is on the window, and its picture as baked
typedef struct
{
    char name[WINDOW_HAND_NAME];
    int used;
    int x;
    int y;
    unsigned int shape;
    int shown;
    Color picture[POINTER_PICTURE_MAX];
} GuiHand;

// A glide is a pointer's move to a control at a speed. The record holds whether one is under way, and the client's
// pixel it goes to. Then its speed in pixels a second, the moment of its last step, and where the pointer is now.
typedef struct
{
    int active;
    int to_x;
    int to_y;
    unsigned int speed;
    unsigned long long last_ms;
    float x;
    float y;
} GuiGlide;

// Whether the window's own pointer is on. A test moves it through the interface's pointer command, and the window does
// not read the system's leaves while it is on. Then the hands. Then the glide of each pointer, one step a frame, the
// window's own at 0. Last, the inputs that the pointers drive, in their order. The view's thread takes them as the
// system's
typedef struct
{
    int own;
    GuiHand hands[WINDOW_HANDS];
    GuiGlide glide[WINDOW_HANDS + 1u];
    Input driven[WINDOW_DRIVEN];
    unsigned int driven_count;
} GuiHands;

// The pointer, 0 for the window's own. The name of a hand, and whether a new name takes a hand. A place, a shape, and a
// switch. The command as the CLI read it, and the place that it goes to. Then a count of inputs
struct GuiHandsCfg
{
    unsigned int hand;
    const char *name;
    int make;
    int x;
    int y;
    unsigned int shape;
    int on;
    const CliDoorPointer *pointed;
    int to_x;
    int to_y;
    unsigned int count;
};

const GuiHands *gui_hands_state(void);
// no hand in use, no glide under way and no input on the queue
void gui_hands_begin(void);
// The hand named `name`, counted from 1, 0 where there is none. A hand in use under that name answers. Else the first
// hand not in use answers, taken for the name where `make` is 1 and the name fits
unsigned int gui_hands_named(const GuiHandsCfg *args);
// The hand `hand` put at x, y in the shape `shape` where `on`, or taken off the window. 1 where the hand is in use
int gui_hands_track(const GuiHandsCfg *args);
// The verb of the command `pointed` applied to the pointer `hand`. The window's own goes on or off, and a hand that
// goes off is free again
void gui_hands_verb(const GuiHandsCfg *args);
// The inputs of the command `pointed` put on the queue for the pointer `hand`. A pointer with no input on the queue
// starts from its own place, and the window's own from x, y. A command to a control goes to `to_x`, `to_y`, at once or
// as a glide. 0 where the queue cannot take each input
int gui_hands_drive(const GuiHandsCfg *args);
// Each glide under way stepped. The pointer moves toward its control by the distance that its speed covers since the
// last step. A move at the place it reaches goes on the queue. The glide ends when it arrives
void gui_hands_glide(void);
// a stage from now while a pointer glides, and 0 while none glides
unsigned long long gui_hands_due_ms(void);
// the queue cut to its first `count` inputs, as its taker took the rest
void gui_hands_cut(const GuiHandsCfg *args);
// the cell of the picture of the hand `hand`, for its bake
Color *gui_hands_picture(const GuiHandsCfg *args);

typedef struct
{
    const GuiHands *(*state)(void);
    void (*begin)(void);
    unsigned int (*named)(const GuiHandsCfg *args);
    int (*track)(const GuiHandsCfg *args);
    void (*verb)(const GuiHandsCfg *args);
    int (*drive)(const GuiHandsCfg *args);
    void (*glide)(void);
    unsigned long long (*due_ms)(void);
    void (*cut)(const GuiHandsCfg *args);
    Color *(*picture)(const GuiHandsCfg *args);
} GuiHandsNs;
EMBED_TABLE_LAYOUT(GuiHandsNs, state, begin, named, track, verb, drive, glide, due_ms, cut, picture);
EMBED_TABLE_STORAGE GuiHandsNs gui_hands EMBED_UNUSED = {
    .state = gui_hands_state,
    .begin = gui_hands_begin,
    .named = gui_hands_named,
    .track = gui_hands_track,
    .verb = gui_hands_verb,
    .drive = gui_hands_drive,
    .glide = gui_hands_glide,
    .due_ms = gui_hands_due_ms,
    .cut = gui_hands_cut,
    .picture = gui_hands_picture,
};

#endif
