// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pointer_words.h: the words of a command that drives a pointer (pointer_words.c). A command has a verb with its words,
// or a place. `--as` and a name first give the hand that it drives (window_hands.h). The caller finds the control that
// a `to` names, and it takes the inputs
#ifndef POINTER_WORDS_H
#define POINTER_WORDS_H
#include "../base/bounds/bounds.h"
#include "window_calls.h"

// What the pointer does. MOVE goes to a place, and TO goes to a control by its name. PRESS, RELEASE and CLICK act where
// the pointer is. DRAG holds the left button from there through each place. WHEEL turns the wheel, and OFF gives the
// pointer back or takes the hand away
#define POINTER_DRIVE_MOVE 0u
#define POINTER_DRIVE_TO 1u
#define POINTER_DRIVE_PRESS 2u
#define POINTER_DRIVE_RELEASE 3u
#define POINTER_DRIVE_CLICK 4u
#define POINTER_DRIVE_DRAG 5u
#define POINTER_DRIVE_WHEEL 6u
#define POINTER_DRIVE_OFF 7u

// What the words of the `pointer` command ask. `hand` is the name of the hand, or EMBED_NULL for the pointer of the
// window. A MOVE has one place and a DRAG has `places` of them. A TO has the type and the name of its control, and a
// speed in pixels a second. `rows` is the notches of the wheel, less than 0 toward the top. The texts stay until the
// command returns
typedef struct
{
    unsigned int verb;
    const char *hand;
    const char *type;
    char name[PATH_MAX_LEN];
    unsigned int speed;
    unsigned int button;
    int rows;
    unsigned int places;
    int x[WINDOW_DRIVEN];
    int y[WINDOW_DRIVEN];
} PointerDrive;

// what the words go into, then the words and their count
typedef struct
{
    PointerDrive *drive;
    const char *const *words;
    unsigned int count;
} PointerWordsCfg;

// The words read. 1, or 0 where they say no such thing. `drive` points at the hand and the type in the words, and the
// caller keeps the words while it uses `drive`
int pointer_words_read(const PointerWordsCfg *args);
// The whole number that `word` writes into `number_out`. 1, or 0 where the word is no number or an int cannot hold it
int pointer_words_number(const char *word, int *number_out);

#endif
