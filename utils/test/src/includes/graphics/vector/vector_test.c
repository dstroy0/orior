// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vector_test.c: the check of the vector outlines. A path reads into contours of lines, and a close returns to the
// first point. A quadratic curve, a smooth curve and an arc pass through their known points. A path that the language
// has no place for is a refusal, and an outline past its room is a refusal.
//
// A fill covers the inside by the rule nonzero or evenodd. A stroke has its caps, joins and dashes. A transform moves
// each point, and the round pen draws a disc
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/graphics/vector/vector.h"
#include "../../../ui/cli/cli_check.h"

// the room of the outlines of the check, and the side of its covers
#define CHECK_POINTS 4096u
#define CHECK_CONTOURS 256u
#define CHECK_SIDE 16u

static VectorPoint s_points[CHECK_POINTS];
static unsigned int s_ends[CHECK_CONTOURS];
static unsigned char s_closed[CHECK_CONTOURS];
static VectorPoint s_stroke_points[CHECK_POINTS];
static unsigned int s_stroke_ends[CHECK_CONTOURS];
static unsigned char s_stroke_closed[CHECK_CONTOURS];
static VectorFillWork s_work[CHECK_POINTS];
static VectorFillWork s_scratch[CHECK_POINTS];
static unsigned char s_counts[CHECK_SIDE];
static float s_cover[CHECK_SIDE * CHECK_SIDE];

// the outline of the check, empty, with `room` points of room
static VectorOutline outline_of(unsigned int room)
{
    const VectorOutline outline = {s_points, room, 0u, s_ends, s_closed, CHECK_CONTOURS, 0u};
    return outline;
}

// the path `text` read onto `outline` at one pixel a unit: the answer of the read
static unsigned int path_of(VectorOutline *outline, const char *text)
{
    // a path of the check is a few dozen bytes
    const unsigned int length = (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1024u});
    return EMBED_CALL(vector_path.read, VectorCfg, .text = text, .length = length, .pixels = 1.0f, .outline = outline);
}

// the cover of the check cleared, then `outline` filled on it by `rule`
static void filled(const VectorOutline *outline, unsigned int rule)
{
    memor.set(&(MemoriaCfg){.dst = s_cover, .val = 0, .bytes = EMBED_SIZEOF(s_cover)});
    EMBED_CALL(vector_cover.fill, VectorCfg, .outline_read = outline, .rule = rule, .cover = s_cover,
               .width = CHECK_SIDE, .height = CHECK_SIDE, .counts = s_counts, .work = s_work, .scratch = s_scratch);
}

// The path `text` stroked `width` wide with `cap` and `join`, and with `dash_count` dashes of `dashes`. Then its
// outline filled on the cover of the check. The answer is the answer of the stroke
static unsigned int stroked(const char *text, float width, unsigned int cap, unsigned int join, const float *dashes,
                            unsigned int dash_count)
{
    VectorOutline outline = outline_of(CHECK_POINTS);
    (void)path_of(&outline, text);
    VectorOutline stroke = {s_stroke_points, CHECK_POINTS, 0u, s_stroke_ends, s_stroke_closed, CHECK_CONTOURS, 0u};
    const unsigned int answer = EMBED_CALL(
        vector_outline.stroke, VectorCfg, .outline_read = &outline, .outline = &stroke, .line_width = width, .cap = cap,
        .join = join, .miter_limit = 4.0f, .dashes = dashes, .dash_count = dash_count, .pixels = 1.0f);
    filled(&stroke, VECTOR_NONZERO);
    return answer;
}

// the cover of the pixel x, y of the check
static float at(unsigned int x, unsigned int y)
{
    return s_cover[(y * CHECK_SIDE) + x];
}

// whether a line of `outline` passes within a tenth of x, y
static int passes(const VectorOutline *outline, float x, float y)
{
    for (unsigned int point = 1u; point < outline->points_count; point += 1u)
    {
        const VectorPoint *const from = &outline->points[point - 1u];
        const float run_x = outline->points[point].x - from->x;
        const float run_y = outline->points[point].y - from->y;
        const float length_sq = (run_x * run_x) + (run_y * run_y);
        const float along = (length_sq > 0.0f) ? (((x - from->x) * run_x) + ((y - from->y) * run_y)) / length_sq : 0.0f;
        const float clamped = arith_min_f32(arith_max_f32(along, 0.0f), 1.0f);
        if (arith_hypot_f32(x - from->x - (clamped * run_x), y - from->y - (clamped * run_y)) < 0.1f)
        {
            return 1;
        }
    }
    return 0;
}

