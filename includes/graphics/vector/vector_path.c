// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vector_path.c: the read of a path of the path language of SVG onto an outline, and the transform of an outline. Each
// command goes with the numbers after it, and more numbers repeat the command. The pairs after a move are lines. A
// close is a line back to where the contour began. A curve cuts into lines a step apart, as the icons of the window
// cut it. A quadratic curve is the cubic curve with the same shape
#include "../../base/arith/arith.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "vector.h"

// the bytes between two numbers, and the bytes that begin a number
static const char s_between[] = " ,\t\r\n";
static const char s_number_first[] = "+-.0123456789";

// the half turn, in radians
#define PATH_PI 3.14159265f

// The state of one read. The outline, its vertices with their room and count, the pixels of a unit, and the text left.
// The pen, and the place where its contour began. Whether a contour is open, the control point of the last cubic and of
// the last quadratic curve, and the answer so far
typedef struct
{
    VectorOutline *outline;
    unsigned int *vertices;
    unsigned int vertices_room;
    unsigned int vertices_count;
    float pixels;
    const char *at;
    const char *end;
    float x;
    float y;
    float start_x;
    float start_y;
    int open;
    float cubic_x;
    float cubic_y;
    int has_cubic;
    float quadratic_x;
    float quadratic_y;
    int has_quadratic;
    unsigned int answer;
} PathRead;

typedef struct
{
    PathRead *read;
    const PathRead *read_only;
    float x;
    float y;
    float x1;
    float y1;
    float x2;
    float y2;
    float ux;
    float uy;
    float vx;
    float vy;
    float rx;
    float ry;
    float turn;
    int large;
    int sweep;
    float *values;
    unsigned int count;
    char command;
} PathCtx;

// a point at x, y put at the end of the open contour, VECTOR_FULL into the answer where the points have no room
EMBED_INLINE void path_point(const PathCtx *args)
{
    VectorOutline *const outline = args->read->outline;
    if (outline->points_count >= outline->points_room)
    {
        args->read->answer = VECTOR_FULL;
        return;
    }
    outline->points[outline->points_count].x = args->x;
    outline->points[outline->points_count].y = args->y;
    outline->points_count += 1u;
    outline->ends[outline->contours_count - 1u] = outline->points_count;
}

// A contour begun at x, y, with the pen there. A contour of one point that nothing drew from gives its place to the
// new one. VECTOR_FULL goes into the answer where the contours have no room
EMBED_INLINE void path_begun(const PathCtx *args)
{
    PathRead *const read = args->read;
    VectorOutline *const outline = read->outline;
    // the place of the first point of the last contour
    const unsigned int first = (outline->contours_count > 1u) ? outline->ends[outline->contours_count - 2u] : 0u;
    const int lone = read->open && (outline->contours_count != 0u) &&
                     ((outline->ends[outline->contours_count - 1u] - first) == 1u) &&
                     (outline->closed[outline->contours_count - 1u] == 0u);
    if (lone)
    {
        outline->points_count -= 1u;
    }
    else if (outline->contours_count >= outline->contours_room)
    {
        read->answer = VECTOR_FULL;
        return;
    }
    else
    {
        outline->contours_count += 1u;
        outline->closed[outline->contours_count - 1u] = 0u;
    }
    outline->ends[outline->contours_count - 1u] = outline->points_count;
    read->open = 1;
    read->x = args->x;
    read->y = args->y;
    read->start_x = args->x;
    read->start_y = args->y;
    EMBED_CALL(path_point, PathCtx, .read = read, .x = args->x, .y = args->y);
}

// a line from the pen to x, y, with the pen at its end. A line after a close begins its contour where the close ended
EMBED_INLINE void path_line(const PathCtx *args)
{
    PathRead *const read = args->read;
    if (!read->open)
    {
        EMBED_CALL(path_begun, PathCtx, .read = read, .x = read->start_x, .y = read->start_y);
    }
    EMBED_CALL(path_point, PathCtx, .read = read, .x = args->x, .y = args->y);
    read->x = args->x;
    read->y = args->y;
}

