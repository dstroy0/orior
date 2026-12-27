// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_scan.c: the paths of a page filled and stroked into its raster. A path goes to edges, which one run counts and a
// second run puts into a cell of that count. Each row of pixels has sixteen lines. On each line the edges give the
// spans inside the path, and the share of each pixel in a span is exact across. A stroke is the union of the shapes
// that its pen covers, each turned the same way, and the nonzero rule fills them
#include "pdf_internal.h"

#include "../../base/arith/arith.h"

// the lines of a row of pixels, and the furthest that a line can stand from its curve, in pixels
#define SCAN_LINES 16
#define SCAN_FLAT 0.025f
// the most lines of one curve, and the most sides of a round join
#define SCAN_CURVE 64u
#define SCAN_ROUND 64u
#define SCAN_PI 3.14159265f

// One edge from its top to its bottom, with the turn that it adds to a point on its right
typedef struct
{
    float x;
    float top;
    float bottom;
    float slope;
    int turn;
} ScanEdge;

// The edges of a draw. The first run counts them alone, with `edge` EMBED_NULL. The rows that the clip leaves bound
// them
typedef struct
{
    ScanEdge *edge;
    unsigned long long count;
    float top;
    float bottom;
} ScanEdges;

void pdf_matrix_joined(const float *first, const float *second, float *out)
{
    const float joined[6] = {(first[0] * second[0]) + (first[1] * second[2]),
                             (first[0] * second[1]) + (first[1] * second[3]),
                             (first[2] * second[0]) + (first[3] * second[2]),
                             (first[2] * second[1]) + (first[3] * second[3]),
                             (first[4] * second[0]) + (first[5] * second[2]) + second[4],
                             (first[4] * second[1]) + (first[5] * second[3]) + second[5]};
    memor.cpy(&(MemoriaCfg){.dst = out, .src = joined, .bytes = EMBED_SIZEOF(joined)});
}

void pdf_matrix_point(const float *matrix, float x, float y, float *out)
{
    out[0] = (matrix[0] * x) + (matrix[2] * y) + matrix[4];
    out[1] = (matrix[1] * x) + (matrix[3] * y) + matrix[5];
}

int pdf_matrix_back(const float *matrix, float *out)
{
    // the products of two floats fit a double, and their difference then keeps its digits
    const double area = ((double)matrix[0] * matrix[3]) - ((double)matrix[1] * matrix[2]);
    if ((area < 1e-18) && (area > -1e-18))
    {
        return 0;
    }
    const float back[4] = {(float)(matrix[3] / area), (float)(-matrix[1] / area), (float)(-matrix[2] / area),
                           (float)(matrix[0] / area)};
    const float across = -((matrix[4] * back[0]) + (matrix[5] * back[2]));
    const float down = -((matrix[4] * back[1]) + (matrix[5] * back[3]));
    memor.cpy(&(MemoriaCfg){.dst = out, .src = back, .bytes = EMBED_SIZEOF(back)});
    out[4] = across;
    out[5] = down;
    return 1;
}

// ---- the paths ----

int pdf_path_taken(PdfDocument *document, PdfPath *path, unsigned long long steps, unsigned long long points)
{
    *path = (PdfPath){0};
    if ((steps > 0x7fffffffULL) || (points > 0x7fffffffULL))
    {
        return 0;
    }
    // the points come first, as they need the wider step
    unsigned char *const cell = pdf_taken(document, (points * EMBED_SIZEOF(path->point[0])) + steps);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    path->point = (float (*)[2])(void *)cell;
    path->step = cell + (points * EMBED_SIZEOF(path->point[0]));
    // the bound keeps both counts inside an unsigned int
    path->steps_max = (unsigned int)steps;
    path->points_max = (unsigned int)points;
    return 1;
}

void pdf_path_step(PdfPath *path, unsigned int step, const float *points)
{
    const unsigned int count = (step == PDF_CLOSE) ? 0u : ((step == PDF_CURVE) ? 3u : 1u);
    if ((path->steps >= path->steps_max) || ((path->points + count) > path->points_max))
    {
        return;
    }
    path->step[path->steps] = (unsigned char)step;
    path->steps += 1u;
    memor.cpy(
        &(MemoriaCfg){.dst = path->point + path->points, .src = points, .bytes = count * EMBED_SIZEOF(path->point[0])});
    path->points += count;
}