// the vertices of a read: the place of the point at the end of each command
static void vertices_checked(void)
{
    static const char s_path[] = "M9 9 M0 0 L10 0 C10 5 5 10 0 10 Z m4 4 l1 0";
    unsigned int vertices[8] = {0u};
    unsigned int count = 0u;
    VectorOutline outline = outline_of(CHECK_POINTS);
    const unsigned int answer =
        EMBED_CALL(vector_path.read, VectorCfg, .text = s_path, .length = EMBED_SIZEOF(s_path) - 1u, .pixels = 1.0f,
                   .outline = &outline, .vertices = vertices, .vertices_room = 8u, .vertices_out = &count);
    const unsigned int curve_end = (count >= 3u) ? vertices[2] : 0u;
    cli_check((answer == VECTOR_READ) && (count == 6u) && (vertices[0] == 0u) && (vertices[1] == 1u) &&
                  (s_points[curve_end].x == 0.0f) && (s_points[curve_end].y == 10.0f) &&
                  (vertices[3] == (curve_end + 1u)) && (s_points[vertices[3]].x == 0.0f) &&
                  (s_points[vertices[3]].y == 0.0f) && (s_points[vertices[4]].x == 4.0f) &&
                  (s_points[vertices[5]].x == 5.0f),
              "each command puts one vertex at its end, and a lone move gives its vertex to the next move");
    outline = outline_of(CHECK_POINTS);
    cli_check(EMBED_CALL(vector_path.read, VectorCfg, .text = s_path, .length = EMBED_SIZEOF(s_path) - 1u,
                         .pixels = 1.0f, .outline = &outline, .vertices = vertices, .vertices_room = 2u,
                         .vertices_out = &count) == VECTOR_FULL,
              "vertices past their room are a refusal");
}

// the reads of paths, and their refusals
static void paths_checked(void)
{
    VectorOutline outline = outline_of(CHECK_POINTS);
    cli_check(path_of(&outline, "M0 0 L10 0 L10 10 Z") == VECTOR_READ, "a path of lines and a close reads");
    cli_check((outline.contours_count == 1u) && (outline.points_count == 4u) && (s_closed[0] == 1u) &&
                  (s_points[3].x == 0.0f) && (s_points[3].y == 0.0f),
              "the close returns to the first point and marks the contour closed");
    outline = outline_of(CHECK_POINTS);
    cli_check((path_of(&outline, "m1,1 h4 v4 h-4 z m6 0 l1 1") == VECTOR_READ) && (outline.contours_count == 2u) &&
                  (s_points[2].x == 5.0f) && (s_points[2].y == 5.0f) && passes(&outline, 8.0f, 2.0f),
              "relative commands move from the pen, and a move after a close begins a second contour");
    outline = outline_of(CHECK_POINTS);
    cli_check((path_of(&outline, "M0 0 Q5 10 10 0 T20 0") == VECTOR_READ) && passes(&outline, 5.0f, 5.0f) &&
                  passes(&outline, 15.0f, -5.0f) && passes(&outline, 20.0f, 0.0f),
              "a quadratic curve and its smooth mirror pass through their middles");
    outline = outline_of(CHECK_POINTS);
    cli_check((path_of(&outline, "M0 0 C0 10 10 10 10 0 S20 -10 20 0") == VECTOR_READ) &&
                  passes(&outline, 5.0f, 7.5f) && passes(&outline, 15.0f, -7.5f),
              "a cubic curve and its smooth mirror pass through their middles");
    outline = outline_of(CHECK_POINTS);
    cli_check((path_of(&outline, "M0 5 A5 5 0 0 1 10 5") == VECTOR_READ) && passes(&outline, 5.0f, 0.0f) &&
                  passes(&outline, 10.0f, 5.0f),
              "an arc that sweeps clockwise passes over the top");
    outline = outline_of(CHECK_POINTS);
    cli_check((path_of(&outline, "M0 5a5 5 0 1010 0") == VECTOR_READ) && passes(&outline, 5.0f, 10.0f),
              "the flags of an arc read as single bytes with no space between them");
    outline = outline_of(CHECK_POINTS);
    cli_check(path_of(&outline, "L1 1") == VECTOR_SYNTAX, "a path that does not begin with a move is a refusal");
    outline = outline_of(CHECK_POINTS);
    cli_check(path_of(&outline, "M0 0 X1 1") == VECTOR_SYNTAX,
              "a command that the language does not have is a refusal");
    outline = outline_of(CHECK_POINTS);
    cli_check(path_of(&outline, "M0") == VECTOR_SYNTAX, "a command short of its numbers is a refusal");
    outline = outline_of(3u);
    cli_check((path_of(&outline, "M0 0 L1 0 L1 1 L0 1") == VECTOR_FULL) && (outline.points_count == 3u),
              "an outline past its room is a refusal that keeps the points before it");
    vertices_checked();
}

