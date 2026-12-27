// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_paint.c: the paint of the paths of a page, as section 8.7 of ISO 32000 gives it. A path takes a color, a shading
// or a pattern of tiles. Each tile runs as a content of its own, through a clip to the path
#include "pdf_page_internal.h"

#include "../../base/arith/arith.h"

// the most tiles of one paint
#define PAGE_TILES 65536LL

// `box` put through `matrix` as a path of four lines, into `point`, for a clip or a paint
PdfPath pdf_box_path(const float *matrix, const float *box, float (*point)[2])
{
    static unsigned char s_step[5] = {PDF_MOVE, PDF_LINE, PDF_LINE, PDF_LINE, PDF_CLOSE};
    pdf_matrix_point(matrix, box[0], box[1], point[0]);
    pdf_matrix_point(matrix, box[2], box[1], point[1]);
    pdf_matrix_point(matrix, box[2], box[3], point[2]);
    pdf_matrix_point(matrix, box[0], box[3], point[3]);
    return (PdfPath){.step = s_step, .point = point, .steps = 5u, .points = 4u, .steps_max = 5u, .points_max = 4u};
}

// The first tile and the last one on each axis that touch the pixels of `clip`, into `first` and `last`. `back` takes a
// pixel to the units of the pattern, whose tile is `box` and comes again after each `step`. 1, or 0 for too many tiles
static int tiles_counted(const PdfClip *clip, const float *back, const float *box, const float *step, long long *first,
                         long long *last)
{
    // the sides of a clip are pixels of a raster, which a float holds
    const float sides[4] = {(float)clip->left, (float)clip->top, (float)clip->right, (float)clip->bottom};
    float point[4][2];
    (void)pdf_box_path(back, sides, point);
    long long tiles = 1LL;
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float least =
            arith_min_f32(arith_min_f32(point[0][axis], point[1][axis]), arith_min_f32(point[2][axis], point[3][axis]));
        const float most =
            arith_max_f32(arith_max_f32(point[0][axis], point[1][axis]), arith_max_f32(point[2][axis], point[3][axis]));
        const float from = arith_floor_f32((least - box[axis + 2u]) / step[axis]);
        const float to = arith_ceil_f32((most - box[axis]) / step[axis]);
        if (!(arith_abs_f32(from) < 1.0e9f) || !(arith_abs_f32(to) < 1.0e9f))
        {
            return 0;
        }
        // the bound keeps each place inside a long long
        first[axis] = (long long)from;
        last[axis] = (long long)to;
        const long long count = (last[axis] - first[axis]) + 1LL;
        tiles = ((count > 0LL) && (count <= PAGE_TILES)) ? tiles * count : PAGE_TILES + 1LL;
    }
    return tiles <= PAGE_TILES;
}

// the tiles of the pattern of `ink` run over the pixels of `clip`, each as a content of its own
static void tiles_run(PageRun *run, const PageInk *ink, const PdfClip *clip)
{
    PdfDocument *const document = run->document;
    const unsigned int cells = document->cells;
    const PdfValue pattern = ink->pattern;
    const unsigned char *bytes = EMBED_NULL;
    unsigned long long size = 0ULL;
    float matrix[6] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
    float box[4] = {0.0f};
    float back[6];
    long long first[2];
    long long last[2];
    (void)pdf_numbers(document, pdf_key(document, pattern, "Matrix"), matrix, 6u);
    pdf_matrix_joined(matrix, run->base, matrix);
    const float step[2] = {arith_abs_f32(pdf_number(pdf_key(document, pattern, "XStep"), 0.0f)),
                           arith_abs_f32(pdf_number(pdf_key(document, pattern, "YStep"), 0.0f))};
    if ((clip->left >= clip->right) || (clip->top >= clip->bottom) || (run->depth >= PDF_DEPTH) ||
        (run->states >= PAGE_STATES) || (step[0] <= 0.0f) || (step[1] <= 0.0f) || !pdf_matrix_back(matrix, back) ||
        (pdf_numbers(document, pdf_key(document, pattern, "BBox"), box, 4u) != 4u) ||
        !tiles_counted(clip, back, box, step, first, last) ||
        (pdf_stream(document, pattern, &bytes, &size) != PDF_STREAM_BYTES))
    {
        pdf_let(document, cells);
        return;
    }
    // a pattern with no colors of its own runs as a shape, in the color of the ink
    const int plain = pdf_whole(pdf_key(document, pattern, "PaintType"), 1LL) == 2LL;
    const PageState *const from = page_state(run);
    PageState begun = {.clip = *clip, .blend = from->blend, .pen = {.width = 1.0f, .miter = 10.0f}, .across = 1.0f};
    begun.fill = (PageInk){.space = {.components = 1u}, .color = plain ? ink->color : 0xff000000u, .alpha = ink->alpha};
    begun.stroke = begun.fill;
    const PdfValue resources = pdf_key(document, pattern, "Resources");
    const unsigned int states = run->states;
    for (long long down = first[1]; down <= last[1]; down += 1LL)
    {
        for (long long across = first[0]; across <= last[0]; across += 1LL)
        {
            const float moved[6] = {1.0f, 0.0f, 0.0f, 1.0f, (float)across * step[0], (float)down * step[1]};
            const unsigned int taken = document->cells;
            float point[4][2];
            run->state[states] = begun;
            run->states = states + 1u;
            PageState *const state = page_state(run);
            pdf_matrix_joined(moved, matrix, state->matrix);
            const PdfPath path = pdf_box_path(state->matrix, box, point);
            pdf_path_clipped(&run->canvas, &path, 0, &state->clip);
            if ((state->clip.left < state->clip.right) && (state->clip.top < state->clip.bottom))
            {
                pdf_content_run(run, resources, bytes, size, plain);
            }
            run->states = states;
            pdf_let(document, taken);
        }
    }
    pdf_let(document, cells);
}