// how many lines the curve from `start` over the three points `point` takes, so that none stands off by SCAN_FLAT
static unsigned int curve_lines(const float *start, const float (*point)[2])
{
    // the second differences of the four points bound how far a line stands from its part of the curve
    const float first_x = (start[0] - (2.0f * point[0][0])) + point[1][0];
    const float first_y = (start[1] - (2.0f * point[0][1])) + point[1][1];
    const float last_x = (point[0][0] - (2.0f * point[1][0])) + point[2][0];
    const float last_y = (point[0][1] - (2.0f * point[1][1])) + point[2][1];
    const float bend = arith_max_f32(arith_hypot_f32(first_x, first_y), arith_hypot_f32(last_x, last_y));
    const float lines = arith_root_f32((bend * 0.75f) / SCAN_FLAT);
    // the bound keeps the count
    return (lines < (float)(SCAN_CURVE - 1u)) ? (unsigned int)lines + 1u : SCAN_CURVE;
}

// the point of the curve from `start` over `point` at the share `share` of its way
static void curve_at(const float *start, const float (*point)[2], float share, float *out)
{
    const float left = 1.0f - share;
    const float weight[4] = {left * left * left, 3.0f * left * left * share, 3.0f * left * share * share,
                             share * share * share};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        out[axis] = (weight[0] * start[axis]) + (weight[1] * point[0][axis]) + (weight[2] * point[1][axis]) +
                    (weight[3] * point[2][axis]);
    }
}

// ---- the edges ----

// the edge from `from` to `to` counted, and put where the edges have their cell
static void edge_put(ScanEdges *edges, const float *from, const float *to)
{
    const int down = from[1] < to[1];
    const float *const upper = down ? from : to;
    const float *const lower = down ? to : from;
    // a level edge crosses no line, and one outside the rows changes no pixel. A place that is no number fails the test
    if (!(lower[1] > upper[1]) || !(lower[1] > edges->top) || !(upper[1] < edges->bottom))
    {
        return;
    }
    if (edges->edge != EMBED_NULL)
    {
        const float slope = (lower[0] - upper[0]) / (lower[1] - upper[1]);
        edges->edge[edges->count] = (ScanEdge){upper[0], upper[1], lower[1], slope, down ? 1 : -1};
    }
    edges->count += 1ULL;
}

// The edges of the fill of `path`, each of its parts closed
static void path_edges(const PdfPath *path, ScanEdges *edges)
{
    float start[2] = {0.0f, 0.0f};
    float now[2] = {0.0f, 0.0f};
    unsigned int at = 0u;
    for (unsigned int step = 0u; step < path->steps; step += 1u)
    {
        const float (*const point)[2] = (const float (*)[2])(path->point + at);
        switch (path->step[step])
        {
        case PDF_MOVE:
            edge_put(edges, now, start);
            memor.cpy(&(MemoriaCfg){.dst = start, .src = point, .bytes = EMBED_SIZEOF(start)});
            memor.cpy(&(MemoriaCfg){.dst = now, .src = point, .bytes = EMBED_SIZEOF(now)});
            at += 1u;
            break;
        case PDF_LINE:
            edge_put(edges, now, point[0]);
            memor.cpy(&(MemoriaCfg){.dst = now, .src = point, .bytes = EMBED_SIZEOF(now)});
            at += 1u;
            break;
        case PDF_CURVE: {
            const unsigned int lines = curve_lines(now, point);
            float before[2] = {now[0], now[1]};
            for (unsigned int line = 1u; line <= lines; line += 1u)
            {
                float next[2] = {point[2][0], point[2][1]};
                if (line < lines)
                {
                    curve_at(now, point, (float)line / (float)lines, next);
                }
                edge_put(edges, before, next);
                memor.cpy(&(MemoriaCfg){.dst = before, .src = next, .bytes = EMBED_SIZEOF(before)});
            }
            memor.cpy(&(MemoriaCfg){.dst = now, .src = point + 2, .bytes = EMBED_SIZEOF(now)});
            at += 3u;
            break;
        }
        default:
            edge_put(edges, now, start);
            memor.cpy(&(MemoriaCfg){.dst = now, .src = start, .bytes = EMBED_SIZEOF(now)});
            break;
        }
    }
    edge_put(edges, now, start);
}

// ---- the strokes ----

// The walk of a pen along one part of a path. It holds the edges, the pen, and the matrix from pixels to the units of
// the user, with no move. Then its first point and its point now in pixels, and the ways of its first line and its last
// line in those units. `dash` is the place in the dashes, `left` the rest of it, and `drawn` whether it draws
typedef struct
{
    ScanEdges *edges;
    const PdfPen *pen;
    float back[6];
    float start[2];
    float now[2];
    float first_way[2];
    float way[2];
    unsigned int sides;
    int begun;
    int moved;
    unsigned int dash;
    float left;
    int drawn;
} ScanStroke;

// the point `at` in pixels moved by `x` and `y` in the units of the user, into `out`
static void stroke_moved(const ScanStroke *stroke, const float *at, float x, float y, float *out)
{
    const float *const matrix = stroke->pen->matrix;
    out[0] = at[0] + (matrix[0] * x) + (matrix[2] * y);
    out[1] = at[1] + (matrix[1] * x) + (matrix[3] * y);
}