// the fills by each rule, and the transform
static void fills_checked(void)
{
    VectorOutline outline = outline_of(CHECK_POINTS);
    (void)path_of(&outline, "M2 2 H6 V6 H2 Z");
    filled(&outline, VECTOR_NONZERO);
    cli_check((at(3u, 3u) == 1.0f) && (at(5u, 5u) == 1.0f) && (at(6u, 3u) == 0.0f) && (at(1u, 3u) == 0.0f),
              "a square fills its pixels and no pixel past it");
    outline = outline_of(CHECK_POINTS);
    (void)path_of(&outline, "M2 2.5 H6 V6 H2 Z");
    filled(&outline, VECTOR_NONZERO);
    cli_check((at(3u, 2u) > 0.4f) && (at(3u, 2u) < 0.6f), "a pixel half inside takes half its cover");
    outline = outline_of(CHECK_POINTS);
    (void)path_of(&outline, "M0 0 H12 V12 H0 Z M4 4 H8 V8 H4 Z");
    filled(&outline, VECTOR_NONZERO);
    cli_check(at(6u, 6u) == 1.0f, "nonzero fills a square inside a square that winds the same way");
    filled(&outline, VECTOR_EVENODD);
    cli_check((at(6u, 6u) == 0.0f) && (at(2u, 2u) == 1.0f), "evenodd leaves the square inside it empty");
    EMBED_CALL(vector_outline.transform, VectorCfg, .outline = &outline,
               .transform = {.scale_x = 0.5f, .scale_y = 0.5f, .move_x = 1.0f, .move_y = 2.0f});
    cli_check((s_points[5].x == 3.0f) && (s_points[5].y == 4.0f), "a transform scales and moves each point");
}

// the strokes, with their caps, joins and dashes, and the round pen
static void strokes_checked(void)
{
    cli_check(stroked("M2 4 L8 4", 2.0f, VECTOR_CAP_BUTT, VECTOR_JOIN_MITER, EMBED_NULL, 0u) == VECTOR_READ,
              "a line strokes");
    cli_check((at(4u, 3u) == 1.0f) && (at(4u, 4u) == 1.0f) && (at(4u, 2u) == 0.0f) && (at(1u, 3u) == 0.0f),
              "a butt cap ends at the end of the line, and the line is its width");
    (void)stroked("M2 4 L8 4", 2.0f, VECTOR_CAP_SQUARE, VECTOR_JOIN_MITER, EMBED_NULL, 0u);
    cli_check((at(1u, 3u) == 1.0f) && (at(8u, 4u) == 1.0f) && (at(0u, 3u) == 0.0f),
              "a square cap reaches the half width past each end");
    (void)stroked("M2 4 L8 4", 2.0f, VECTOR_CAP_ROUND, VECTOR_JOIN_MITER, EMBED_NULL, 0u);
    cli_check((at(1u, 3u) > 0.3f) && (at(1u, 3u) < 1.0f), "a round cap covers a part of the pixel past the end");
    (void)stroked("M2 2 L8 2 L8 8", 2.0f, VECTOR_CAP_BUTT, VECTOR_JOIN_MITER, EMBED_NULL, 0u);
    cli_check(at(8u, 1u) == 1.0f, "a miter join fills the outer corner");
    (void)stroked("M2 2 L8 2 L8 8", 2.0f, VECTOR_CAP_BUTT, VECTOR_JOIN_BEVEL, EMBED_NULL, 0u);
    cli_check((at(8u, 1u) > 0.3f) && (at(8u, 1u) < 0.7f), "a bevel join cuts the outer corner in half");
    (void)stroked("M2 2 L8 2 L8 8", 2.0f, VECTOR_CAP_BUTT, VECTOR_JOIN_ROUND, EMBED_NULL, 0u);
    cli_check((at(8u, 1u) > 0.6f) && (at(8u, 1u) < 1.0f), "a round join rounds the outer corner");
    static const float s_dashes[1] = {2.0f};
    (void)stroked("M0 4 L16 4", 2.0f, VECTOR_CAP_BUTT, VECTOR_JOIN_MITER, s_dashes, 1u);
    cli_check((at(0u, 4u) == 1.0f) && (at(1u, 4u) == 1.0f) && (at(2u, 4u) == 0.0f) && (at(3u, 4u) == 0.0f) &&
                  (at(4u, 4u) == 1.0f),
              "the dashes of one length repeat as a dash and a gap of that length");
    VectorOutline outline = outline_of(CHECK_POINTS);
    (void)path_of(&outline, "M0 0 L20 0 L20 20 L0 20 Z");
    VectorOutline small = {s_stroke_points, 8u, 0u, s_stroke_ends, s_stroke_closed, CHECK_CONTOURS, 0u};
    cli_check(EMBED_CALL(vector_outline.stroke, VectorCfg, .outline_read = &outline, .outline = &small,
                         .line_width = 2.0f, .join = VECTOR_JOIN_ROUND, .pixels = 1.0f) == VECTOR_FULL,
              "a stroke past the room of its outline is a refusal");
    memor.set(&(MemoriaCfg){.dst = s_cover, .val = 0, .bytes = EMBED_SIZEOF(s_cover)});
    EMBED_CALL(vector_cover.capsule, VectorCfg, .cover = s_cover, .width = CHECK_SIDE, .height = CHECK_SIDE, .x0 = 8.0f,
               .y0 = 8.0f, .x1 = 8.0f, .y1 = 8.0f, .radius = 2.0f);
    cli_check((at(7u, 7u) == 1.0f) && (at(8u, 11u) == 0.0f) && (at(4u, 8u) == 0.0f),
              "the round pen of no length draws a disc");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    paths_checked();
    fills_checked();
    strokes_checked();
    return cli_on_check();
}
