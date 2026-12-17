// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_line.h: a line of the grid laid by the steps of its characters. The fonts give each character a step to one of
// the 8 neighbors of its cell (font_program.h). A line goes the way of its first character's step, east or west.
//
// A run of characters whose steps go against the line takes its cells in the line's order. Inside them its characters
// go the way of their own steps. A step to n or s has no part east or west, and goes the way of the character before
// it. The grid holds no other rule of directions (font_line.c)
#ifndef FONT_LINE_H
#define FONT_LINE_H
#include "embed_dispatch_layout.h"

typedef struct FontLineCfg FontLineCfg;

// the runs against the line that one line holds at most
#define FONT_LINE_RUNS 256u

// A line: `west` is 1 where the line goes west. `total` is its cells. Each run against the line has its first cell in
// `first` and the cell past its last in `end`, in the cells of the text's order. `last_west` and `open` keep the state
// of the adds: the way of the last span, and 1 where the last run is still open
typedef struct
{
    int west;
    int last_west;
    int open;
    unsigned long long total;
    unsigned int runs;
    unsigned long long first[FONT_LINE_RUNS];
    unsigned long long end[FONT_LINE_RUNS];
} FontLine;

// The first call begins `line_out` with the step `direction` of the line's first character. The second adds the span
// of `cells` cells at `cell`, whose character steps to `direction`. The spans go in the text's order. The answer is 1,
// or 0 where the line holds FONT_LINE_RUNS runs, and the span goes with the line.
//
// The rest read a line whole. `span` gives the shown cell of the left of the span of `cells` cells at `cell`. `screen_west`
// gives 1 where the cell `cell` goes west on the screen. `edge` gives the shown edge before the cell `cell`, the edge
// where a caret stands. A cell past the line's end stands that many cells past the line's last edge.
//
// `hit` gives the cell of the text whose edge is nearest a point in the shown cell `shown`, in its right half where
// `right` is 1. Left of a line that goes west, and right of one that goes east, the cells go on past the line's end.
//
// `segments` gives the count of the line's parts: the runs against it, and the parts between them. `segment` puts the
// first cell and the end of the part `at` into `first_out` and `end_out`. A part with no cells has the two equal.
//
// `west` gives 1 where the step `direction` has a part west, and 0 where it does not
void font_line_begin(const FontLineCfg *args);
int font_line_add(const FontLineCfg *args);
long long font_line_span(const FontLineCfg *args);
int font_line_screen_west(const FontLineCfg *args);
long long font_line_edge(const FontLineCfg *args);
unsigned long long font_line_hit(const FontLineCfg *args);
unsigned int font_line_segments(const FontLineCfg *args);
void font_line_segment(const FontLineCfg *args);
int font_line_west(const FontLineCfg *args);

struct FontLineCfg
{
    FontLine *line_out;
    const FontLine *line;
    unsigned int direction;
    unsigned long long cell;
    unsigned long long cells;
    long long shown;
    int right;
    unsigned int at;
    unsigned long long *first_out;
    unsigned long long *end_out;
};

typedef struct
{
    void (*begin)(const FontLineCfg *args);
    int (*add)(const FontLineCfg *args);
    long long (*span)(const FontLineCfg *args);
    int (*screen_west)(const FontLineCfg *args);
    long long (*edge)(const FontLineCfg *args);
    unsigned long long (*hit)(const FontLineCfg *args);
    unsigned int (*segments)(const FontLineCfg *args);
    void (*segment)(const FontLineCfg *args);
    int (*west)(const FontLineCfg *args);
} FontLineNs;
EMBED_TABLE_LAYOUT(FontLineNs, begin, add, span, screen_west, edge, hit, segments, segment, west);
EMBED_TABLE_STORAGE FontLineNs font_line EMBED_UNUSED = {
    .begin = font_line_begin,
    .add = font_line_add,
    .span = font_line_span,
    .screen_west = font_line_screen_west,
    .edge = font_line_edge,
    .hit = font_line_hit,
    .segments = font_line_segments,
    .segment = font_line_segment,
    .west = font_line_west,
};

#endif