// The shape of the `count` points of `point` put as edges, turned so that its inside counts up
static void stroke_shape(ScanStroke *stroke, const float (*point)[2], unsigned int count)
{
    float area = 0.0f;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float *const one = point[at];
        const float *const next = point[(at + 1u) % count];
        area += ((one[0] - point[0][0]) * (next[1] - point[0][1])) - ((next[0] - point[0][0]) * (one[1] - point[0][1]));
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float *const one = point[at];
        const float *const next = point[(at + 1u) % count];
        edge_put(stroke->edges, (area < 0.0f) ? next : one, (area < 0.0f) ? one : next);
    }
}

// the round of the pen at `at`
static void stroke_round(ScanStroke *stroke, const float *at)
{
    float point[SCAN_ROUND][2];
    const float half = stroke->pen->width / 2.0f;
    for (unsigned int side = 0u; side < stroke->sides; side += 1u)
    {
        const float angle = (2.0f * SCAN_PI * (float)side) / (float)stroke->sides;
        stroke_moved(stroke, at, half * arith_cos_f32(angle), half * arith_sin_f32(angle), point[side]);
    }
    stroke_shape(stroke, (const float (*)[2])point, stroke->sides);
}

// The end of a line at `at`, which goes out along `way`: nothing, a round, or half a square
static void stroke_cap(ScanStroke *stroke, const float *at, const float *way)
{
    const float half = stroke->pen->width / 2.0f;
    if (stroke->pen->cap == 1u)
    {
        stroke_round(stroke, at);
    }
    else if (stroke->pen->cap == 2u)
    {
        const float along[2] = {way[0] * half, way[1] * half};
        float point[4][2];
        stroke_moved(stroke, at, -along[1], along[0], point[0]);
        stroke_moved(stroke, at, along[0] - along[1], along[1] + along[0], point[1]);
        stroke_moved(stroke, at, along[0] + along[1], along[1] - along[0], point[2]);
        stroke_moved(stroke, at, along[1], -along[0], point[3]);
        stroke_shape(stroke, (const float (*)[2])point, 4u);
    }
}

// The join at `at` of a line that comes along `from` and one that goes along `to`, on the outer side of the turn
static void stroke_join(ScanStroke *stroke, const float *at, const float *from, const float *to)
{
    const float cross = (from[0] * to[1]) - (from[1] * to[0]);
    const float along = (from[0] * to[0]) + (from[1] * to[1]);
    if ((along > 0.9999f) && (arith_abs_f32(cross) < 0.01f))
    {
        return;
    }
    if (stroke->pen->join == 1u)
    {
        stroke_round(stroke, at);
        return;
    }
    // the outer side is on the right of a turn to the left
    const float half = (cross > 0.0f) ? -stroke->pen->width / 2.0f : stroke->pen->width / 2.0f;
    float point[4][2];
    unsigned int count = 3u;
    memor.cpy(&(MemoriaCfg){.dst = point[0], .src = at, .bytes = EMBED_SIZEOF(point[0])});
    stroke_moved(stroke, at, -from[1] * half, from[0] * half, point[1]);
    stroke_moved(stroke, at, -to[1] * half, to[0] * half, point[2]);
    // The tip of a miter stands over the sine of half the angle between the lines. The square of that sine is
    // (1 + along) / 2, for lines that go on
    const float sine = (1.0f + along) / 2.0f;
    if ((stroke->pen->join == 0u) && (sine > 0.0001f) && ((1.0f / sine) <= (stroke->pen->miter * stroke->pen->miter)))
    {
        const float reach = half / (2.0f * sine);
        memor.cpy(&(MemoriaCfg){.dst = point[3], .src = point[2], .bytes = EMBED_SIZEOF(point[3])});
        stroke_moved(stroke, at, -(from[1] + to[1]) * reach, (from[0] + to[0]) * reach, point[2]);
        count = 4u;
    }
    stroke_shape(stroke, (const float (*)[2])point, count);
}

// the part of a path that the pen drew ended, with its caps
static void stroke_ended(ScanStroke *stroke)
{
    if (stroke->moved)
    {
        const float back[2] = {-stroke->first_way[0], -stroke->first_way[1]};
        stroke_cap(stroke, stroke->start, back);
        stroke_cap(stroke, stroke->now, stroke->way);
    }
    else if (stroke->begun && (stroke->pen->cap != 0u) && stroke->drawn)
    {
        // a part with no length shows its ends alone
        const float across[2] = {1.0f, 0.0f};
        const float back[2] = {-1.0f, 0.0f};
        stroke_cap(stroke, stroke->now, across);
        stroke_cap(stroke, stroke->now, back);
    }
    stroke->moved = 0;
    stroke->begun = 0;
}

