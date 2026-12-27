// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vector.h: paths in the path language of SVG, as outlines of lines. A read cuts each curve and arc of a path into
// lines, in the units of the path. A transform moves an outline into pixels. A fill gives the cover of the pixels
// inside an outline, by the rule nonzero or evenodd. A stroke gives the outline of the line along an outline, with its
// caps, its joins and its dashes. The fill of that outline by nonzero draws the line.
//
// The caller gives the room of each outline, and each call refuses a result past that room. The round pen draws a
// capsule, a line with round ends, straight into a cover (vector_path.c, vector_fill.c, vector_stroke.c)
#ifndef VECTOR_H
#define VECTOR_H
#include "../../base/arith/arith.h"
#include "embed_dispatch_layout.h"

typedef struct VectorCfg VectorCfg;

// The answers of a read and a stroke. The first is a whole result. The second is a path with a command or a number
// that the path language has no place for. The third is an outline past its room. A refusal leaves an outline that the
// call can fill, up to the last whole part that it took
#define VECTOR_READ 0u
#define VECTOR_SYNTAX 1u
#define VECTOR_FULL 2u

// the rules of a fill: a point is inside where the outline winds about it, or where it crosses an odd count of lines
#define VECTOR_NONZERO 0u
#define VECTOR_EVENODD 1u

// the caps of the ends of a stroke, as stroke-linecap names them, and its joins, as stroke-linejoin names them
#define VECTOR_CAP_BUTT 0u
#define VECTOR_CAP_ROUND 1u
#define VECTOR_CAP_SQUARE 2u
#define VECTOR_JOIN_MITER 0u
#define VECTOR_JOIN_ROUND 1u
#define VECTOR_JOIN_BEVEL 2u

// The pixels between a curve, an arc, a round cap or a round join and its lines at most. Then the pixels between two
// points of a glyph at most, and the dashes at most
#define VECTOR_FLAT 0.05f
#define VECTOR_STEP 0.5f
#define VECTOR_DASHES 16u

// a point, in units or in pixels
typedef struct
{
    float x;
    float y;
} VectorPoint;

// An affine transform as SVG writes it, matrix(a b c d e f). A point x, y goes to a x + c y + e across and to
// b x + d y + f down
typedef struct
{
    float scale_x;
    float skew_y;
    float skew_x;
    float scale_y;
    float move_x;
    float move_y;
} VectorTransform;

// The outline of a path: its contours, each a run of points with a line between two points. `ends` holds the place
// past the last point of each contour. `closed` holds 1 for a contour that a close ended, with its first point at its
// end again. The caller gives the room of the points and of the contours
typedef struct
{
    VectorPoint *points;
    unsigned int points_room;
    unsigned int points_count;
    unsigned int *ends;
    unsigned char *closed;
    unsigned int contours_room;
    unsigned int contours_count;
} VectorOutline;

// A place where a row of samples crosses a line of an outline: the place across, and the way the line winds, 1 or -1
typedef struct
{
    float x;
    int way;
} VectorCrossing;

// A line of an outline for a fill: its top and its bottom, and the places of its two points in the outline
typedef struct
{
    float top;
    float bottom;
    unsigned int from;
    unsigned int to;
} VectorEdge;

// a place of the work of a fill: a line, or two crossings of a row
typedef union {
    VectorEdge edge;
    VectorCrossing crossing[2];
} VectorFillWork;

// The path of `length` bytes at `text` read onto the end of `outline`. A curve and an arc cut into lines that stay
// inside VECTOR_FLAT pixels of them, at `pixels` pixels a unit. The answer is VECTOR_READ, VECTOR_SYNTAX or
// VECTOR_FULL. The commands are M L H V C S Q T A Z, each in its absolute and its relative form.
//
// Where `vertices` is not EMBED_NULL, each command puts the place of the point at its end there, `vertices_room` at
// most, with their count in `vertices_out`. A move after a move that drew nothing takes the place of its vertex. The
// byte after the path must be a byte that no number holds, as the 0 at the end of a text or a quote
unsigned int vector_path_read(const VectorCfg *args);
// each point of `outline` moved by `transform`
void vector_outline_transform(const VectorCfg *args);
// The outline of the line `line_width` wide along each contour of `outline_read`, put onto the end of `outline`. It has
// the caps `cap`, the joins `join` and the dashes of `dashes`, `dash_count` lengths that begin `dash_offset` along. A
// miter longer than `miter_limit` times the half width becomes a bevel. Each part of the outline winds one way. Thus
// the fill of the outline by nonzero draws the line. The answer is VECTOR_READ or VECTOR_FULL
unsigned int vector_outline_stroke(const VectorCfg *args);
// The cover of the pixels inside `outline_read` by `rule`, into `cover`, `width` by `height` floats of 0 to 1. A pixel
// takes the share of its 16 samples inside, where that is more than it has. `counts` is room for `width` bytes.
// `work` and `scratch` are each room for as many places as the outline has points
void vector_cover_fill(const VectorCfg *args);
// a line from x0, y0 to x1, y1 in pixels, with round ends `radius` pixels from it, into `cover`. A pixel takes the
// distance from its middle to the edge, from 0 to 1, where that is more than it has. A line of no length is a disc
void vector_cover_capsule(const VectorCfg *args);

// The lines of an arc of `angle` radians and a radius of `radius` pixels, inside VECTOR_FLAT pixels of it. The middle
// of a line of the angle t lies r t^2 / 8 from the arc
EMBED_INLINE unsigned int vector_arc_steps(float angle, float radius)
{
    // the lines of an arc are far fewer than an unsigned int counts
    return (unsigned int)arith_ceil_f32(angle * arith_root_f32(radius / (8.0f * VECTOR_FLAT)));
}

struct VectorCfg
{
    const char *text;
    unsigned int length;
    float pixels;
    VectorOutline *outline;
    unsigned int *vertices;
    unsigned int vertices_room;
    unsigned int *vertices_out;
    const VectorOutline *outline_read;
    VectorTransform transform;
    float line_width;
    unsigned int cap;
    unsigned int join;
    float miter_limit;
    const float *dashes;
    unsigned int dash_count;
    float dash_offset;
    unsigned int rule;
    float *cover;
    unsigned int width;
    unsigned int height;
    unsigned char *counts;
    VectorFillWork *work;
    VectorFillWork *scratch;
    float x0;
    float y0;
    float x1;
    float y1;
    float radius;
};

typedef struct
{
    unsigned int (*read)(const VectorCfg *args);
} VectorPathNs;
EMBED_TABLE_LAYOUT(VectorPathNs, read);
EMBED_TABLE_STORAGE VectorPathNs vector_path EMBED_UNUSED = {
    .read = vector_path_read,
};

typedef struct
{
    void (*transform)(const VectorCfg *args);
    unsigned int (*stroke)(const VectorCfg *args);
} VectorOutlineNs;
EMBED_TABLE_LAYOUT(VectorOutlineNs, transform, stroke);
EMBED_TABLE_STORAGE VectorOutlineNs vector_outline EMBED_UNUSED = {
    .transform = vector_outline_transform,
    .stroke = vector_outline_stroke,
};

typedef struct
{
    void (*fill)(const VectorCfg *args);
    void (*capsule)(const VectorCfg *args);
} VectorCoverNs;
EMBED_TABLE_LAYOUT(VectorCoverNs, fill, capsule);
EMBED_TABLE_STORAGE VectorCoverNs vector_cover EMBED_UNUSED = {
    .fill = vector_cover_fill,
    .capsule = vector_cover_capsule,
};

#endif
