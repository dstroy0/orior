// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// font_outline.c: a glyph's outline read from glyf in font units, with its quadratic curves and the matrix of each
// glyph that it places. The inverse-mapped rasterizer (font_inverse.h) draws the outline as the glyph's mask
#include "../../base/arith/arith.h"
#include "font.h"
#include "font_inverse.h"
#include "memoria_operor/memoria_operor.h"

_Static_assert(FONT_OUTLINE_MATRICES <= FONT_INVERSE_MATRICES,
               "the rasterizer holds the inverse of each matrix of an outline");
_Static_assert(FONT_OUTLINE_MATRICES <= 256u, "a byte names the matrix of a contour");

typedef struct
{
    FontContours *out;
    const float *matrix;
    float x;
    float y;
    unsigned char off_curve;
    const float *from;
    const float *control;
    const float *to;
    const Font *font;
    unsigned long long at;
    unsigned int depth;
    unsigned char *flags;
    unsigned int points;
    float *xs;
    float *ys;
    unsigned int start;
    unsigned int end;
    unsigned int place;
} FontOutlineCtx;
// a point put after the outline's in font units, the control of a curve where `off_curve` is 1
EMBED_INLINE void outline_point(const FontOutlineCtx *args)
{
    if (args->out->points >= FONT_OUTLINE_POINTS)
    {
        return;
    }
    args->out->x[args->out->points] = args->x;
    args->out->y[args->out->points] = args->y;
    args->out->control[args->out->points] = args->off_curve;
    args->out->points += 1u;
}

// a quadratic curve to `to`: its control point, then its end on the outline
EMBED_INLINE void outline_curve(const FontOutlineCtx *args)
{
    EMBED_CALL(outline_point, FontOutlineCtx, .out = args->out, .x = args->control[0], .y = args->control[1],
               .off_curve = 1u);
    EMBED_CALL(outline_point, FontOutlineCtx, .out = args->out, .x = args->to[0], .y = args->to[1]);
}

// A glyph made of other glyphs: each part outlined with its own matrix after the one given
EMBED_INLINE void outline_composite(const FontOutlineCtx *args)
{
    const Font *font = args->font;
    unsigned long long at = args->at;
    const float *matrix = args->matrix;
    unsigned int depth = args->depth;
    FontContours *out = args->out;
    if (depth > 6u)
    {
        return;
    }
    unsigned long long part = at + 10u;
    for (;;)
    {
        const unsigned int flags = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = part);
        const unsigned int child = EMBED_CALL(font_at.u16, FontAtCfg, .font = font, .at = part + 2u);
        part += 4u;
        float dx = 0.0f;
        float dy = 0.0f;
        if ((flags & 1u) != 0u)
        {
            dx = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part);
            dy = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part + 2u);
            part += 4u;
        }
        else
        {
            // each byte read as the signed byte it is
            dx = (float)((part < font->size) ? (signed char)font->data[part] : 0);
            dy = (float)(((part + 1u) < font->size) ? (signed char)font->data[part + 1u] : 0);
            part += 2u;
        }
        float a = 1.0f;
        float b = 0.0f;
        float c = 0.0f;
        float d = 1.0f;
        if ((flags & 0x8u) != 0u)
        {
            a = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part) / 16384.0f;
            d = a;
            part += 2u;
        }
        else if ((flags & 0x40u) != 0u)
        {
            a = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part) / 16384.0f;
            d = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part + 2u) / 16384.0f;
            part += 4u;
        }
        else if ((flags & 0x80u) != 0u)
        {
            a = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part) / 16384.0f;
            b = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part + 2u) / 16384.0f;
            c = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part + 4u) / 16384.0f;
            d = (float)EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = part + 6u) / 16384.0f;
            part += 8u;
        }
        const float child_matrix[6] = {(matrix[0] * a) + (matrix[2] * b),
                                       (matrix[1] * a) + (matrix[3] * b),
                                       (matrix[0] * c) + (matrix[2] * d),
                                       (matrix[1] * c) + (matrix[3] * d),
                                       (matrix[0] * dx) + (matrix[2] * dy) + matrix[4],
                                       (matrix[1] * dx) + (matrix[3] * dy) + matrix[5]};
        EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = font, .glyph = child, .matrix = child_matrix,
                   .depth = depth + 1u, .out = out);
        if ((flags & 0x20u) == 0u)
        {
            return;
        }
    }
}