// the pen set down at `at`
static void stroke_begun(ScanStroke *stroke, const float *at)
{
    memor.cpy(&(MemoriaCfg){.dst = stroke->start, .src = at, .bytes = EMBED_SIZEOF(stroke->start)});
    memor.cpy(&(MemoriaCfg){.dst = stroke->now, .src = at, .bytes = EMBED_SIZEOF(stroke->now)});
    stroke->moved = 0;
    stroke->begun = 1;
}

// the pen drawn from its place to `to` along `way`, with the join to the line before
static void stroke_drawn(ScanStroke *stroke, const float *to, const float *way)
{
    const float half = stroke->pen->width / 2.0f;
    if (stroke->moved)
    {
        stroke_join(stroke, stroke->now, stroke->way, way);
    }
    else
    {
        memor.cpy(&(MemoriaCfg){.dst = stroke->first_way, .src = way, .bytes = EMBED_SIZEOF(stroke->first_way)});
    }
    float point[4][2];
    stroke_moved(stroke, stroke->now, -way[1] * half, way[0] * half, point[0]);
    stroke_moved(stroke, to, -way[1] * half, way[0] * half, point[1]);
    stroke_moved(stroke, to, way[1] * half, -way[0] * half, point[2]);
    stroke_moved(stroke, stroke->now, way[1] * half, -way[0] * half, point[3]);
    stroke_shape(stroke, (const float (*)[2])point, 4u);
    memor.cpy(&(MemoriaCfg){.dst = stroke->now, .src = to, .bytes = EMBED_SIZEOF(stroke->now)});
    memor.cpy(&(MemoriaCfg){.dst = stroke->way, .src = way, .bytes = EMBED_SIZEOF(stroke->way)});
    stroke->moved = 1;
}

// the dashes from their phase, as each part of a path begins
static void stroke_dashes_begun(ScanStroke *stroke)
{
    stroke->dash = 0u;
    stroke->drawn = 1;
    stroke->left = 0.0f;
    if (stroke->pen->dashes == 0u)
    {
        return;
    }
    float phase = stroke->pen->phase;
    stroke->left = stroke->pen->dash[0];
    while (phase >= stroke->left)
    {
        phase -= stroke->left;
        stroke->dash = (stroke->dash + 1u) % stroke->pen->dashes;
        stroke->left = stroke->pen->dash[stroke->dash];
        stroke->drawn = !stroke->drawn;
    }
    stroke->left -= phase;
}

// The pen taken from its place to `to` in pixels. Its dashes cut the way into the parts that it draws
static void stroke_to(ScanStroke *stroke, const float *to)
{
    const float across = to[0] - stroke->now[0];
    const float down = to[1] - stroke->now[1];
    const float x = (stroke->back[0] * across) + (stroke->back[2] * down);
    const float y = (stroke->back[1] * across) + (stroke->back[3] * down);
    const float length = arith_hypot_f32(x, y);
    if (!(length > 0.0f))
    {
        return;
    }
    const float way[2] = {x / length, y / length};
    if (stroke->pen->dashes == 0u)
    {
        stroke_drawn(stroke, to, way);
        return;
    }
    const float from[2] = {stroke->now[0], stroke->now[1]};
    float passed = 0.0f;
    while ((length - passed) > stroke->left)
    {
        passed += stroke->left;
        const float share = passed / length;
        const float at[2] = {from[0] + (across * share), from[1] + (down * share)};
        if (stroke->drawn)
        {
            stroke_drawn(stroke, at, way);
            stroke_ended(stroke);
        }
        stroke_begun(stroke, at);
        stroke->dash = (stroke->dash + 1u) % stroke->pen->dashes;
        stroke->left = stroke->pen->dash[stroke->dash];
        stroke->drawn = !stroke->drawn;
    }
    stroke->left -= length - passed;
    if (stroke->drawn)
    {
        stroke_drawn(stroke, to, way);
    }
    else
    {
        stroke_begun(stroke, to);
    }
}