// the contour closed: a line back to where it began, where the pen is not there already, and the contour marked closed
EMBED_INLINE void path_close(const PathCtx *args)
{
    PathRead *const read = args->read;
    if (!read->open)
    {
        return;
    }
    if ((read->x != read->start_x) || (read->y != read->start_y))
    {
        EMBED_CALL(path_point, PathCtx, .read = read, .x = read->start_x, .y = read->start_y);
    }
    read->outline->closed[read->outline->contours_count - 1u] = 1u;
    read->open = 0;
    read->x = read->start_x;
    read->y = read->start_y;
}

// A cubic curve from the pen through its control points x1, y1 and x2, y2 to x, y, as lines between points along it.
// The count of the lines keeps them inside VECTOR_FLAT pixels of the curve. The square of it is 3 / 4 of the greatest
// second difference of the points over that distance, as the bound of Wang has it
EMBED_INLINE void path_cubic(const PathCtx *args)
{
    PathRead *const read = args->read;
    const float x0 = read->x;
    const float y0 = read->y;
    const float bend =
        read->pixels *
        arith_max_f32(arith_hypot_f32(x0 - (2.0f * args->x1) + args->x2, y0 - (2.0f * args->y1) + args->y2),
                      arith_hypot_f32(args->x1 - (2.0f * args->x2) + args->x, args->y1 - (2.0f * args->y2) + args->y));
    // the points along a curve are far fewer than an unsigned int counts
    unsigned int steps = (unsigned int)arith_ceil_f32(arith_root_f32(0.75f * bend / VECTOR_FLAT));
    steps = (steps < 1u) ? 1u : steps;
    for (unsigned int step = 1u; (step <= steps) && (read->answer == VECTOR_READ); step += 1u)
    {
        const float along = (float)step / (float)steps;
        const float rest = 1.0f - along;
        const float weight_0 = rest * rest * rest;
        const float weight_1 = 3.0f * rest * rest * along;
        const float weight_2 = 3.0f * rest * along * along;
        const float weight_3 = along * along * along;
        EMBED_CALL(path_line, PathCtx, .read = read,
                   .x = (weight_0 * x0) + (weight_1 * args->x1) + (weight_2 * args->x2) + (weight_3 * args->x),
                   .y = (weight_0 * y0) + (weight_1 * args->y1) + (weight_2 * args->y2) + (weight_3 * args->y));
    }
    read->cubic_x = args->x2;
    read->cubic_y = args->y2;
    read->has_cubic = 1;
}

// A quadratic curve from the pen through its control point x1, y1 to x, y. It is the cubic curve whose control points
// lie two thirds of the way from each end to x1, y1
EMBED_INLINE void path_quadratic(const PathCtx *args)
{
    PathRead *const read = args->read;
    const float x0 = read->x;
    const float y0 = read->y;
    EMBED_CALL(path_cubic, PathCtx, .read = read, .x1 = x0 + ((2.0f / 3.0f) * (args->x1 - x0)),
               .y1 = y0 + ((2.0f / 3.0f) * (args->y1 - y0)), .x2 = args->x + ((2.0f / 3.0f) * (args->x1 - args->x)),
               .y2 = args->y + ((2.0f / 3.0f) * (args->y1 - args->y)), .x = args->x, .y = args->y);
    read->has_cubic = 0;
    read->quadratic_x = args->x1;
    read->quadratic_y = args->y1;
    read->has_quadratic = 1;
}

// the angle from the vector ux, uy to vx, vy, with its sign
EMBED_INLINE float path_angle(const PathCtx *args)
{
    const float dot = (args->ux * args->vx) + (args->uy * args->vy);
    const float lengths = arith_hypot_f32(args->ux, args->uy) * arith_hypot_f32(args->vx, args->vy);
    const float ratio = (lengths > 0.0f) ? dot / lengths : 1.0f;
    const float clamped = arith_min_f32(arith_max_f32(ratio, -1.0f), 1.0f);
    const float angle = arith_acos_f32(clamped);
    return (((args->ux * args->vy) - (args->uy * args->vx)) < 0.0f) ? -angle : angle;
}

