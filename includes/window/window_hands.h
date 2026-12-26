// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_hands.h: the pointers that commands drive. They are the hands, the glides, and the queue of the inputs that
// they make. All of it is static state of window_hands.c, one for each program. The pointer 0 is the window's own, and
// a hand counts from 1. The caller finds the controls and the shapes, and takes the inputs of the queue
// (window_hands.c)
#ifndef WINDOW_HANDS_H
#define WINDOW_HANDS_H
#include "embed_dispatch_layout.h"
#include "input_event.h"
#include "pointer.h"
#include "pointer_words.h"
#include "window_calls.h"

typedef struct WindowHandsCfg WindowHandsCfg;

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
} WindowHand;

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
} WindowGlide;

// Whether the window's own pointer is on. A test moves it through the interface's pointer command, and the window does
// not read the system's leaves while it is on. Then the hands. Then the glide of each pointer, one step a frame, the
// window's own at 0. Last, the inputs that the pointers drive, in their order. The view's thread takes them as the
// system's
typedef struct
{
    int own;
    WindowHand hands[WINDOW_HANDS];
    WindowGlide glide[WINDOW_HANDS + 1u];
    Input driven[WINDOW_DRIVEN];
    unsigned int driven_count;
} WindowHands;

// The pointer, 0 for the window's own. The name of a hand, and whether a new name takes a hand. A place, a shape, and a
// switch. The command as pointer_words.h reads it, and the place that it goes to. Then a count of inputs
struct WindowHandsCfg
{
    unsigned int hand;
    const char *name;
    int make;
    int x;
    int y;
    unsigned int shape;
    int on;
    const PointerDrive *pointed;
    int to_x;
    int to_y;
    unsigned int count;
};

const WindowHands *window_hands_state(void);
// no hand in use, no glide under way and no input on the queue
void window_hands_begin(void);
// The hand named `name`, counted from 1, 0 where there is none. A hand in use under that name answers. Else the first
// hand not in use answers, taken for the name where `make` is 1 and the name fits
unsigned int window_hands_named(const WindowHandsCfg *args);
// The hand `hand` put at x, y in the shape `shape` where `on`, or taken off the window. 1 where the hand is in use
int window_hands_track(const WindowHandsCfg *args);
// The verb of the command `pointed` applied to the pointer `hand`. The window's own goes on or off, and a hand that
// goes off is free again
void window_hands_verb(const WindowHandsCfg *args);
// The inputs of the command `pointed` put on the queue for the pointer `hand`. A pointer with no input on the queue
// starts from its own place, and the window's own from x, y. A command to a control goes to `to_x`, `to_y`, at once or
// as a glide. 0 where the queue cannot take each input
int window_hands_drive(const WindowHandsCfg *args);
// Each glide under way stepped. The pointer moves toward its control by the distance that its speed covers since the
// last step. A move at the place it reaches goes on the queue. The glide ends when it arrives
void window_hands_glide(void);
// a stage from now while a pointer glides, and 0 while none glides
unsigned long long window_hands_due_ms(void);
// the queue cut to its first `count` inputs, as its taker took the rest
void window_hands_cut(const WindowHandsCfg *args);
// the cell of the picture of the hand `hand`, for its bake
Color *window_hands_picture(const WindowHandsCfg *args);

typedef struct
{
    const WindowHands *(*state)(void);
    void (*begin)(void);
    unsigned int (*named)(const WindowHandsCfg *args);
    int (*track)(const WindowHandsCfg *args);
    void (*verb)(const WindowHandsCfg *args);
    int (*drive)(const WindowHandsCfg *args);
    void (*glide)(void);
    unsigned long long (*due_ms)(void);
    void (*cut)(const WindowHandsCfg *args);
    Color *(*picture)(const WindowHandsCfg *args);
} WindowHandsNs;
EMBED_TABLE_LAYOUT(WindowHandsNs, state, begin, named, track, verb, drive, glide, due_ms, cut, picture);
EMBED_TABLE_STORAGE WindowHandsNs window_hands EMBED_UNUSED = {
    .state = window_hands_state,
    .begin = window_hands_begin,
    .named = window_hands_named,
    .track = window_hands_track,
    .verb = window_hands_verb,
    .drive = window_hands_drive,
    .glide = window_hands_glide,
    .due_ms = window_hands_due_ms,
    .cut = window_hands_cut,
    .picture = window_hands_picture,
};

#endif
