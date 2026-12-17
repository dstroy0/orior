// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_line.c: a line of the grid laid by the steps of its characters (font_line.h). Two turns lay each span. First, a
// span inside a run against the line turns inside that run. Then, in a line that goes west, the span turns inside
// the whole line. Each turn is its own inverse, and a hit takes the two back in the other order.
//
// The runs go in the order of their cells. A binary search finds the run of a cell. The runs are a static array at a
// compile-time bound in the line
#include "font_line.h"
#include "font_program.h"

typedef struct
{
    const FontLine *line;
    unsigned int direction;
    int otherwise;
    unsigned long long cell;
} FontLineCtx;

// 1 where `direction` has a part west, 0 where it has a part east, and `otherwise` where it has neither
EMBED_INLINE int font_line_west_of(const FontLineCtx *args)
{
    const unsigned int direction = args->direction;
    if ((direction == FONT_DIRECTION_NE) || (direction == FONT_DIRECTION_E) || (direction == FONT_DIRECTION_SE))
    {
        return 0;
    }
    if ((direction == FONT_DIRECTION_SW) || (direction == FONT_DIRECTION_W) || (direction == FONT_DIRECTION_NW))
    {
        return 1;
    }
    return args->otherwise;
}

// the place of the run that holds the cell `cell`, FONT_LINE_RUNS where no run holds it
EMBED_INLINE unsigned int font_line_run_of(const FontLineCtx *args)
{
    const FontLine *const line = args->line;
    unsigned int low = 0u;
    unsigned int high = line->runs;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = line->first[middle] <= args->cell;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return ((low > 0u) && (line->end[low - 1u] > args->cell)) ? (low - 1u) : FONT_LINE_RUNS;
}

void font_line_begin(const FontLineCfg *args)
{
    FontLine *const line = args->line_out;
    line->west = EMBED_CALL(font_line_west_of, FontLineCtx, .direction = args->direction, .otherwise = 0);
    line->last_west = line->west;
    line->open = 0;
    line->total = 0ULL;
    line->runs = 0u;
}

int font_line_add(const FontLineCfg *args)
{
    FontLine *const line = args->line_out;
    const unsigned long long end = args->cell + args->cells;
    const int west =
        EMBED_CALL(font_line_west_of, FontLineCtx, .direction = args->direction, .otherwise = line->last_west);
    line->last_west = west;
    line->total = (end > line->total) ? end : line->total;
    if (west == line->west)
    {
        line->open = 0;
        return 1;
    }
    if (line->open && (line->end[line->runs - 1u] == args->cell))
    {
        line->end[line->runs - 1u] = end;
        return 1;
    }
    if (line->runs == FONT_LINE_RUNS)
    {
        line->open = 0;
        return 0;
    }
    line->first[line->runs] = args->cell;
    line->end[line->runs] = end;
    line->runs += 1u;
    line->open = 1;
    return 1;
}

long long font_line_span(const FontLineCfg *args)
{
    const FontLine *const line = args->line;
    const unsigned long long end = args->cell + args->cells;
    const unsigned int run = EMBED_CALL(font_line_run_of, FontLineCtx, .line = line, .cell = args->cell);
    // the cells of a line in view are far inside what a long long represents
    const long long turned = ((run != FONT_LINE_RUNS) && (end <= line->end[run]))
                                 ? (long long)(line->first[run] + line->end[run] - end)
                                 : (long long)args->cell;
    return line->west ? ((long long)line->total - (turned + (long long)args->cells)) : turned;
}

int font_line_screen_west(const FontLineCfg *args)
{
    const FontLine *const line = args->line;
    const int against =
        EMBED_CALL(font_line_run_of, FontLineCtx, .line = line, .cell = args->cell) != FONT_LINE_RUNS;
    return line->west != against;
}

long long font_line_edge(const FontLineCfg *args)
{
    const FontLine *const line = args->line;
    // the cells of a line in view are far inside what a long long represents
    if (args->cell >= line->total)
    {
        const long long past = (long long)(args->cell - line->total);
        return line->west ? -past : ((long long)line->total + past);
    }
    const long long left = EMBED_CALL(font_line_span, FontLineCfg, .line = line, .cell = args->cell, .cells = 1ULL);
    return EMBED_CALL(font_line_screen_west, FontLineCfg, .line = line, .cell = args->cell) ? (left + 1LL) : left;
}

unsigned long long font_line_hit(const FontLineCfg *args)
{
    const FontLine *const line = args->line;
    // the cells of a line in view are far inside what a long long represents
    const long long total = (long long)line->total;
    const unsigned long long right = args->right ? 1ULL : 0ULL;
    if (args->shown >= total)
    {
        return line->west ? 0ULL : ((unsigned long long)args->shown + right);
    }
    if (args->shown < 0LL)
    {
        // the shown cell -1 is the first past the end of a line that goes west
        return line->west ? (line->total + (unsigned long long)(-args->shown - 1LL) + (1ULL - right)) : 0ULL;
    }
    const unsigned long long turned =
        line->west ? (unsigned long long)(total - 1LL - args->shown) : (unsigned long long)args->shown;
    const unsigned int run = EMBED_CALL(font_line_run_of, FontLineCtx, .line = line, .cell = turned);
    const unsigned long long cell =
        (run != FONT_LINE_RUNS) ? (line->first[run] + line->end[run] - 1ULL - turned) : turned;
    const int west = EMBED_CALL(font_line_screen_west, FontLineCfg, .line = line, .cell = cell);
    return cell + (west ? (1ULL - right) : right);
}

unsigned int font_line_segments(const FontLineCfg *args)
{
    return (2u * args->line->runs) + 1u;
}

void font_line_segment(const FontLineCfg *args)
{
    const FontLine *const line = args->line;
    const unsigned int run = args->at / 2u;
    if ((args->at % 2u) == 1u)
    {
        *args->first_out = line->first[run];
        *args->end_out = line->end[run];
        return;
    }
    *args->first_out = (run == 0u) ? 0ULL : line->end[run - 1u];
    *args->end_out = (run < line->runs) ? line->first[run] : line->total;
}

int font_line_west(const FontLineCfg *args)
{
    return EMBED_CALL(font_line_west_of, FontLineCtx, .direction = args->direction, .otherwise = 0);
}