// An elliptical arc from the pen to x, y, with radii rx, ry turned by `turn` degrees. Where `large` is 1, it is the
// larger arc. Where `sweep` is 1, it is the arc that sweeps clockwise. The read finds its center from its ends, as
// appendix B.2.4 of SVG 1.1 gives it, and walks the arc in steps
EMBED_INLINE void path_arc(const PathCtx *args)
{
    PathRead *const read = args->read;
    const float x1 = read->x;
    const float y1 = read->y;
    if ((args->rx == 0.0f) || (args->ry == 0.0f) || ((x1 == args->x) && (y1 == args->y)))
    {
        EMBED_CALL(path_line, PathCtx, .read = read, .x = args->x, .y = args->y);
        return;
    }
    const float radians = args->turn * PATH_PI / 180.0f;
    const float cos_turn = arith_cos_f32(radians);
    const float sin_turn = arith_sin_f32(radians);
    const float half_x = (x1 - args->x) / 2.0f;
    const float half_y = (y1 - args->y) / 2.0f;
    const float x1_turned = (cos_turn * half_x) + (sin_turn * half_y);
    const float y1_turned = (-sin_turn * half_x) + (cos_turn * half_y);
    float radius_x = arith_abs_f32(args->rx);
    float radius_y = arith_abs_f32(args->ry);
    const float lambda =
        ((x1_turned * x1_turned) / (radius_x * radius_x)) + ((y1_turned * y1_turned) / (radius_y * radius_y));
    if (lambda > 1.0f)
    {
        radius_x *= arith_root_f32(lambda);
        radius_y *= arith_root_f32(lambda);
    }
    const float x_sq = radius_x * radius_x;
    const float y_sq = radius_y * radius_y;
    const float numerator = (x_sq * y_sq) - (x_sq * y1_turned * y1_turned) - (y_sq * x1_turned * x1_turned);
    const float denominator = (x_sq * y1_turned * y1_turned) + (y_sq * x1_turned * x1_turned);
    const float ratio = (denominator > 0.0f) ? numerator / denominator : 0.0f;
    const float root = arith_root_f32((ratio < 0.0f) ? 0.0f : ratio);
    const float coefficient = (args->large != args->sweep) ? root : -root;
    const float centre_x_turned = coefficient * radius_x * y1_turned / radius_y;
    const float centre_y_turned = -coefficient * radius_y * x1_turned / radius_x;
    const float centre_x = (cos_turn * centre_x_turned) - (sin_turn * centre_y_turned) + ((x1 + args->x) / 2.0f);
    const float centre_y = (sin_turn * centre_x_turned) + (cos_turn * centre_y_turned) + ((y1 + args->y) / 2.0f);
    const float from_x = (x1_turned - centre_x_turned) / radius_x;
    const float from_y = (y1_turned - centre_y_turned) / radius_y;
    const float to_x = (-x1_turned - centre_x_turned) / radius_x;
    const float to_y = (-y1_turned - centre_y_turned) / radius_y;
    const float start = EMBED_CALL(path_angle, PathCtx, .ux = 1.0f, .uy = 0.0f, .vx = from_x, .vy = from_y);
    float sweep_angle = EMBED_CALL(path_angle, PathCtx, .ux = from_x, .uy = from_y, .vx = to_x, .vy = to_y);
    if (!args->sweep && (sweep_angle > 0.0f))
    {
        sweep_angle -= 2.0f * PATH_PI;
    }
    else if (args->sweep && (sweep_angle < 0.0f))
    {
        sweep_angle += 2.0f * PATH_PI;
    }
    const float longer = (radius_x > radius_y) ? radius_x : radius_y;
    unsigned int steps = vector_arc_steps(arith_abs_f32(sweep_angle), longer * read->pixels);
    steps = (steps < 4u) ? 4u : steps;
    for (unsigned int step = 1u; (step <= steps) && (read->answer == VECTOR_READ); step += 1u)
    {
        const float angle = start + (sweep_angle * (float)step / (float)steps);
        const float ellipse_x = radius_x * arith_cos_f32(angle);
        const float ellipse_y = radius_y * arith_sin_f32(angle);
        EMBED_CALL(path_line, PathCtx, .read = read, .x = (cos_turn * ellipse_x) - (sin_turn * ellipse_y) + centre_x,
                   .y = (sin_turn * ellipse_x) + (cos_turn * ellipse_y) + centre_y);
    }
    read->x = args->x;
    read->y = args->y;
}

// The read past the bytes between two numbers. The answer is the byte after them, or 0 at the end of the path
EMBED_INLINE char path_next(const PathCtx *args)
{
    PathRead *const read = args->read;
    // the bytes left are far fewer than an embed_word counts, and the span stays inside them
    read->at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = read->at, .cap = (embed_word)(read->end - read->at),
                           .other = s_between);
    return (read->at < read->end) ? *read->at : '\0';
}

