// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// console.c: the rows of the Console of r2d (console.h). The rows are a static table at a bound with a count, as the
// tables of the sections of the inspector are (ui/r2d/game/game_editor.c). The table is a ring, and thus no row moves
#include "console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The rows, the place of the oldest and their count. Then the place of the row that came last, from the oldest
typedef struct
{
    R2dConsoleRow rows[R2D_CONSOLE_ROWS];
    unsigned int first;
    unsigned int count;
    unsigned int last;
} Console;

static Console s_console;

// the end of a text that has no room for all of its bytes
static const char s_cut[] = "...";

// the row at the place `at` from the oldest
static R2dConsoleRow *console_at(unsigned int at)
{
    return &s_console.rows[(s_console.first + at) % R2D_CONSOLE_ROWS];
}

// The `length` bytes at `text` as the text of `row`. A text with no room for all of its bytes ends with s_cut
static void console_written(R2dConsoleRow *row, const char *text, embed_word length)
{
    const embed_word end = EMBED_SIZEOF(s_cut) - 1u;
    const int cut = length >= R2D_CONSOLE_BYTES;
    const embed_word bytes = cut ? (R2D_CONSOLE_BYTES - 1u - end) : length;
    VerbaLinea line = mmgr_line_over(row->text, R2D_CONSOLE_BYTES);
    mmgr_line_put_n(&line, text, bytes);
    mmgr_line_put(&line, cut ? s_cut : "");
    // the bytes of a row are below R2D_CONSOLE_BYTES
    row->length = (unsigned int)mmgr_line_finish(&line);
    row->times = 1u;
}

void r2d_console_put(const R2dConsoleCfg *args)
{
    // the text of a row is its first line, as the list of the Unity editor shows it
    const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = args->text,
                                         .cap = (embed_word)args->length, .other = "\r\n", .other_cap = 2u);
    if (length == 0u)
    {
        return;
    }
    R2dConsoleRow wanted;
    console_written(&wanted, args->text, length);
    wanted.type = args->type;
    for (unsigned int at = 0u; at < s_console.count; at += 1u)
    {
        R2dConsoleRow *const row = console_at(at);
        if ((row->type == wanted.type) && (row->length == wanted.length) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = row->text, .other = wanted.text, .bytes = wanted.length) == 0))
        {
            row->times += 1u;
            s_console.last = at;
            return;
        }
    }
    const int full = s_console.count == R2D_CONSOLE_ROWS;
    s_console.first = full ? ((s_console.first + 1u) % R2D_CONSOLE_ROWS) : s_console.first;
    s_console.count += full ? 0u : 1u;
    s_console.last = s_console.count - 1u;
    *console_at(s_console.last) = wanted;
}

void r2d_console_cleared(const R2dConsoleCfg *args)
{
    (void)args;
    s_console.first = 0u;
    s_console.count = 0u;
    s_console.last = 0u;
}

unsigned int r2d_console_rows(const R2dConsoleCfg *args)
{
    (void)args;
    return s_console.count;
}

int r2d_console_row(const R2dConsoleCfg *args)
{
    if (args->at >= s_console.count)
    {
        return 0;
    }
    *args->row_out = console_at(args->at);
    return 1;
}

unsigned int r2d_console_last(const R2dConsoleCfg *args)
{
    (void)args;
    return (s_console.count != 0u) ? s_console.last : R2D_CONSOLE_ROWS;
}
