// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_page_internal.h: the run of a page, for the content (pdf_page.c) and for the paint of its paths (pdf_paint.c)
#ifndef PDF_PAGE_INTERNAL_H
#define PDF_PAGE_INTERNAL_H
#include "pdf_internal.h"

// the deepest states
#define PAGE_STATES 256u

// The color of the fill or of the stroke: its space, its components, the color that they give, and its alpha. A
// pattern takes the place of the color
typedef struct
{
    PdfSpace space;
    float value[PDF_COMPONENTS];
    Color color;
    float alpha;
    PdfValue pattern;
} PageInk;

// The state of the graphics: the matrix from the units of the user to pixels, the clip, and the two colors. Then the
// pen, the blend mode and the state of the text
typedef struct
{
    float matrix[6];
    PdfClip clip;
    PageInk fill;
    PageInk stroke;
    unsigned int blend;
    PdfPen pen;
    const PdfFont *font;
    float size;
    float letter;
    float word;
    float across;
    float leading;
    float rise;
    unsigned int mode;
} PageState;

// The run of a page. It holds the document, the raster, the fonts, the states and their count, and the path of a
// glyph. `depth` counts the contents inside others, and `states` the states of them all. `base` is the matrix that
// the content now started with, and a pattern takes its place from it
typedef struct
{
    PdfDocument *document;
    PdfCanvas canvas;
    PdfFonts fonts;
    PageState *state;
    unsigned int states;
    PdfPath glyph;
    unsigned int depth;
    float base[6];
} PageRun;

// the state of the graphics now
static inline PageState *page_state(const PageRun *run)
{
    return &run->state[run->states - 1u];
}

// the content of `size` bytes of `bytes` run in the state now. It sets no color where `plain` is 1
void pdf_content_run(PageRun *run, PdfValue resources, const unsigned char *bytes, unsigned long long size, int plain);

// `box` put through `matrix` as a path of four lines, whose corners go into `point`
PdfPath pdf_box_path(const float *matrix, const float *box, float (*point)[2]);
// the path painted with the color or the pattern of the state now: its inside, by the rule of `even`, and its stroke
void pdf_shape_filled(PageRun *run, const PdfPath *path, int even);
void pdf_shape_stroked(PageRun *run, const PdfPath *path);
// the shading of `dictionary` painted over the whole clip
void pdf_shading_painted(PageRun *run, PdfValue resources, PdfValue dictionary);

#endif
