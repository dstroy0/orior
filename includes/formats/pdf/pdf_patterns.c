// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_patterns.c: the shadings of a page, as section 8.7.4 of ISO 32000 gives them. A shading by a function of the
// place, one along an axis and one between two circles read here. The colors of each go into a table once, and a pixel
// takes its color from the table. A shading by a mesh draws into pixels of its own first (pdf_mesh.c)
#include "pdf_internal.h"

#include "../../base/arith/arith.h"

// the colors of the table along an axis, and the steps of the table of a function of the place on each side
#define SHADING_COLORS 512u
#define SHADING_STEPS 128u
#define SHADING_NODES (SHADING_STEPS + 1u)
// the last kind of a shading in the file
#define SHADING_KINDS 7LL

// the color that the function of `shading` gives for the `inputs` numbers of `in`, into `color`. 1, or 0 for no color
static int shading_sampled(PdfDocument *document, const PdfShading *shading, const float *in, unsigned int inputs,
                           Color *color)
{
    float value[PDF_COMPONENTS] = {0.0f};
    if (pdf_function(document, shading->function, in, inputs, value, PDF_COMPONENTS) == 0u)
    {
        return 0;
    }
    *color = pdf_color(document, &shading->space, value);
    return 1;
}

// the table of the colors of `shading` taken and filled. 1, or 0 where the pool or the function does not give it
static int shading_colored(PdfDocument *document, PdfShading *shading)
{
    const int placed = shading->kind == PDF_SHADING_PLACE;
    const unsigned int across = placed ? SHADING_NODES : SHADING_COLORS;
    const unsigned int down = placed ? SHADING_NODES : 1u;
    const float *const domain = shading->domain;
    Color *const table = pdf_taken(document, (unsigned long long)across * down * sizeof(Color));
    int read = table != NULL;
    for (unsigned int row = 0u; read && (row < down); row += 1u)
    {
        for (unsigned int column = 0u; read && (column < across); column += 1u)
        {
            const float in[2] = {
                domain[0] + (((domain[1] - domain[0]) * (float)column) / (float)(across - 1u)),
                domain[2] + (((domain[3] - domain[2]) * (float)row) / (float)SHADING_STEPS)};
            read = shading_sampled(document, shading, in, placed ? 2u : 1u, &table[(row * across) + column]);
        }
    }
    shading->table = table;
    return read;
}