// `count` numbers read into `values`. An arc flag is one byte, `0` or `1`, and `command` A names the places of its two
// flags. The answer is 1, or 0 where a number is not there
EMBED_INLINE int path_numbers(const PathCtx *args)
{
    PathRead *const read = args->read;
    for (unsigned int each = 0u; each < args->count; each += 1u)
    {
        const char first = EMBED_CALL(path_next, PathCtx, .read = read);
        // Explicit cast reads the byte as its code point
        if ((first == '\0') ||
            (EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_number_first, .cap = EMBED_SIZEOF(s_number_first) - 1u,
                        .byte = (embed_u8)first) == EMBED_NULL))
        {
            return 0;
        }
        if ((args->command == 'A') && ((each == 3u) || (each == 4u)))
        {
            if ((first != '0') && (first != '1'))
            {
                return 0;
            }
            args->values[each] = (first == '1') ? 1.0f : 0.0f;
            read->at += 1;
            continue;
        }
        const char *after = EMBED_NULL;
        // a number of a path is far inside what a float holds
        args->values[each] = (float)EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = read->at, .end = &after);
        if ((after == read->at) || (after > read->end))
        {
            return 0;
        }
        read->at = after;
    }
    return 1;
}

// One part of the path drawn by its command with the numbers after it. The answer is 1, or 0 where the numbers are not
// there or the path language has no such command
EMBED_INLINE int path_command(const PathCtx *args)
{
    PathRead *const read = args->read;
    // Explicit casts read the command as its code point, and the folded byte back as a command
    const int relative = EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_LOWER, .byte = (embed_u8)args->command);
    const char upper = (char)EMBED_CALL(ascii.upper, AsciiCfg, .byte = (embed_u8)args->command);
    const float base_x = relative ? read->x : 0.0f;
    const float base_y = relative ? read->y : 0.0f;
    // the numbers of each command, in the order of the bytes of "ACHLMQSTV"
    static const char s_commands[] = "ACHLMQSTV";
    static const unsigned int s_counts[9] = {7u, 6u, 1u, 2u, 2u, 4u, 4u, 2u, 1u};
    // Explicit cast reads the command as its code point
    const char *const named = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = s_commands,
                                         .cap = EMBED_SIZEOF(s_commands) - 1u, .byte = (embed_u8)upper);
    if (named == EMBED_NULL)
    {
        return 0;
    }
    float values[7] = {0.0f};
    if (!EMBED_CALL(path_numbers, PathCtx, .read = read, .values = values, .count = s_counts[named - s_commands],
                    .command = upper))
    {
        return 0;
    }
    if ((upper != 'M') && !read->open && (read->outline->contours_count == 0u))
    {
        return 0;
    }
    const int was_cubic = read->has_cubic;
    const int was_quadratic = read->has_quadratic;
    read->has_cubic = 0;
    read->has_quadratic = 0;
    if (upper == 'M')
    {
        EMBED_CALL(path_begun, PathCtx, .read = read, .x = base_x + values[0], .y = base_y + values[1]);
    }
    else if (upper == 'L')
    {
        EMBED_CALL(path_line, PathCtx, .read = read, .x = base_x + values[0], .y = base_y + values[1]);
    }
    else if (upper == 'H')
    {
        EMBED_CALL(path_line, PathCtx, .read = read, .x = base_x + values[0], .y = read->y);
    }
    else if (upper == 'V')
    {
        EMBED_CALL(path_line, PathCtx, .read = read, .x = read->x, .y = base_y + values[0]);
    }
    else if (upper == 'C')
    {
        EMBED_CALL(path_cubic, PathCtx, .read = read, .x1 = base_x + values[0], .y1 = base_y + values[1],
                   .x2 = base_x + values[2], .y2 = base_y + values[3], .x = base_x + values[4],
                   .y = base_y + values[5]);
    }
    else if (upper == 'S')
    {
        EMBED_CALL(path_cubic, PathCtx, .read = read, .x1 = was_cubic ? (2.0f * read->x) - read->cubic_x : read->x,
                   .y1 = was_cubic ? (2.0f * read->y) - read->cubic_y : read->y, .x2 = base_x + values[0],
                   .y2 = base_y + values[1], .x = base_x + values[2], .y = base_y + values[3]);
    }
    else if (upper == 'Q')
    {
        EMBED_CALL(path_quadratic, PathCtx, .read = read, .x1 = base_x + values[0], .y1 = base_y + values[1],
                   .x = base_x + values[2], .y = base_y + values[3]);
    }
    else if (upper == 'T')
    {
        EMBED_CALL(path_quadratic, PathCtx, .read = read,
                   .x1 = was_quadratic ? (2.0f * read->x) - read->quadratic_x : read->x,
                   .y1 = was_quadratic ? (2.0f * read->y) - read->quadratic_y : read->y, .x = base_x + values[0],
                   .y = base_y + values[1]);
    }
    else
    {
        EMBED_CALL(path_arc, PathCtx, .read = read, .rx = values[0], .ry = values[1], .turn = values[2],
                   .large = values[3] != 0.0f, .sweep = values[4] != 0.0f, .x = base_x + values[5],
                   .y = base_y + values[6]);
    }
    return 1;
}

