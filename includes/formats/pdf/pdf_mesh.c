// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_mesh.c: the shadings by a mesh, as section 8.7.4.5 of ISO 32000 gives them. A mesh is triangles that each say
// what edge they share, triangles of a lattice, or patches with curved sides. A patch goes into a lattice of its own.
// Each triangle draws into the pixels of the shading once, and the paint takes its colors from there
#include "pdf_internal.h"

#include "../../base/arith/arith.h"

// the kinds of a mesh in the file
#define MESH_FREE 4u
#define MESH_LATTICE 5u
#define MESH_COONS 6u
#define MESH_TENSOR 7u
// the points of a patch, those on its sides, and the steps of the lattice that it goes into
#define MESH_POINTS 16u
#define MESH_SIDES 12u
#define MESH_STEPS 12u
// the most vertices in a row of a lattice
#define MESH_ROW 65536LL

// A corner of a triangle: its place in pixels, and its color as three bytes. Where the shading has a function, the
// color is the part of the way along its table
typedef struct
{
    float point[2];
    float color[3];
} MeshCorner;

// The read of a mesh: the shading that takes its pixels, and the bits of the stream with the place now. Then the bits
// of a coordinate, of a component and of a flag, and the ranges that they decode to
typedef struct
{
    PdfDocument *document;
    PdfShading *shading;
    Color *pixels;
    const float *matrix;
    const unsigned char *bytes;
    unsigned long long bits;
    unsigned long long at;
    unsigned int coordinate;
    unsigned int component;
    unsigned int flag;
    unsigned int components;
    float decode[4u + (2u * PDF_COMPONENTS)];
} MeshRead;

// ---- the bits ----

// the next `count` bits as a number, at most 32 of them. Past the end of the stream each bit is 0
static unsigned int mesh_bits(MeshRead *read, unsigned int count)
{
    unsigned int value = 0u;
    for (unsigned int bit = 0u; bit < count; bit += 1u)
    {
        const unsigned long long at = read->at + bit;
        const unsigned int one =
            (at < read->bits) ? (read->bytes[at >> 3u] >> (7u - (unsigned int)(at & 7ULL))) & 1u : 0u;
        value = (value << 1u) | one;
    }
    read->at += count;
    return value;
}

// the next number of `count` bits in the range `range` of the decode array
static float mesh_number(MeshRead *read, unsigned int count, unsigned int range)
{
    const float least = read->decode[2u * range];
    const float most = read->decode[(2u * range) + 1u];
    // the highest number of so many bits, with 32 of them at most
    const double highest = (double)((1ULL << count) - 1ULL);
    return least + ((most - least) * (float)((double)mesh_bits(read, count) / highest));
}

static void mesh_point(MeshRead *read, float *point)
{
    const float x = mesh_number(read, read->coordinate, 0u);
    const float y = mesh_number(read, read->coordinate, 1u);
    pdf_matrix_point(read->matrix, x, y, point);
}

static void mesh_color(MeshRead *read, float *color)
{
    float value[PDF_COMPONENTS] = {0.0f};
    for (unsigned int part = 0u; part < read->components; part += 1u)
    {
        value[part] = mesh_number(read, read->component, 2u + part);
    }
    if (read->shading->table != EMBED_NULL)
    {
        const float *const domain = read->shading->domain;
        color[0] = (domain[1] > domain[0]) ? (value[0] - domain[0]) / (domain[1] - domain[0]) : 0.0f;
        color[1] = 0.0f;
        color[2] = 0.0f;
        return;
    }
    const Color plain = pdf_color(read->document, &read->shading->space, value);
    color[0] = (float)RED_OF(plain);
    color[1] = (float)GREEN_OF(plain);
    color[2] = (float)BLUE_OF(plain);
}

// the bits that fill the last byte of a vertex passed
static void mesh_filled(MeshRead *read)
{
    read->at = (read->at + 7ULL) & ~7ULL;
}

// ---- the triangles ----

// twice the area of the triangle from `first` over `second` to the point at `x` and `y`, with its sign
static float corner_area(const MeshCorner *first, const MeshCorner *second, float x, float y)
{
    return ((second->point[0] - first->point[0]) * (y - first->point[1])) -
           ((second->point[1] - first->point[1]) * (x - first->point[0]));
}

