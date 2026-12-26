// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// input_lines.h: inputs as lines of a text, `key <name>` or `text <bytes>` (input_lines.c). The bytes of a line have a
// backslash before each backslash, and `\n` for each line break. A macro is a text of such lines
#ifndef INPUT_LINES_H
#define INPUT_LINES_H
#include "verba_scribo/verba_linea.h"

// a line of neither type, a key by its name, and typed text
#define INPUT_LINE_NONE 0u
#define INPUT_LINE_KEY 1u
#define INPUT_LINE_TEXT 2u

// an input read: its type, and the bytes of its name or its text
typedef struct
{
    unsigned int type;
    unsigned long long length;
} InputLine;

// For a read, `size` bytes of `text` that start at a line, the room of `capacity` bytes for the input and what tells of
// it. For a write, the line writer, the type, and the `size` bytes of the name or the text
typedef struct
{
    const char *text;
    unsigned long long size;
    char *out;
    unsigned long long capacity;
    InputLine *line;
    VerbaLinea *put;
    unsigned int type;
} InputLineCfg;

// The first line of the text read, its name or its text into `out` with a zero after it. Returns the bytes to the next
// line. A line that does not fit in `out` is of neither type
unsigned long long input_line_read(const InputLineCfg *args);
// the input written as a line, with its line break
void input_line_put(const InputLineCfg *args);

#endif