// The last point of the outline kept as a vertex, where the read keeps vertices. `moved` is 1 for a move. A move that
// takes the place of a lone point takes the place of its vertex. VECTOR_FULL goes into the answer where the vertices
// have no room
static void path_vertex(PathRead *read, unsigned int moved, unsigned int before)
{
    const unsigned int count = read->outline->points_count;
    if ((read->vertices == EMBED_NULL) || (count == 0u) || (read->answer != VECTOR_READ))
    {
        return;
    }
    // a move that takes the place of a lone point leaves the count of the points as it was
    const unsigned int replaced = (moved == 1u) && (count == before) && (read->vertices_count != 0u) &&
                                  (read->vertices[read->vertices_count - 1u] == (count - 1u));
    if ((replaced == 0u) && (read->vertices_count >= read->vertices_room))
    {
        read->answer = VECTOR_FULL;
        return;
    }
    read->vertices_count -= replaced;
    read->vertices[read->vertices_count] = count - 1u;
    read->vertices_count += 1u;
}

unsigned int vector_path_read(const VectorCfg *args)
{
    PathRead read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .val = 0, .bytes = EMBED_SIZEOF(read));
    read.outline = args->outline;
    read.vertices = args->vertices;
    read.vertices_room = args->vertices_room;
    read.pixels = args->pixels;
    read.at = args->text;
    read.end = args->text + args->length;
    read.answer = VECTOR_READ;
    char command = '\0';
    unsigned int ended = 0u;
    while ((read.answer == VECTOR_READ) && (ended == 0u))
    {
        const char next = EMBED_CALL(path_next, PathCtx, .read = &read);
        ended = next == '\0';
        if (ended != 0u)
        {
            continue;
        }
        const unsigned int before = read.outline->points_count;
        // Explicit cast reads the byte as its code point
        if (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_ALPHA, .byte = (embed_u8)next))
        {
            command = next;
            read.at += 1;
            if ((command == 'Z') || (command == 'z'))
            {
                const int was_open = read.open;
                EMBED_CALL(path_close, PathCtx, .read = &read);
                if (was_open)
                {
                    path_vertex(&read, 0u, before);
                }
                read.has_cubic = 0;
                read.has_quadratic = 0;
                command = '\0';
                continue;
            }
        }
        if ((command == '\0') || !EMBED_CALL(path_command, PathCtx, .read = &read, .command = command))
        {
            read.answer = (read.answer == VECTOR_READ) ? VECTOR_SYNTAX : read.answer;
            break;
        }
        path_vertex(&read, ((command == 'M') || (command == 'm')) ? 1u : 0u, before);
        // the pairs after a move are lines, relative where the move was
        command = (command == 'M') ? 'L' : ((command == 'm') ? 'l' : command);
    }
    if (args->vertices_out != EMBED_NULL)
    {
        *args->vertices_out = read.vertices_count;
    }
    return read.answer;
}

void vector_outline_transform(const VectorCfg *args)
{
    const VectorTransform *const transform = &args->transform;
    VectorOutline *const outline = args->outline;
    for (unsigned int at = 0u; at < outline->points_count; at += 1u)
    {
        const float x = outline->points[at].x;
        const float y = outline->points[at].y;
        outline->points[at].x = (transform->scale_x * x) + (transform->skew_x * y) + transform->move_x;
        outline->points[at].y = (transform->skew_y * x) + (transform->scale_y * y) + transform->move_y;
    }
}