// the flags of a simple glyph's `points` points read from `at` into `flags`, a flag's repeats with it: where its
// coordinates start
EMBED_INLINE unsigned long long outline_flags_read(const FontOutlineCtx *args)
{
    const Font *font = args->font;
    unsigned long long cursor = args->at;
    unsigned int flag_count = 0u;
    while (flag_count < args->points)
    {
        const unsigned char flag = (cursor < font->size) ? font->data[cursor] : 0u;
        cursor += 1ULL;
        args->flags[flag_count] = flag;
        flag_count += 1u;
        if ((flag & 8u) == 0u)
        {
            continue;
        }
        const unsigned int repeats = (cursor < font->size) ? font->data[cursor] : 0u;
        cursor += 1ULL;
        // the flag repeated, as many times as the outline has points left for
        const unsigned int room = args->points - flag_count;
        const unsigned int each = (repeats < room) ? repeats : room;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->flags + flag_count, .val = flag, .bytes = each);
        flag_count += each;
    }
    return cursor;
}

// the x's of the points of a simple glyph read from `at`, then the y's. A short one is a byte, with its sign from the
// flag. Else it is a word, or the one before where the flag gives the same
EMBED_INLINE void outline_coords_read(const FontOutlineCtx *args)
{
    const Font *font = args->font;
    unsigned long long cursor = args->at;
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const unsigned char short_flag = (axis == 0u) ? 0x02u : 0x04u;
        const unsigned char same_flag = (axis == 0u) ? 0x10u : 0x20u;
        float *const values = (axis == 0u) ? args->xs : args->ys;
        int value = 0;
        for (unsigned int index = 0u; index < args->points; index += 1u)
        {
            const unsigned char flag = args->flags[index];
            if ((flag & short_flag) != 0u)
            {
                const int delta = (cursor < font->size) ? font->data[cursor] : 0;
                cursor += 1ULL;
                value += ((flag & same_flag) != 0u) ? delta : -delta;
            }
            else if ((flag & same_flag) == 0u)
            {
                value += EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = cursor);
                cursor += 2ULL;
            }
            values[index] = (float)value;
        }
    }
}

// the contour of the points from `start` to `end` put after the outline's, with its curves, placed by the matrix
// `place`. It starts at a point on the outline: the first that is, or the middle of the first two
EMBED_INLINE void outline_contour(const FontOutlineCtx *args)
{
    const unsigned int start = args->start;
    const unsigned int ring = args->end - start + 1u;
    unsigned int first_on = 0u;
    while ((first_on < ring) && ((args->flags[start + first_on] & 1u) == 0u))
    {
        first_on += 1u;
    }
    const unsigned int second = start + ((ring > 1u) ? 1u : 0u);
    const float *const xs = args->xs;
    const float *const ys = args->ys;
    const float begin[2] = {(first_on < ring) ? xs[start + first_on] : ((xs[start] + xs[second]) / 2.0f),
                            (first_on < ring) ? ys[start + first_on] : ((ys[start] + ys[second]) / 2.0f)};
    const unsigned int shift = (first_on < ring) ? first_on : 0u;
    EMBED_CALL(outline_point, FontOutlineCtx, .out = args->out, .x = begin[0], .y = begin[1]);
    int controlled = 0;
    float control[2] = {0.0f, 0.0f};
    float pen[2] = {begin[0], begin[1]};
    for (unsigned int step = 1u; step <= ring; step += 1u)
    {
        const unsigned int index = start + ((shift + step) % ring);
        const float point[2] = {xs[index], ys[index]};
        const int on_curve = (args->flags[index] & 1u) != 0u;
        if (on_curve && controlled)
        {
            EMBED_CALL(outline_curve, FontOutlineCtx, .out = args->out, .from = pen, .control = control, .to = point);
        }
        else if (on_curve)
        {
            EMBED_CALL(outline_point, FontOutlineCtx, .out = args->out, .x = point[0], .y = point[1]);
        }
        else if (controlled)
        {
            const float middle[2] = {(control[0] + point[0]) / 2.0f, (control[1] + point[1]) / 2.0f};
            EMBED_CALL(outline_curve, FontOutlineCtx, .out = args->out, .from = pen, .control = control, .to = middle);
            pen[0] = middle[0];
            pen[1] = middle[1];
        }
        pen[0] = on_curve ? point[0] : pen[0];
        pen[1] = on_curve ? point[1] : pen[1];
        control[0] = on_curve ? control[0] : point[0];
        control[1] = on_curve ? control[1] : point[1];
        controlled = !on_curve;
    }
    if (controlled)
    {
        EMBED_CALL(outline_curve, FontOutlineCtx, .out = args->out, .from = pen, .control = control, .to = begin);
    }
    if (args->out->contours < FONT_OUTLINE_CONTOURS)
    {
        args->out->end[args->out->contours] = args->out->points;
        // the place is below FONT_OUTLINE_MATRICES, inside a byte
        args->out->placed[args->out->contours] = (unsigned char)args->place;
        args->out->contours += 1u;
    }
}