// the edges of the stroke of `path` with `pen`
static void path_stroke_edges(const PdfPath *path, const PdfPen *pen, ScanEdges *edges)
{
    ScanStroke stroke = {.edges = edges, .pen = pen};
    float linear[6] = {pen->matrix[0], pen->matrix[1], pen->matrix[2], pen->matrix[3], 0.0f, 0.0f};
    if (!pdf_matrix_back(linear, stroke.back))
    {
        return;
    }
    // the sides of a round keep it as near to a circle as a curve's lines are to the curve
    const float radius = (pen->width / 2.0f) *
                         arith_max_f32(arith_hypot_f32(linear[0], linear[1]), arith_hypot_f32(linear[2], linear[3]));
    const float sides = 6.0f + (2.0f * SCAN_PI * arith_root_f32(radius));
    // the bound keeps the count
    stroke.sides = (sides < (float)SCAN_ROUND) ? (unsigned int)sides : SCAN_ROUND;
    float start[2] = {0.0f, 0.0f};
    unsigned int at = 0u;
    for (unsigned int step = 0u; step < path->steps; step += 1u)
    {
        const float (*const point)[2] = (const float (*)[2])(path->point + at);
        switch (path->step[step])
        {
        case PDF_MOVE:
            stroke_ended(&stroke);
            stroke_dashes_begun(&stroke);
            stroke_begun(&stroke, point[0]);
            memor.cpy(&(MemoriaCfg){.dst = start, .src = point, .bytes = EMBED_SIZEOF(start)});
            at += 1u;
            break;
        case PDF_LINE:
            stroke_to(&stroke, point[0]);
            at += 1u;
            break;
        case PDF_CURVE: {
            const float from[2] = {stroke.now[0], stroke.now[1]};
            const unsigned int lines = curve_lines(from, point);
            for (unsigned int line = 1u; line <= lines; line += 1u)
            {
                float next[2] = {point[2][0], point[2][1]};
                if (line < lines)
                {
                    curve_at(from, point, (float)line / (float)lines, next);
                }
                stroke_to(&stroke, next);
            }
            at += 3u;
            break;
        }
        default:
            stroke_to(&stroke, start);
            if (stroke.moved && (pen->dashes == 0u))
            {
                // the last line joins the first, and no end shows
                stroke_join(&stroke, stroke.now, stroke.way, stroke.first_way);
                stroke.moved = 0;
                stroke.begun = 0;
            }
            stroke_ended(&stroke);
            stroke_dashes_begun(&stroke);
            stroke_begun(&stroke, start);
            // a path that goes on after its close starts at the first point, and one that ends there shows nothing
            stroke.begun = 0;
            break;
        }
    }
    stroke_ended(&stroke);
}

// ---- the rows ----

// The work of one draw over the rows. It holds the edges, the order of those on a line, and the edges that cross the
// row now. `crossing` has the place of each of those on the line now. `share` has the change of the cover at each pixel
// of the row
typedef struct
{
    const ScanEdge *edge;
    unsigned int *order;
    unsigned int *active;
    float *crossing;
    float *share;
    unsigned int actives;
} ScanRows;

// the edges that cross the line at `y`, in the order of their places on it
static unsigned int row_crossings(ScanRows *rows, float y)
{
    unsigned int count = 0u;
    unsigned int passed = 0u;
    for (unsigned int at = 0u; at < rows->actives; at += 1u)
    {
        const unsigned int one = rows->active[at];
        const ScanEdge *const edge = &rows->edge[one];
        if ((edge->top > y) || (edge->bottom <= y))
        {
            // an edge that does not cross the line goes after those that do
            passed += 1u;
            rows->order[rows->actives - passed] = one;
            continue;
        }
        const float place = edge->x + ((y - edge->top) * edge->slope);
        // the edges keep the order of the line before, thus few of them move
        unsigned int put = count;
        while ((put > 0u) && (rows->crossing[put - 1u] > place))
        {
            rows->crossing[put] = rows->crossing[put - 1u];
            rows->order[put] = rows->order[put - 1u];
            put -= 1u;
        }
        rows->crossing[put] = place;
        rows->order[put] = one;
        count += 1u;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = rows->active, .src = rows->order, .bytes = rows->actives * EMBED_SIZEOF(rows->active[0])});
    return count;
}

// the place `x` of the row from its left, at which the cover changes by `change` for each pixel on the right
static void row_changed(float *share, int width, float x, float change)
{
    // the bounds keep the place in the row, and a place that is no number goes to its left
    const float inside = (x > 0.0f) ? ((x < (float)width) ? x : (float)width) : 0.0f;
    const int pixel = (int)inside;
    const float right = inside - (float)pixel;
    share[pixel] += change * (1.0f - right);
    share[pixel + 1] += change * right;
}

// What a row of cover goes into: the raster through a paint, or a mask of the clip
typedef struct
{
    PdfCanvas *canvas;
    const PdfClip *clip;
    const PdfPaint *paint;
    unsigned char *mask;
} ScanSink;

// one part `source` of a color over the part `ground`, as the blend mode `blend` mixes them, both 0 to 1
static float blended(unsigned int blend, float ground, float source)
{
    switch (blend)
    {
    case 1u:
        return ground * source;
    case 2u:
        return (ground + source) - (ground * source);
    case 3u:
        return arith_min_f32(ground, source);
    case 4u:
        return arith_max_f32(ground, source);
    case 5u:
        return (ground <= 0.5f) ? 2.0f * ground * source : 1.0f - (2.0f * (1.0f - ground) * (1.0f - source));
    case 6u:
        return arith_abs_f32(ground - source);
    default:
        return source;
    }
}