// the color between three corners, by the share of each
static Color corners_color(const PdfShading *shading, const MeshCorner *const *corner, const float *share)
{
    float mean[3];
    for (unsigned int part = 0u; part < 3u; part += 1u)
    {
        mean[part] = (corner[0]->color[part] * share[0]) + (corner[1]->color[part] * share[1]) +
                     (corner[2]->color[part] * share[2]);
    }
    if (shading->table != EMBED_NULL)
    {
        return pdf_shading_table_color(shading, mean[0]);
    }
    // the clamp keeps a byte
    return FORMATS_RGB((unsigned int)arith_clamp_f32(mean[0] + 0.5f, 0.0f, 255.0f),
                       (unsigned int)arith_clamp_f32(mean[1] + 0.5f, 0.0f, 255.0f),
                       (unsigned int)arith_clamp_f32(mean[2] + 0.5f, 0.0f, 255.0f));
}

// The triangle of the three corners drawn into the pixels of the shading. A pixel whose middle is on an edge is in it,
// thus two triangles with one edge leave no pixel between them
static void triangle_drawn(const MeshRead *read, const MeshCorner *first, const MeshCorner *second,
                           const MeshCorner *third)
{
    const PdfShading *const shading = read->shading;
    const PdfClip *const box = &shading->pixels_box;
    const MeshCorner *const corner[3] = {first, second, third};
    const float whole = corner_area(first, second, third->point[0], third->point[1]);
    float least[2] = {first->point[0], first->point[1]};
    float most[2] = {first->point[0], first->point[1]};
    for (unsigned int at = 1u; at < 3u; at += 1u)
    {
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            least[axis] = arith_min_f32(least[axis], corner[at]->point[axis]);
            most[axis] = arith_max_f32(most[axis], corner[at]->point[axis]);
        }
    }
    if (!(arith_abs_f32(whole) > 1.0e-6f))
    {
        return;
    }
    // the clamps keep each side in the box of the pixels
    const int left = (int)arith_clamp_f32(least[0], (float)box->left, (float)box->right);
    const int top = (int)arith_clamp_f32(least[1], (float)box->top, (float)box->bottom);
    const int right = (int)arith_ceil_f32(arith_clamp_f32(most[0], (float)box->left, (float)box->right));
    const int bottom = (int)arith_ceil_f32(arith_clamp_f32(most[1], (float)box->top, (float)box->bottom));
    const unsigned long long across = (unsigned long long)(box->right - box->left);
    for (int y = top; y < bottom; y += 1)
    {
        Color *const row = read->pixels + ((unsigned long long)(y - box->top) * across);
        for (int x = left; x < right; x += 1)
        {
            const float middle[2] = {(float)x + 0.5f, (float)y + 0.5f};
            const float share[3] = {corner_area(second, third, middle[0], middle[1]) / whole,
                                    corner_area(third, first, middle[0], middle[1]) / whole,
                                    corner_area(first, second, middle[0], middle[1]) / whole};
            // the bound under 0 takes what a float loses on an edge
            if ((share[0] >= -1.0e-4f) && (share[1] >= -1.0e-4f) && (share[2] >= -1.0e-4f))
            {
                row[x - box->left] = corners_color(shading, corner, share);
            }
        }
    }
}

// the triangles whose vertices each say with a flag which edge of the triangle before they go on from
static void free_drawn(MeshRead *read)
{
    MeshCorner corner[3] = {0};
    unsigned int wanted = 0u;
    while (read->at < read->bits)
    {
        MeshCorner next;
        const unsigned int flag = mesh_bits(read, read->flag) & 3u;
        mesh_point(read, next.point);
        mesh_color(read, next.color);
        mesh_filled(read);
        if (wanted != 0u)
        {
            // the second vertex and the third one of a new triangle
            corner[3u - wanted] = next;
            wanted -= 1u;
        }
        else if (flag == 0u)
        {
            corner[0] = next;
            wanted = 2u;
        }
        else
        {
            corner[0] = (flag == 1u) ? corner[1] : corner[0];
            corner[1] = corner[2];
            corner[2] = next;
        }
        if (wanted == 0u)
        {
            triangle_drawn(read, &corner[0], &corner[1], &corner[2]);
        }
    }
}

// the two triangles of each cell between the row `above` and the row `below` of `count` vertices
static void rows_drawn(const MeshRead *read, const MeshCorner *above, const MeshCorner *below, unsigned int count)
{
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        triangle_drawn(read, &above[at - 1u], &above[at], &below[at - 1u]);
        triangle_drawn(read, &above[at], &below[at], &below[at - 1u]);
    }
}