void font_outline(const FontGlyphMatrixCfg *args)
{
    static unsigned int s_ends[FONT_OUTLINE_CONTOURS];
    static unsigned char s_flags[FONT_OUTLINE_POINTS];
    static float s_xs[FONT_OUTLINE_POINTS];
    static float s_ys[FONT_OUTLINE_POINTS];
    unsigned long long at = 0ULL;
    unsigned long long to = 0ULL;
    if (!EMBED_CALL(font_glyph_table.glyph_range, FontGlyphCfg, .font = args->font, .glyph = args->glyph, .from = &at,
                    .to = &to))
    {
        return;
    }
    const int contours = EMBED_CALL(font_at.i16, FontAtCfg, .font = args->font, .at = at);
    if (contours < 0)
    {
        EMBED_CALL(outline_composite, FontOutlineCtx, .font = args->font, .at = at, .matrix = args->matrix,
                   .depth = args->depth, .out = args->out);
        return;
    }
    // the contours' count is not negative here
    const unsigned int count =
        ((unsigned int)contours < FONT_OUTLINE_CONTOURS) ? (unsigned int)contours : FONT_OUTLINE_CONTOURS;
    for (unsigned int index = 0u; index < count; index += 1u)
    {
        s_ends[index] = EMBED_CALL(font_at.u16, FontAtCfg, .font = args->font, .at = at + 10u + (index * 2ULL));
    }
    const unsigned int points = (count != 0u) ? (s_ends[count - 1u] + 1u) : 0u;
    FontContours *const out = args->out;
    if ((points > FONT_OUTLINE_POINTS) || (out->matrices >= FONT_OUTLINE_MATRICES))
    {
        return;
    }
    const unsigned int place = out->matrices;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out->matrix[place], .src = args->matrix,
               .bytes = EMBED_SIZEOF(out->matrix[0]));
    out->matrices += 1u;
    const unsigned int instructions =
        EMBED_CALL(font_at.u16, FontAtCfg, .font = args->font, .at = at + 10u + (count * 2ULL));
    const unsigned long long coords =
        EMBED_CALL(outline_flags_read, FontOutlineCtx, .font = args->font,
                   .at = at + 12u + (count * 2ULL) + instructions, .flags = s_flags, .points = points);
    EMBED_CALL(outline_coords_read, FontOutlineCtx, .font = args->font, .at = coords, .flags = s_flags,
               .points = points, .xs = s_xs, .ys = s_ys);
    unsigned int start = 0u;
    for (unsigned int contour = 0u; contour < count; contour += 1u)
    {
        const unsigned int end = s_ends[contour];
        if ((end < start) || (end >= points))
        {
            break;
        }
        EMBED_CALL(outline_contour, FontOutlineCtx, .out = out, .flags = s_flags, .xs = s_xs, .ys = s_ys,
                   .start = start, .end = end, .place = place);
        start = end + 1u;
    }
}

unsigned long long font_rasterize_bytes(const FontContoursCfg *args)
{
    return (unsigned long long)args->contours->points * EMBED_SIZEOF(FontInverseCurve);
}