// the color `color` at `alpha` over `ground`, opaque
static Color color_mixed(Color ground, Color color, float alpha, unsigned int blend)
{
    const unsigned int under[3] = {RED_OF(ground), GREEN_OF(ground), BLUE_OF(ground)};
    const unsigned int over[3] = {RED_OF(color), GREEN_OF(color), BLUE_OF(color)};
    unsigned int mixed[3];
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        const float source = (blend == 0u)
                                 ? (float)over[part]
                                 : 255.0f * blended(blend, (float)under[part] / 255.0f, (float)over[part] / 255.0f);
        const float value = ((float)under[part] * (1.0f - alpha)) + (source * alpha) + 0.5f;
        // the mean of two bytes is a byte
        mixed[part] = (unsigned int)arith_clamp_f32(value, 0.0f, 255.0f);
    }
    return FORMATS_RGB(mixed[0], mixed[1], mixed[2]);
}

// the row `y` of cover put from the clip's left, from the changes `share`, which go back to 0
static void row_put(const ScanSink *sink, float *share, int width, int y)
{
    const Raster *const raster = sink->canvas->raster;
    const PdfClip *const clip = sink->clip;
    const unsigned long long row = ((unsigned long long)y * raster->width) + (unsigned int)clip->left;
    const unsigned char *const held = (clip->mask != 0u) ? sink->canvas->mask[clip->mask - 1u] + row : EMBED_NULL;
    float cover = 0.0f;
    for (int x = 0; x < width; x += 1)
    {
        cover += share[x];
        share[x] = 0.0f;
        float part = arith_min_f32(cover / (float)SCAN_LINES, 1.0f);
        part = (held != EMBED_NULL) ? (part * (float)held[x]) / 255.0f : part;
        if (sink->mask != EMBED_NULL)
        {
            // a part is 0 to 1
            sink->mask[row + (unsigned int)x] = (unsigned char)((arith_max_f32(part, 0.0f) * 255.0f) + 0.5f);
            continue;
        }
        if (part < 0.002f)
        {
            continue;
        }
        const PdfPaint *const paint = sink->paint;
        const Color color = (paint->at != EMBED_NULL) ? paint->at(paint->source, clip->left + x, y) : paint->color;
        const float alpha = (part * paint->alpha * (float)ALPHA_OF(color)) / 255.0f;
        Color *const pixel = &raster->pixels[row + (unsigned int)x];
        *pixel = ((alpha > 0.998f) && (paint->blend == 0u)) ? (color | 0xff000000u)
                                                            : color_mixed(*pixel, color, alpha, paint->blend);
    }
    share[width] = 0.0f;
    share[width + 1] = 0.0f;
}