// the triangles of a lattice, whose rows each have `count` vertices
static void lattice_drawn(MeshRead *read, long long count)
{
    if ((count < 2LL) || (count > MESH_ROW))
    {
        return;
    }
    // the bound keeps the count inside an unsigned int
    const unsigned int across = (unsigned int)count;
    MeshCorner *const row = pdf_taken(read->document, 2ULL * across * EMBED_SIZEOF(MeshCorner));
    const unsigned long long vertex =
        ((2ULL * read->coordinate) + ((unsigned long long)read->components * read->component) + 7ULL) & ~7ULL;
    for (unsigned int down = 0u; (row != EMBED_NULL) && ((read->at + (vertex * across)) <= read->bits); down += 1u)
    {
        // the two rows take turns in the cell
        MeshCorner *const now = row + ((unsigned long long)(down & 1u) * across);
        for (unsigned int at = 0u; at < across; at += 1u)
        {
            mesh_point(read, now[at].point);
            mesh_color(read, now[at].color);
            mesh_filled(read);
        }
        if (down != 0u)
        {
            rows_drawn(read, row + ((unsigned long long)((down + 1u) & 1u) * across), now, across);
        }
    }
}

// ---- the patches ----

// the place of each point of the stream in the net of four by four points, the sides first
static const unsigned char s_net[MESH_POINTS] = {0u, 1u, 2u, 3u, 7u, 11u, 15u, 14u, 13u, 12u, 8u, 4u, 5u, 6u, 10u, 9u};

// The four points inside the net of a patch that gives its sides alone, as the format derives them. Each is a sum of
// the points on the sides over 9
static void net_filled(float (*net)[2])
{
    // Each point comes first, then its nearest corner, then the two points beside that corner. The two corners next to
    // it follow, then the two points across from those beside it. Last is the far corner
    static const unsigned char s_inside[4][9] = {{5u, 0u, 1u, 4u, 3u, 12u, 13u, 7u, 15u},
                                                 {6u, 3u, 2u, 7u, 0u, 15u, 14u, 4u, 12u},
                                                 {9u, 12u, 13u, 8u, 15u, 0u, 1u, 11u, 3u},
                                                 {10u, 15u, 14u, 11u, 12u, 3u, 2u, 8u, 0u}};
    for (unsigned int one = 0u; one < 4u; one += 1u)
    {
        const unsigned char *const from = s_inside[one];
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            net[from[0]][axis] = ((-4.0f * net[from[1]][axis]) + (6.0f * (net[from[2]][axis] + net[from[3]][axis])) -
                                  (2.0f * (net[from[4]][axis] + net[from[5]][axis])) +
                                  (3.0f * (net[from[6]][axis] + net[from[7]][axis])) - net[from[8]][axis]) /
                                 9.0f;
        }
    }
}

// the four weights of a cubic curve at the part `at` of its way
static void cubic_weights(float at, float *weight)
{
    const float rest = 1.0f - at;
    weight[0] = rest * rest * rest;
    weight[1] = 3.0f * at * rest * rest;
    weight[2] = 3.0f * at * at * rest;
    weight[3] = at * at * at;
}

// the patch of the net `net`, whose four corners have the colors `color` in the order of the sides, drawn as a lattice
static void patch_drawn(const MeshRead *read, const float (*net)[2], const float (*color)[3])
{
    MeshCorner row[2][MESH_STEPS + 1u] = {0};
    for (unsigned int down = 0u; down <= MESH_STEPS; down += 1u)
    {
        const float low = (float)down / (float)MESH_STEPS;
        MeshCorner *const now = row[down & 1u];
        float first[4];
        cubic_weights(low, first);
        for (unsigned int at = 0u; at <= MESH_STEPS; at += 1u)
        {
            const float side = (float)at / (float)MESH_STEPS;
            float second[4];
            cubic_weights(side, second);
            now[at] = (MeshCorner){0};
            for (unsigned int point = 0u; point < MESH_POINTS; point += 1u)
            {
                const float share = first[point >> 2u] * second[point & 3u];
                now[at].point[0] += share * net[point][0];
                now[at].point[1] += share * net[point][1];
            }
            for (unsigned int part = 0u; part < 3u; part += 1u)
            {
                now[at].color[part] = ((1.0f - low) * (((1.0f - side) * color[0][part]) + (side * color[1][part]))) +
                                      (low * (((1.0f - side) * color[3][part]) + (side * color[2][part])));
            }
        }
        if (down != 0u)
        {
            rows_drawn(read, row[(down + 1u) & 1u], now, MESH_STEPS + 1u);
        }
    }
}