// The path painted with `ink`: its inside by the rule of `even`, or its stroke with `pen` where that is not EMBED_NULL.
// A pattern of tiles paints through a clip to the path
static void shape_inked(PageRun *run, const PdfPath *path, int even, const PdfPen *pen, const PageInk *ink)
{
    PdfDocument *const document = run->document;
    const PageState *const state = page_state(run);
    PdfPaint paint = {.color = ink->color, .alpha = ink->alpha, .blend = state->blend};
    PdfShading shading;
    const unsigned int cells = document->cells;
    if (ink->pattern.bytes != EMBED_NULL)
    {
        if (pdf_whole(pdf_key(document, ink->pattern, "PatternType"), 0LL) == 1LL)
        {
            PdfClip clip = state->clip;
            if (pen != EMBED_NULL)
            {
                pdf_path_stroke_clipped(&run->canvas, path, pen, &clip);
            }
            else
            {
                pdf_path_clipped(&run->canvas, path, even, &clip);
            }
            tiles_run(run, ink, &clip);
            return;
        }
        float matrix[6] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
        (void)pdf_numbers(document, pdf_key(document, ink->pattern, "Matrix"), matrix, 6u);
        pdf_matrix_joined(matrix, run->base, matrix);
        if (!pdf_shading_read(document, (PdfValue){0}, pdf_key(document, ink->pattern, "Shading"), matrix, &state->clip,
                              &shading))
        {
            pdf_let(document, cells);
            return;
        }
        paint.at = pdf_shading_color;
        paint.source = &shading;
    }
    if (pen != EMBED_NULL)
    {
        pdf_path_stroked(&run->canvas, path, pen, &state->clip, &paint);
    }
    else
    {
        pdf_path_filled(&run->canvas, path, even, &state->clip, &paint);
    }
    pdf_let(document, cells);
}

// the shading of `dictionary` painted over the whole clip, as the operator sh asks
void pdf_shading_painted(PageRun *run, PdfValue resources, PdfValue dictionary)
{
    PdfDocument *const document = run->document;
    const PageState *const state = page_state(run);
    const unsigned int cells = document->cells;
    PdfShading shading;
    if (pdf_shading_read(document, resources, dictionary, state->matrix, &state->clip, &shading))
    {
        // the operator paints no ground around the shading
        shading.ground = 0u;
        static const float s_same[6] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
        // the sides of a clip are pixels of a raster, which a float holds
        const float sides[4] = {(float)state->clip.left, (float)state->clip.top, (float)state->clip.right,
                                (float)state->clip.bottom};
        float point[4][2];
        const PdfPath path = pdf_box_path(s_same, sides, point);
        const PdfPaint paint = {
            .alpha = state->fill.alpha, .blend = state->blend, .at = pdf_shading_color, .source = &shading};
        pdf_path_filled(&run->canvas, &path, 0, &state->clip, &paint);
    }
    pdf_let(document, cells);
}

// the path filled with the color of the state
void pdf_shape_filled(PageRun *run, const PdfPath *path, int even)
{
    shape_inked(run, path, even, EMBED_NULL, &page_state(run)->fill);
}

void pdf_shape_stroked(PageRun *run, const PdfPath *path)
{
    const PageState *const state = page_state(run);
    PdfPen pen = state->pen;
    memor.cpy(&(MemoriaCfg){.dst = pen.matrix, .src = state->matrix, .bytes = EMBED_SIZEOF(pen.matrix)});
    shape_inked(run, path, 0, &pen, &state->stroke);
}