// The `count` edges of `edges` drawn into `sink` by their rule. The rows and the pixels are those of the clip
static void edges_drawn(const ScanEdges *edges, int even, const ScanSink *sink)
{
    PdfDocument *const document = sink->canvas->document;
    const PdfClip *const clip = sink->clip;
    const int width = clip->right - clip->left;
    const int height = clip->bottom - clip->top;
    const unsigned long long count = edges->count;
    const unsigned long long starts_bytes = ((unsigned long long)height + 2ULL) * EMBED_SIZEOF(unsigned int);
    // One cell holds the starts of the rows, the edges by their rows and the active edges. Then come the order of a
    // line, the crossings, and the changes of the cover
    unsigned char *const cell = pdf_taken(document, starts_bytes + (count * 4ULL * EMBED_SIZEOF(unsigned int)) +
                                                        (((unsigned long long)width + 2ULL) * EMBED_SIZEOF(float)));
    if (cell == EMBED_NULL)
    {
        return;
    }
    unsigned int *const starts = (unsigned int *)(void *)cell;
    unsigned int *const by_row = starts + height + 2;
    ScanRows rows = {.edge = edges->edge};
    rows.active = by_row + count;
    rows.order = rows.active + count;
    rows.crossing = (float *)(void *)(rows.order + count);
    rows.share = rows.crossing + count;
    memor.set(&(MemoriaCfg){.dst = starts, .val = 0, .bytes = starts_bytes});
    memor.set(
        &(MemoriaCfg){.dst = rows.share, .val = 0, .bytes = ((unsigned long long)width + 2ULL) * EMBED_SIZEOF(float)});
    // the edges counted by the rows that they start in, then each put in its row's place
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const float top = arith_max_f32(edges->edge[at].top - (float)clip->top, 0.0f);
        // the rows of the clip bound the place
        starts[(unsigned int)top + 2u] += 1u;
    }
    for (int row = 0; row < height; row += 1)
    {
        starts[row + 1] += starts[row];
    }
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const float top = arith_max_f32(edges->edge[at].top - (float)clip->top, 0.0f);
        unsigned int *const place = &starts[(unsigned int)top + 1u];
        // a count of edges in a cell is far inside an unsigned int
        by_row[*place] = (unsigned int)at;
        *place += 1u;
    }
    for (int row = 0; row < height; row += 1)
    {
        const int y = clip->top + row;
        // the edges that ended leave, and those of this row come
        unsigned int stays = 0u;
        for (unsigned int at = 0u; at < rows.actives; at += 1u)
        {
            if (edges->edge[rows.active[at]].bottom > (float)y)
            {
                rows.active[stays] = rows.active[at];
                stays += 1u;
            }
        }
        rows.actives = stays;
        for (unsigned int at = starts[row]; at < starts[row + 1]; at += 1u)
        {
            rows.active[rows.actives] = by_row[at];
            rows.actives += 1u;
        }
        if (rows.actives == 0u)
        {
            if (sink->mask != EMBED_NULL)
            {
                row_put(sink, rows.share, width, y);
            }
            continue;
        }
        for (int line = 0; line < SCAN_LINES; line += 1)
        {
            const float level = (float)y + (((float)line + 0.5f) / (float)SCAN_LINES);
            const unsigned int crossings = row_crossings(&rows, level);
            int turns = 0;
            for (unsigned int at = 0u; at < crossings; at += 1u)
            {
                const int before = even ? (turns & 1) : (turns != 0);
                turns += even ? 1 : edges->edge[rows.order[at]].turn;
                const int after = even ? (turns & 1) : (turns != 0);
                if (before != after)
                {
                    row_changed(rows.share, width, rows.crossing[at] - (float)clip->left, after ? 1.0f : -1.0f);
                }
            }
        }
        row_put(sink, rows.share, width, y);
    }
}

// what gives the edges of a draw: a path, with its pen for a stroke
typedef struct
{
    const PdfPath *path;
    const PdfPen *pen;
    int even;
} ScanShape;

// the shape drawn into `sink`: its edges counted, then put into a cell of that count, then drawn
static void shape_drawn(const ScanShape *shape, const ScanSink *sink)
{
    const PdfClip *const clip = sink->clip;
    PdfDocument *const document = sink->canvas->document;
    if ((clip->left >= clip->right) || (clip->top >= clip->bottom))
    {
        return;
    }
    const unsigned int cells = document->cells;
    ScanEdges edges = {.top = (float)clip->top, .bottom = (float)clip->bottom};
    for (unsigned int run = 0u; run < 2u; run += 1u)
    {
        if (run == 1u)
        {
            if ((edges.count == 0ULL) && (sink->mask == EMBED_NULL))
            {
                return;
            }
            edges.edge =
                (edges.count < 0x40000000ULL) ? pdf_taken(document, edges.count * EMBED_SIZEOF(ScanEdge)) : EMBED_NULL;
            edges.count = 0ULL;
            if (edges.edge == EMBED_NULL)
            {
                return;
            }
        }
        if (shape->pen != EMBED_NULL)
        {
            path_stroke_edges(shape->path, shape->pen, &edges);
        }
        else
        {
            path_edges(shape->path, &edges);
        }
    }
    edges_drawn(&edges, shape->even, sink);
    pdf_let(document, cells);
}

void pdf_path_filled(PdfCanvas *canvas, const PdfPath *path, int even, const PdfClip *clip, const PdfPaint *paint)
{
    shape_drawn(&(ScanShape){.path = path, .even = even}, &(ScanSink){.canvas = canvas, .clip = clip, .paint = paint});
}

// the pen `pen` as a stroke draws it
static PdfPen pen_drawn(const PdfPen *pen)
{
    PdfPen drawn = *pen;
    float whole = 0.0f;
    for (unsigned int dash = 0u; dash < drawn.dashes; dash += 1u)
    {
        whole += drawn.dash[dash];
    }
    const float scale =
        arith_root_f32(arith_abs_f32((drawn.matrix[0] * drawn.matrix[3]) - (drawn.matrix[1] * drawn.matrix[2])));
    // a line of no width is the thinnest that shows, and dashes far below a pixel draw as a line
    drawn.width = ((drawn.width * scale) < 0.05f) ? 1.0f / arith_max_f32(scale, 0.0001f) : drawn.width;
    drawn.dashes = ((whole * scale) < 0.1f) ? 0u : drawn.dashes;
    return drawn;
}