// The patches, each with `points` points. One whose flag is not 0 takes its first side and its first two colors from
// the patch before
static void patches_drawn(MeshRead *read, unsigned int points)
{
    float point[MESH_POINTS][2] = {{0.0f}};
    float color[4][3] = {{0.0f}};
    const unsigned long long least = (unsigned long long)read->flag + (2ULL * (points - 4u) * read->coordinate) +
                                     (2ULL * read->components * read->component);
    while ((read->at + least) <= read->bits)
    {
        const unsigned int flag = mesh_bits(read, read->flag) & 3u;
        unsigned int known = 0u;
        if (flag != 0u)
        {
            float side[4][2];
            float ends[2][3];
            for (unsigned int at = 0u; at < 4u; at += 1u)
            {
                memor.cpy(&(MemoriaCfg){
                    .dst = side[at], .src = point[((3u * flag) + at) % MESH_SIDES], .bytes = EMBED_SIZEOF(side[at])});
            }
            memor.cpy(&(MemoriaCfg){.dst = ends[0], .src = color[flag], .bytes = EMBED_SIZEOF(ends[0])});
            memor.cpy(&(MemoriaCfg){.dst = ends[1], .src = color[(flag + 1u) & 3u], .bytes = EMBED_SIZEOF(ends[1])});
            memor.cpy(&(MemoriaCfg){.dst = point, .src = side, .bytes = EMBED_SIZEOF(side)});
            memor.cpy(&(MemoriaCfg){.dst = color, .src = ends, .bytes = EMBED_SIZEOF(ends)});
            known = 1u;
        }
        for (unsigned int at = 4u * known; at < points; at += 1u)
        {
            mesh_point(read, point[at]);
        }
        for (unsigned int at = 2u * known; at < 4u; at += 1u)
        {
            mesh_color(read, color[at]);
        }
        mesh_filled(read);
        float net[MESH_POINTS][2];
        for (unsigned int at = 0u; at < MESH_POINTS; at += 1u)
        {
            memor.cpy(&(MemoriaCfg){.dst = net[s_net[at]], .src = point[at], .bytes = EMBED_SIZEOF(net[0])});
        }
        if (points == MESH_SIDES)
        {
            net_filled(net);
        }
        patch_drawn(read, (const float (*)[2])net, (const float (*)[3])color);
    }
}

// ---- the call ----

int pdf_mesh_read(PdfDocument *document, PdfValue dictionary, const float *matrix, PdfShading *shading)
{
    const PdfClip *const box = &shading->pixels_box;
    MeshRead read = {.document = document, .shading = shading, .matrix = matrix};
    unsigned long long size = 0ULL;
    const long long kind = pdf_whole(pdf_key(document, dictionary, "ShadingType"), 0LL);
    const long long coordinate = pdf_whole(pdf_key(document, dictionary, "BitsPerCoordinate"), 0LL);
    const long long component = pdf_whole(pdf_key(document, dictionary, "BitsPerComponent"), 0LL);
    const long long flag =
        (kind == (long long)MESH_LATTICE) ? 0LL : pdf_whole(pdf_key(document, dictionary, "BitsPerFlag"), 0LL);
    read.components = (shading->table != EMBED_NULL) ? 1u : shading->space.components;
    if ((coordinate < 1LL) || (coordinate > 32LL) || (component < 1LL) || (component > 16LL) || (flag < 0LL) ||
        (flag > 8LL) || (box->left >= box->right) || (box->top >= box->bottom) || (read.components == 0u) ||
        (read.components > PDF_COMPONENTS) ||
        (pdf_numbers(document, pdf_key(document, dictionary, "Decode"), read.decode, 4u + (2u * PDF_COMPONENTS)) <
         (4u + (2u * read.components))) ||
        (pdf_stream(document, dictionary, &read.bytes, &size) != PDF_STREAM_BYTES))
    {
        return 0;
    }
    // the bounds keep each count of bits inside an unsigned int
    read.coordinate = (unsigned int)coordinate;
    read.component = (unsigned int)component;
    read.flag = (unsigned int)flag;
    read.bits = size * 8ULL;
    const unsigned long long pixels =
        (unsigned long long)(box->right - box->left) * (unsigned long long)(box->bottom - box->top);
    read.pixels = pdf_taken(document, pixels * EMBED_SIZEOF(Color));
    if (read.pixels == EMBED_NULL)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){.dst = read.pixels, .val = 0, .bytes = pixels * EMBED_SIZEOF(Color)});
    if (kind == (long long)MESH_FREE)
    {
        free_drawn(&read);
    }
    else if (kind == (long long)MESH_LATTICE)
    {
        lattice_drawn(&read, pdf_whole(pdf_key(document, dictionary, "VerticesPerRow"), 0LL));
    }
    else
    {
        patches_drawn(&read, (kind == (long long)MESH_TENSOR) ? MESH_POINTS : MESH_SIDES);
    }
    shading->pixels = read.pixels;
    return 1;
}
