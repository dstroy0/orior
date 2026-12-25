// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// console.h: the rows of the Console of r2d, on the thread of the window. Each refusal of r2d, of a game and of a
// skeleton is an error, and the text of About is a log. A text that is there already raises the count of its row, as
// Collapse of the Unity editor does. The view of the Console draws the rows (console.c)
#ifndef R2D_CONSOLE_H
#define R2D_CONSOLE_H
#include "../../includes/program/command_line/command_line_base.h"

// The rows that the Console holds, and the bytes of the text of a row with its 0. The oldest row goes where a new one
// has no room. A longer text ends with three dots
#define R2D_CONSOLE_ROWS 128u
#define R2D_CONSOLE_BYTES 512u

// the types of a row, as the Console of the Unity editor has them
#define R2D_CONSOLE_ERROR 0u
#define R2D_CONSOLE_LOG 1u

// a row: its text and the bytes of it, then the times that it came and its type
typedef struct
{
    char text[R2D_CONSOLE_BYTES];
    unsigned int length;
    unsigned int times;
    unsigned int type;
} R2dConsoleRow;

typedef struct R2dConsoleCfg R2dConsoleCfg;

// The first line of the `length` bytes at `text` put into the Console as a row of the type `type`. An empty line puts
// nothing
void r2d_console_put(const R2dConsoleCfg *args);
// each row taken out
void r2d_console_cleared(const R2dConsoleCfg *args);
// the count of the rows
unsigned int r2d_console_rows(const R2dConsoleCfg *args);
// The row `at` into `row_out`, the oldest first. 1, or 0 past the last
int r2d_console_row(const R2dConsoleCfg *args);
// The place of the row that came last, R2D_CONSOLE_ROWS where there is none
unsigned int r2d_console_last(const R2dConsoleCfg *args);

struct R2dConsoleCfg
{
    const char *text;
    unsigned long long length;
    unsigned int at;
    const R2dConsoleRow **row_out;
    unsigned int type;
};

typedef struct
{
    void (*put)(const R2dConsoleCfg *args);
    void (*cleared)(const R2dConsoleCfg *args);
    unsigned int (*rows)(const R2dConsoleCfg *args);
    int (*row)(const R2dConsoleCfg *args);
    unsigned int (*last)(const R2dConsoleCfg *args);
} R2dConsoleNs;
EMBED_TABLE_LAYOUT(R2dConsoleNs, put, cleared, rows, row, last);
EMBED_TABLE_STORAGE R2dConsoleNs r2d_console EMBED_UNUSED = {
    .put = r2d_console_put,
    .cleared = r2d_console_cleared,
    .rows = r2d_console_rows,
    .row = r2d_console_row,
    .last = r2d_console_last,
};

#endif