void pdf_path_stroked(PdfCanvas *canvas, const PdfPath *path, const PdfPen *pen, const PdfClip *clip,
                      const PdfPaint *paint)
{
    const PdfPen drawn = pen_drawn(pen);
    shape_drawn(&(ScanShape){.path = path, .pen = &drawn}, &(ScanSink){.canvas = canvas, .clip = clip, .paint = paint});
}

// ---- the clips ----

// Whether `path` is one box with its sides along the pixels, whose sides go into `box` as left, top, right and bottom
static int path_box(const PdfPath *path, float *box)
{
    if ((path->points < 4u) || (path->points > 5u) || (path->steps < 4u) || (path->step[0] != PDF_MOVE))
    {
        return 0;
    }
    for (unsigned int step = 1u; step < path->steps; step += 1u)
    {
        if ((path->step[step] != PDF_LINE) && ((path->step[step] != PDF_CLOSE) || (step + 1u != path->steps)))
        {
            return 0;
        }
    }
    const float (*const point)[2] = (const float (*)[2])path->point;
    if ((path->points == 5u) && ((point[4][0] != point[0][0]) || (point[4][1] != point[0][1])))
    {
        return 0;
    }
    const int level = (point[0][1] == point[1][1]) && (point[1][0] == point[2][0]) && (point[2][1] == point[3][1]) &&
                      (point[3][0] == point[0][0]);
    const int upright = (point[0][0] == point[1][0]) && (point[1][1] == point[2][1]) && (point[2][0] == point[3][0]) &&
                        (point[3][1] == point[0][1]);
    box[0] = arith_min_f32(point[0][0], point[2][0]);
    box[1] = arith_min_f32(point[0][1], point[2][1]);
    box[2] = arith_max_f32(point[0][0], point[2][0]);
    box[3] = arith_max_f32(point[0][1], point[2][1]);
    return level || upright;
}

// The cover of `shape` put into the next mask of `clip`. Each mask holds the one before it, thus the next free one
// comes after the mask of the clip
static void shape_masked(PdfCanvas *canvas, const ScanShape *shape, PdfClip *clip)
{
    const unsigned int masks = clip->mask;
    if ((clip->left >= clip->right) || (clip->top >= clip->bottom) || (masks >= PDF_MASKS))
    {
        return;
    }
    if (canvas->mask[masks] == EMBED_NULL)
    {
        canvas->mask[masks] =
            pdf_taken(canvas->document, (unsigned long long)canvas->raster->width * canvas->raster->height);
        // the mask serves each clip at its depth, thus it stays to the end of the document
        pdf_stays(canvas->document);
    }
    if (canvas->mask[masks] == EMBED_NULL)
    {
        return;
    }
    shape_drawn(shape, &(ScanSink){.canvas = canvas, .clip = clip, .mask = canvas->mask[masks]});
    clip->mask = masks + 1u;
}

void pdf_path_stroke_clipped(PdfCanvas *canvas, const PdfPath *path, const PdfPen *pen, PdfClip *clip)
{
    const PdfPen drawn = pen_drawn(pen);
    shape_masked(canvas, &(ScanShape){.path = path, .pen = &drawn}, clip);
}

void pdf_path_clipped(PdfCanvas *canvas, const PdfPath *path, int even, PdfClip *clip)
{
    float box[4] = {0.0f};
    if (path->points == 0u)
    {
        // a clip to no path leaves nothing
        clip->right = clip->left;
        return;
    }
    const int boxed = path_box(path, box);
    if (!boxed)
    {
        box[0] = box[2] = path->point[0][0];
        box[1] = box[3] = path->point[0][1];
        for (unsigned int at = 1u; at < path->points; at += 1u)
        {
            box[0] = arith_min_f32(box[0], path->point[at][0]);
            box[1] = arith_min_f32(box[1], path->point[at][1]);
            box[2] = arith_max_f32(box[2], path->point[at][0]);
            box[3] = arith_max_f32(box[3], path->point[at][1]);
        }
    }
    // the clamp keeps each side in the clip, and the pixels that a side cuts stay in it
    const float left = arith_clamp_f32(box[0], (float)clip->left, (float)clip->right);
    const float top = arith_clamp_f32(box[1], (float)clip->top, (float)clip->bottom);
    const float right = arith_clamp_f32(box[2], (float)clip->left, (float)clip->right);
    const float bottom = arith_clamp_f32(box[3], (float)clip->top, (float)clip->bottom);
    clip->left = (int)(left + 0.01f);
    clip->top = (int)(top + 0.01f);
    clip->right = (int)arith_ceil_f32(right - 0.01f);
    clip->bottom = (int)arith_ceil_f32(bottom - 0.01f);
    if (!boxed)
    {
        shape_masked(canvas, &(ScanShape){.path = path, .even = even}, clip);
    }
}