// The curves of the contours into `curves`. A line goes from each point on the outline to the next, or a quadratic
// curve where a control comes between them. The result is the count of the curves
typedef struct
{
    const FontContours *contours;
    FontInverseCurve *curves;
} FontCurvesCtx;
EMBED_INLINE unsigned int outline_curves_made(const FontCurvesCtx *args)
{
    const FontContours *const contours = args->contours;
    unsigned int made = 0u;
    unsigned int first = 0u;
    for (unsigned int contour = 0u; contour < contours->contours; contour += 1u)
    {
        const unsigned int end =
            (contours->end[contour] < contours->points) ? contours->end[contour] : contours->points;
        const unsigned int count = (end > first) ? (end - first) : 0u;
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            const unsigned int here = first + at;
            if (contours->control[here] != 0u)
            {
                continue;
            }
            const unsigned int next = first + ((at + 1u) % count);
            const unsigned int last = first + ((at + 2u) % count);
            const int curved = contours->control[next] != 0u;
            FontInverseCurve *const curve = &args->curves[made];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = curve, .val = 0, .bytes = EMBED_SIZEOF(*curve));
            curve->degree = curved ? 2u : 1u;
            curve->matrix = contours->placed[contour];
            curve->end = 1.0f;
            curve->x[0] = contours->x[here];
            curve->y[0] = contours->y[here];
            curve->x[1] = contours->x[next];
            curve->y[1] = contours->y[next];
            curve->x[2] = contours->x[last];
            curve->y[2] = contours->y[last];
            made += 1u;
        }
        first = end;
    }
    return made;
}

void font_rasterize(const FontContoursCfg *args)
{
    const FontContours *const contours = args->contours;
    float *cover = args->cover;
    float min_x = ARITH_F32_MAX;
    float min_y = ARITH_F32_MAX;
    float max_x = -ARITH_F32_MAX;
    float max_y = -ARITH_F32_MAX;
    unsigned int first = 0u;
    // the hull of the points in pixels holds each curve of the outline
    for (unsigned int contour = 0u; contour < contours->contours; contour += 1u)
    {
        const unsigned int end =
            (contours->end[contour] < contours->points) ? contours->end[contour] : contours->points;
        const unsigned int place = contours->placed[contour];
        const float *const matrix = contours->matrix[(place < contours->matrices) ? place : 0u];
        for (unsigned int at = first; (place < contours->matrices) && (at < end); at += 1u)
        {
            const float x = (matrix[0] * contours->x[at]) + (matrix[2] * contours->y[at]) + matrix[4];
            const float y = (matrix[1] * contours->x[at]) + (matrix[3] * contours->y[at]) + matrix[5];
            min_x = arith_min_f32(min_x, x);
            max_x = arith_max_f32(max_x, x);
            min_y = arith_min_f32(min_y, y);
            max_y = arith_max_f32(max_y, y);
        }
        first = end;
    }
    args->mask_bits->width = 0ULL;
    args->mask_bits->height = 0ULL;
    args->mask_bits->left = 0;
    args->mask_bits->top = 0;
    args->mask_bits->cover = cover;
    if (min_x > max_x)
    {
        return;
    }
    // the reach moves each edge out, and the mask grows to hold it
    min_x -= args->reach;
    min_y -= args->reach;
    max_x += args->reach;
    max_y += args->reach;
    // a glyph's place in pixels is far inside what an int represents
    const int left = (int)arith_floor_f32(min_x);
    const int top = (int)arith_ceil_f32(max_y);
    const int span = (int)arith_ceil_f32(max_x) - left;
    const int rows = top - (int)arith_floor_f32(min_y);
    const unsigned long long width = (unsigned long long)((span > 1) ? span : 1) + 1ULL;
    const unsigned long long height = (unsigned long long)((rows > 1) ? rows : 1);
    if (cover == EMBED_NULL)
    {
        args->mask_bits->width = width;
        args->mask_bits->height = height;
        args->mask_bits->left = left;
        args->mask_bits->top = top;
        return;
    }
    if ((((width * height) + 4ULL) > args->capacity) || (args->scratch == EMBED_NULL) ||
        (args->scratch_bytes < font_rasterize_bytes(args)))
    {
        return;
    }
    FontInverseCurve *const curves = (FontInverseCurve *)args->scratch;
    const unsigned int count = EMBED_CALL(outline_curves_made, FontCurvesCtx, .contours = contours, .curves = curves);
    // each pixel goes back through the inverse of its curves' matrices, the mask's top left corner at (left, top)
    EMBED_CALL(font_inverse.draw, FontInverseCfg, .curves = curves, .count = count,
               .matrix = (const float (*)[6])contours->matrix, .matrices = contours->matrices, .fill = 1,
               .reach = args->reach, .origin_x = (float)left, .origin_y = (float)top, .cover = cover, .width = width,
               .height = height);
    args->mask_bits->width = width;
    args->mask_bits->height = height;
    args->mask_bits->left = left;
    args->mask_bits->top = top;
}