int pdf_shading_read(PdfDocument *document, PdfValue resources, PdfValue dictionary, const float *matrix,
                     const PdfClip *clip, PdfShading *shading)
{
    memor.set(&(MemoriaCfg){.dst = shading, .val = 0, .bytes = sizeof(*shading)});
    const long long kind = pdf_whole(pdf_key(document, dictionary, "ShadingType"), 0LL);
    if ((kind < (long long)PDF_SHADING_PLACE) || (kind > SHADING_KINDS))
    {
        return 0;
    }
    shading->kind = (kind > (long long)PDF_SHADING_MESH) ? PDF_SHADING_MESH : (unsigned int)kind;
    shading->pixels_box = *clip;
    shading->space = pdf_space(document, resources, pdf_key(document, dictionary, "ColorSpace"));
    shading->function = pdf_key(document, dictionary, "Function");
    shading->domain[1] = 1.0f;
    shading->domain[3] = 1.0f;
    (void)pdf_numbers(document, pdf_key(document, dictionary, "Domain"), shading->domain, 4u);
    shading->boxed = pdf_numbers(document, pdf_key(document, dictionary, "BBox"), shading->box, 4u) == 4u;
    float ground[PDF_COMPONENTS] = {0.0f};
    if (pdf_numbers(document, pdf_key(document, dictionary, "Background"), ground, PDF_COMPONENTS) != 0u)
    {
        shading->ground = pdf_color(document, &shading->space, ground);
    }
    if (!pdf_matrix_back(matrix, shading->back))
    {
        return 0;
    }
    if (shading->kind == PDF_SHADING_PLACE)
    {
        float own[6] = {1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
        (void)pdf_numbers(document, pdf_key(document, dictionary, "Matrix"), own, 6u);
        return pdf_matrix_back(own, shading->place) && shading_colored(document, shading);
    }
    if (shading->kind == PDF_SHADING_MESH)
    {
        float decode[6] = {0.0f};
        // a mesh with a function has one number at each corner, whose range is the last one of the decode array
        const int parts = pdf_numbers(document, pdf_key(document, dictionary, "Decode"), decode, 6u) == 6u;
        shading->domain[0] = decode[4];
        shading->domain[1] = decode[5];
        return parts && ((shading->function.bytes == NULL) || shading_colored(document, shading)) &&
               pdf_mesh_read(document, dictionary, matrix, shading);
    }
    const unsigned int wanted = (shading->kind == PDF_SHADING_AXIS) ? 4u : 6u;
    const PdfValue extends = pdf_key(document, dictionary, "Extend");
    shading->extends[0] = pdf_worded(pdf_item(document, extends, 0u), "true");
    shading->extends[1] = pdf_worded(pdf_item(document, extends, 1u), "true");
    return (pdf_numbers(document, pdf_key(document, dictionary, "Coords"), shading->place, wanted) == wanted) &&
           shading_colored(document, shading);
}

Color pdf_shading_table_color(const PdfShading *shading, float part)
{
    // the clamp keeps the place in the table
    return shading->table[(unsigned int)((arith_clamp_f32(part, 0.0f, 1.0f) * (float)(SHADING_COLORS - 1u)) + 0.5f)];
}

// the color of the table at the part `part` of the axis, or the ground past an end that does not extend
static Color axis_color(const PdfShading *shading, float part)
{
    if (((part < 0.0f) && !shading->extends[0]) || ((part > 1.0f) && !shading->extends[1]))
    {
        return shading->ground;
    }
    return pdf_shading_table_color(shading, part);
}

// The color between two circles at `point`. The point is on the edge of a circle between them. Where it is on two such
// circles, the one nearer the last circle covers the other
static Color circles_color(const PdfShading *shading, const float *point)
{
    const float *const place = shading->place;
    const float apart[2] = {place[3] - place[0], place[4] - place[1]};
    const float from[2] = {point[0] - place[0], point[1] - place[1]};
    const float grown = place[5] - place[2];
    // the parts of the quadratic a s s - 2 b s + c, whose roots are the parts of the way between the circles
    const float square = (apart[0] * apart[0]) + (apart[1] * apart[1]) - (grown * grown);
    const float half = (from[0] * apart[0]) + (from[1] * apart[1]) + (place[2] * grown);
    const float rest = (from[0] * from[0]) + (from[1] * from[1]) - (place[2] * place[2]);
    float root[2];
    if (arith_abs_f32(square) < 1.0e-6f)
    {
        if (half == 0.0f)
        {
            return shading->ground;
        }
        root[0] = rest / (2.0f * half);
        root[1] = root[0];
    }
    else
    {
        const float under = (half * half) - (square * rest);
        if (under < 0.0f)
        {
            return shading->ground;
        }
        const float side = arith_root_f32(under) / arith_abs_f32(square);
        root[0] = (half / square) + side;
        root[1] = (half / square) - side;
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const float part = root[at];
        const int reached = ((part >= 0.0f) || shading->extends[0]) && ((part <= 1.0f) || shading->extends[1]);
        if (reached && ((place[2] + (part * grown)) >= 0.0f))
        {
            return axis_color(shading, part);
        }
    }
    return shading->ground;
}

// the color of a function of the place at `point`, between the four colors of the table around it
static Color place_color(const PdfShading *shading, const float *point)
{
    float in[2];
    pdf_matrix_point(shading->place, point[0], point[1], in);
    unsigned int node[2];
    float share[2];
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const float least = shading->domain[2u * axis];
        const float most = shading->domain[(2u * axis) + 1u];
        if ((in[axis] < least) || (in[axis] > most) || (most <= least))
        {
            return shading->ground;
        }
        const float at = ((in[axis] - least) / (most - least)) * (float)SHADING_STEPS;
        // the node before the place, and the last place takes the node before the last one
        node[axis] = (unsigned int)arith_min_f32(at, (float)SHADING_STEPS - 1.0f);
        share[axis] = at - (float)node[axis];
    }
    float sum[3] = {0.5f, 0.5f, 0.5f};
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const unsigned int right = corner & 1u;
        const unsigned int below = corner >> 1u;
        const Color color = shading->table[((node[1] + below) * SHADING_NODES) + node[0] + right];
        const float part = ((right != 0u) ? share[0] : 1.0f - share[0]) * ((below != 0u) ? share[1] : 1.0f - share[1]);
        sum[0] += part * (float)RED_OF(color);
        sum[1] += part * (float)GREEN_OF(color);
        sum[2] += part * (float)BLUE_OF(color);
    }
    // the mean of bytes is a byte
    return FORMATS_RGB((unsigned int)sum[0], (unsigned int)sum[1], (unsigned int)sum[2]);
}

Color pdf_shading_color(const void *source, int x, int y)
{
    const PdfShading *const shading = source;
    float point[2];
    pdf_matrix_point(shading->back, (float)x + 0.5f, (float)y + 0.5f, point);
    if (shading->boxed && ((point[0] < shading->box[0]) || (point[0] > shading->box[2]) ||
                           (point[1] < shading->box[1]) || (point[1] > shading->box[3])))
    {
        return 0u;
    }
    if (shading->kind == PDF_SHADING_MESH)
    {
        const PdfClip *const box = &shading->pixels_box;
        if ((x < box->left) || (x >= box->right) || (y < box->top) || (y >= box->bottom))
        {
            return shading->ground;
        }
        // the place is inside the box
        const Color color = shading->pixels[((unsigned long long)(y - box->top) * (unsigned int)(box->right - box->left)) +
                                            (unsigned int)(x - box->left)];
        return (color != 0u) ? color : shading->ground;
    }
    if (shading->kind == PDF_SHADING_PLACE)
    {
        return place_color(shading, point);
    }
    if (shading->kind == PDF_SHADING_CIRCLES)
    {
        return circles_color(shading, point);
    }
    const float *const place = shading->place;
    const float along[2] = {place[2] - place[0], place[3] - place[1]};
    const float square = (along[0] * along[0]) + (along[1] * along[1]);
    return (square > 0.0f) ? axis_color(shading, (((point[0] - place[0]) * along[0]) +
                                                  ((point[1] - place[1]) * along[1])) /
                                                     square)
                           : shading->ground;
}
