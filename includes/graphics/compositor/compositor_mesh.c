// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_mesh.c: the textured triangles of a mesh, as the runtimes of Spine give a mesh to a renderer. Each vertex
// has a place in the target and a place on the image, its UV. A pixel takes its color from the image at the UV that
// its triangle gives the center of the pixel.
//
// The fill keeps the top-left rule of a GPU. A pixel on an edge that two triangles share is in one of them alone. Thus
// a mesh shows no seam, and no pixel of one triangle fills twice.
//
// The image gives the nearest texel, or the mix of the four nearest texels. The mix goes across and then down, with
// the four channels of a texel as lanes of 16 bits in one word. The result goes over the target. Each pixel of the
// target has its colors multiplied by its alpha. A normal map and a mask hold values and no colors. Thus a texel can
// also go with an alpha of 255, or with its four channels in the place of the pixel of the target.
//
// A mesh can lie over itself, and a clear texel of its color then shows the color under it. Thus a texel of its normal
// map or of its mask goes over the target by the alpha of that color. A normal turns with its triangle first
#include "../../base/arith/arith.h"
#include "../raster/raster_smooth.h"
#include "compositor_internal.h"

// the steps of a pixel in a place of the fill, and the half of a pixel, where the center of a pixel is
#define MESH_STEPS 256LL
#define MESH_HALF 128LL
// the furthest place of a vertex from the top left of the target, in pixels
#define MESH_FURTHEST 65535.0f
// the lanes of a spread pixel: blue at bit 0, red at 16, green at 32 and alpha at 48, a byte each
#define MESH_LANES 0x00ff00ff00ff00ffULL
// the half of 256 in each lane, which rounds a mix
#define MESH_LANE_HALF 0x0080008000800080ULL

// a vertex of a triangle: its place in steps of the fill, and its UV
typedef struct
{
    long long x;
    long long y;
    float u;
    float v;
} MeshVertex;

// a pixel spread to its lanes, and the lanes packed to a pixel
EMBED_INLINE unsigned long long mesh_spread(embed_u32 pixel)
{
    return (unsigned long long)(pixel & 0x00ff00ffu) | ((unsigned long long)(pixel & 0xff00ff00u) << 24u);
}

EMBED_INLINE embed_u32 mesh_pack(unsigned long long lanes)
{
    // the lanes hold a byte each, which the pixel's bytes take whole
    return (embed_u32)(lanes & 0x00ff00ffULL) | (embed_u32)((lanes >> 24u) & 0xff00ff00ULL);
}

// The two spread texels mixed, `share` of 256 of the second, each lane rounded to a byte. A lane holds 65408 at most
EMBED_INLINE unsigned long long mesh_mixed(unsigned long long first, unsigned long long second, embed_u32 share)
{
    return (((first * (256u - share)) + (second * share) + MESH_LANE_HALF) >> 8u) & MESH_LANES;
}

// The texel `at` of the image as lanes, with its colors multiplied by its alpha. The four lanes take one multiply. The
// alpha lane starts at 255, and its product rounds to the alpha itself. Each lane rounds as compositor_rounded rounds.
// A whole or a kept texel of `texels` takes no multiply
EMBED_INLINE unsigned long long mesh_texel(const Raster *source, embed_word at, int premultiplied, embed_u32 texels)
{
    const embed_u32 pixel = source->pixels[at] | ((texels == COMPOSITOR_TEXELS_WHOLE) ? 0xff000000u : 0u);
    if ((premultiplied != 0) || (texels != COMPOSITOR_TEXELS_COLOR))
    {
        return mesh_spread(pixel);
    }
    const unsigned long long lifted = (mesh_spread(pixel | 0xff000000u) * (pixel >> 24u)) + MESH_LANE_HALF;
    return ((lifted + ((lifted >> 8u) & MESH_LANES)) >> 8u) & MESH_LANES;
}

// The whole part of `place`, rounded down. A UV can lie past an edge of its image. A place up to 4096 images past an
// edge fits an embed_i32, as a side of an image has 65536 pixels at most
EMBED_INLINE embed_i32 mesh_floor(float place)
{
    const embed_i32 whole = (embed_i32)place;
    return whole - ((place < (float)whole) ? 1 : 0);
}

// The column or row `whole` of an image of `size` of them. A place past an edge takes the texel at that edge
EMBED_INLINE embed_word mesh_kept(embed_i32 whole, embed_i32 size)
{
    const embed_i32 above = (whole < 0) ? 0 : whole;
    // the place is 0 or more after the first bound
    return (embed_word)((above < size) ? above : (size - 1));
}

// The color of the image at `u`, `v`, each 0 to 1 across the image: the nearest texel, or the mix of the four nearest.
// The caller gives `texels` as a constant, and the fill thus has no branch on it. The mix of four texels of a color
// also has `linear` and `premultiplied` as constants
EMBED_INLINE embed_u32 mesh_sampled(const Raster *source, float u, float v, int linear, int premultiplied,
                                    embed_u32 texels)
{
    // the side of an image fits a signed word
    const embed_i32 width = (embed_i32)source->width;
    const embed_i32 height = (embed_i32)source->height;
    const float across = u * (float)source->width;
    const float down = v * (float)source->height;
    if (linear == 0)
    {
        const embed_word row = mesh_kept(mesh_floor(down), height) * source->width;
        return mesh_pack(mesh_texel(source, row + mesh_kept(mesh_floor(across), width), premultiplied, texels));
    }
    const float left = across - 0.5f;
    const float top = down - 0.5f;
    const embed_i32 column = mesh_floor(left);
    const embed_i32 line = mesh_floor(top);
    // each share is 0 to 256
    const embed_u32 share_x = (embed_u32)(((left - (float)column) * 256.0f) + 0.5f);
    const embed_u32 share_y = (embed_u32)(((top - (float)line) * 256.0f) + 0.5f);
    const embed_word x0 = mesh_kept(column, width);
    const embed_word x1 = mesh_kept(column + 1, width);
    const embed_word row0 = mesh_kept(line, height) * source->width;
    const embed_word row1 = mesh_kept(line + 1, height) * source->width;
    const unsigned long long upper = mesh_mixed(mesh_texel(source, row0 + x0, premultiplied, texels),
                                                mesh_texel(source, row0 + x1, premultiplied, texels), share_x);
    const unsigned long long lower = mesh_mixed(mesh_texel(source, row1 + x0, premultiplied, texels),
                                                mesh_texel(source, row1 + x1, premultiplied, texels), share_x);
    return mesh_pack(mesh_mixed(upper, lower, share_y));
}

// `source` over `target`, each multiplied by its alpha. Each lane rounds as compositor_rounded rounds. A channel of a
// pixel multiplied by its alpha is at its alpha at most. Thus a sum stays at 255
EMBED_INLINE embed_u32 mesh_over(embed_u32 target, embed_u32 source)
{
    const unsigned long long retain = 255u - (source >> 24u);
    const unsigned long long lifted = (mesh_spread(target) * retain) + MESH_LANE_HALF;
    const unsigned long long kept = ((lifted + ((lifted >> 8u) & MESH_LANES)) >> 8u) & MESH_LANES;
    return mesh_pack(kept + mesh_spread(source));
}

// `source` over `target` by the share `share` of 255. Each of the four channels rounds as compositor_rounded rounds,
// and a sum stays at 255
EMBED_INLINE embed_u32 mesh_weighed(embed_u32 target, embed_u32 source, embed_u32 share)
{
    const unsigned long long lifted = (mesh_spread(source) * share) + MESH_LANE_HALF;
    const unsigned long long over = ((lifted + ((lifted >> 8u) & MESH_LANES)) >> 8u) & MESH_LANES;
    const unsigned long long under = (mesh_spread(target) * (255u - share)) + MESH_LANE_HALF;
    const unsigned long long kept = ((under + ((under >> 8u) & MESH_LANES)) >> 8u) & MESH_LANES;
    return mesh_pack(kept + over);
}

// A way from -1 to 1 as a byte, with 0 at 128. A byte 0 is a step past -1, and it stays a byte 0 with no turn
EMBED_INLINE embed_u32 mesh_way(float way)
{
    const float kept = arith_clamp_f32((way * 127.0f) + 128.0f, 0.0f, 255.0f);
    // the kept value and its half are inside a byte
    return (embed_u32)(kept + 0.5f);
}

// the normal `normal` turned by `turn` (compositor_normal_turned)
EMBED_INLINE embed_u32 mesh_turned(embed_u32 normal, const float *turn)
{
    // a byte of a texel is a whole number that a float holds. Green is the way up, and the target goes down
    const float right = ((float)((normal >> 16u) & 0xffu) - 128.0f) / 127.0f;
    const float down = -((float)((normal >> 8u) & 0xffu) - 128.0f) / 127.0f;
    const float x = (right * turn[0]) + (down * turn[2]);
    const float y = (right * turn[1]) + (down * turn[3]);
    return (normal & 0xff0000ffu) | (mesh_way(x) << 16u) | (mesh_way(-y) << 8u);
}

embed_u32 compositor_normal_turned(const CompositorNormalCfg *args)
{
    return mesh_turned(args->normal, args->turn);
}

// Twice the area of the triangle `from`, `to`, and the place `x`, `y`, in steps squared. It is above 0 where the place
// lies to the side of the edge where a triangle of the fill lies
EMBED_INLINE long long mesh_edge(const MeshVertex *from, const MeshVertex *to, long long x, long long y)
{
    return ((to->x - from->x) * (y - from->y)) - ((to->y - from->y) * (x - from->x));
}

// Whether a pixel on the edge `from`, `to` is in its triangle. Two triangles that share an edge go along it in
// opposite ways. Thus one of them alone takes it
EMBED_INLINE int mesh_edge_takes(const MeshVertex *from, const MeshVertex *to)
{
    return ((to->y - from->y) > 0LL) || (((to->y - from->y) == 0LL) && ((to->x - from->x) < 0LL));
}

// The vertex `index` of the call in steps of the fill. 0 where its place passes MESH_FURTHEST
static int mesh_vertex_read(const CompositorTrianglesCfg *args, embed_u32 index, MeshVertex *vertex)
{
    const float x = args->positions[2u * index];
    const float y = args->positions[(2u * index) + 1u];
    if (!((x >= -MESH_FURTHEST) && (x <= MESH_FURTHEST) && (y >= -MESH_FURTHEST) && (y <= MESH_FURTHEST)))
    {
        return 0;
    }
    // The place is inside MESH_FURTHEST. Thus its steps fit
    vertex->x = (long long)arith_floor_f32((x * (float)MESH_STEPS) + 0.5f);
    vertex->y = (long long)arith_floor_f32((y * (float)MESH_STEPS) + 0.5f);
    vertex->u = args->uvs[2u * index];
    vertex->v = args->uvs[(2u * index) + 1u];
    return 1;
}

// the lowest and the highest of three places
EMBED_INLINE long long mesh_lowest(long long one, long long two, long long three)
{
    const long long low = (one < two) ? one : two;
    return (low < three) ? low : three;
}

EMBED_INLINE long long mesh_highest(long long one, long long two, long long three)
{
    const long long high = (one > two) ? one : two;
    return (high > three) ? high : three;
}

// the pixel `pixel`, `low` where it is below `low`, and `high` where it is past `high`
EMBED_INLINE long long mesh_bounded(long long pixel, long long low, long long high)
{
    return (pixel < low) ? low : ((pixel > high) ? high : pixel);
}

// An edge of a triangle along one row. It has its weight at the pixel in column 0, and the step of the weight from a
// pixel to the next. Last comes the least weight of a pixel in the triangle
typedef struct
{
    long long weight;
    long long step;
    long long least;
} MeshEdge;

EMBED_INLINE MeshEdge mesh_edge_row(const MeshVertex *from, const MeshVertex *to, long long center_x,
                                    long long center_y)
{
    return (MeshEdge){.weight = mesh_edge(from, to, center_x, center_y),
                      .step = (from->y - to->y) * MESH_STEPS,
                      // a pixel on an edge that its triangle does not take needs the edge above 0
                      .least = mesh_edge_takes(from, to) ? 0LL : 1LL};
}

// The columns `span[0]` to `span[1]` of a row less those outside of the edge. A weight goes up or down by one step a
// pixel. Thus one divide gives the first or the last column inside, and no pixel of the row needs a test
EMBED_INLINE void mesh_edge_cut(const MeshEdge *edge, long long *span)
{
    const long long lack = edge->least - edge->weight;
    if (edge->step > 0LL)
    {
        const long long first = (lack <= 0LL) ? 0LL : ((lack + edge->step - 1LL) / edge->step);
        span[0] = (first > span[0]) ? first : span[0];
        return;
    }
    // a weight that does not go up is under its least value from here on, or on the whole row
    const long long last = (lack > 0LL) ? -1LL : ((edge->step == 0LL) ? span[1] : (lack / edge->step));
    span[1] = (last < span[1]) ? last : span[1];
}

// The pixels `span[0]` to `span[1]` of the row `row` of the triangle, whose edges are `edges`, each the edge across
// from the vertex of the same place in `vertex`
EMBED_INLINE void mesh_row_filled(const CompositorTrianglesCfg *args, const MeshVertex *const *vertex,
                                  const MeshEdge *edges, const long long *span, float share, Color *row, int linear,
                                  int premultiplied, embed_u32 texels, embed_u32 smoothing)
{
    const Raster source = *args->source;
    long long weight_a = edges[0].weight + (edges[0].step * span[0]);
    long long weight_b = edges[1].weight + (edges[1].step * span[0]);
    long long weight_c = edges[2].weight + (edges[2].step * span[0]);
    for (long long x = span[0]; x <= span[1]; x += 1LL)
    {
        const float part_a = (float)weight_a * share;
        const float part_b = (float)weight_b * share;
        const float part_c = (float)weight_c * share;
        const float u = (part_a * vertex[0]->u) + (part_b * vertex[1]->u) + (part_c * vertex[2]->u);
        const float v = (part_a * vertex[0]->v) + (part_b * vertex[1]->v) + (part_c * vertex[2]->v);
        // the caller gives a smoothing of 0 as a constant in each fill that has none
        const embed_u32 made = (smoothing != 0u) ? raster_smooth(&source, u * (float)source.width,
                                                                 v * (float)source.height, premultiplied, smoothing)
                                                 : mesh_sampled(&source, u, v, linear, premultiplied, texels);
        if (texels == COMPOSITOR_TEXELS_WEIGHED)
        {
            // the alpha of the color mixes as the draw of the color mixes it
            const embed_u32 share = mesh_sampled(args->weights, u, v, linear, 1, COMPOSITOR_TEXELS_COLOR) >> 24u;
            row[x] = mesh_weighed(row[x], (args->turn != EMBED_NULL) ? mesh_turned(made, args->turn) : made, share);
        }
        else
        {
            row[x] = (texels == COMPOSITOR_TEXELS_KEPT) ? made : mesh_over(row[x], made);
        }
        weight_a += edges[0].step;
        weight_b += edges[1].step;
        weight_c += edges[2].step;
    }
}

// The triangle `a`, `b`, `c` filled into the target, whose area `area` is above 0. The box of the triangle goes one
// pixel past each side, since a divide of a place below 0 rounds toward 0
static void mesh_triangle_filled(const CompositorTrianglesCfg *args, const MeshVertex *a, const MeshVertex *b,
                                 const MeshVertex *c, long long area)
{
    const Raster *const target = args->target;
    const long long last_x = (long long)target->width - 1LL;
    const long long last_y = (long long)target->height - 1LL;
    const long long left = mesh_bounded((mesh_lowest(a->x, b->x, c->x) / MESH_STEPS) - 1LL, 0LL, last_x);
    const long long right = mesh_bounded((mesh_highest(a->x, b->x, c->x) / MESH_STEPS) + 1LL, 0LL, last_x);
    const long long top = mesh_bounded((mesh_lowest(a->y, b->y, c->y) / MESH_STEPS) - 1LL, 0LL, last_y);
    const long long bottom = mesh_bounded((mesh_highest(a->y, b->y, c->y) / MESH_STEPS) + 1LL, 0LL, last_y);
    const MeshVertex *const vertex[3] = {a, b, c};
    const float share = 1.0f / (float)area;
    for (long long y = top; y <= bottom; y += 1LL)
    {
        const long long center_y = (y * MESH_STEPS) + MESH_HALF;
        const MeshEdge edges[3] = {mesh_edge_row(b, c, MESH_HALF, center_y), mesh_edge_row(c, a, MESH_HALF, center_y),
                                   mesh_edge_row(a, b, MESH_HALF, center_y)};
        // the edges at the sample give the pixels, and those at the center give the colors
        const long long sample_x = MESH_HALF + args->sample[0];
        const long long sample_y = center_y + args->sample[1];
        const MeshEdge held[3] = {mesh_edge_row(b, c, sample_x, sample_y), mesh_edge_row(c, a, sample_x, sample_y),
                                  mesh_edge_row(a, b, sample_x, sample_y)};
        long long span[2] = {left, right};
        mesh_edge_cut(&held[0], span);
        mesh_edge_cut(&held[1], span);
        mesh_edge_cut(&held[2], span);
        Color *const row = target->pixels + ((embed_word)y * target->width);
        if ((args->texels == COMPOSITOR_TEXELS_COLOR) && (args->smoothing != 0u))
        {
            mesh_row_filled(args, vertex, edges, span, share, row, 1, args->premultiplied, COMPOSITOR_TEXELS_COLOR,
                            args->smoothing);
        }
        else if (args->texels == COMPOSITOR_TEXELS_WHOLE)
        {
            mesh_row_filled(args, vertex, edges, span, share, row, args->linear, 1, COMPOSITOR_TEXELS_WHOLE, 0u);
        }
        else if (args->texels == COMPOSITOR_TEXELS_KEPT)
        {
            mesh_row_filled(args, vertex, edges, span, share, row, args->linear, 1, COMPOSITOR_TEXELS_KEPT, 0u);
        }
        else if (args->texels == COMPOSITOR_TEXELS_WEIGHED)
        {
            mesh_row_filled(args, vertex, edges, span, share, row, args->linear, 1, COMPOSITOR_TEXELS_WEIGHED, 0u);
        }
        else if (args->linear == 0)
        {
            mesh_row_filled(args, vertex, edges, span, share, row, 0, args->premultiplied, COMPOSITOR_TEXELS_COLOR, 0u);
        }
        else if (args->premultiplied != 0)
        {
            mesh_row_filled(args, vertex, edges, span, share, row, 1, 1, COMPOSITOR_TEXELS_COLOR, 0u);
        }
        else
        {
            mesh_row_filled(args, vertex, edges, span, share, row, 1, 0, COMPOSITOR_TEXELS_COLOR, 0u);
        }
    }
}

// Whether the triangle of the area `area` on the target shows the back of the image. Its corners then go the other way
// around in the image. A triangle with no area in the image shows no side
EMBED_INLINE int mesh_faces_away(const MeshVertex *a, const MeshVertex *b, const MeshVertex *c, long long area)
{
    const float image = ((b->u - a->u) * (c->v - a->v)) - ((b->v - a->v) * (c->u - a->u));
    return ((image < 0.0f) && (area > 0LL)) || ((image > 0.0f) && (area < 0LL));
}

int compositor_triangles(const CompositorTrianglesCfg *args)
{
    const Raster *const weights = args->weights;
    const int weighed = args->texels == COMPOSITOR_TEXELS_WEIGHED;
    if (((args->count % 3u) != 0u) || (args->source == EMBED_NULL) || (args->source->width == 0u) ||
        (args->source->height == 0u) || (args->smoothing > RASTER_SMOOTH_CUBIC) ||
        (args->sample[0] < -(embed_i32)MESH_HALF) || (args->sample[0] > (embed_i32)MESH_HALF) ||
        (args->sample[1] < -(embed_i32)MESH_HALF) || (args->sample[1] > (embed_i32)MESH_HALF) ||
        (weighed && ((weights == EMBED_NULL) || (weights->width == 0u) || (weights->height == 0u))))
    {
        return 0;
    }
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        MeshVertex vertex;
        if ((args->triangles[at] >= args->vertices) || !mesh_vertex_read(args, args->triangles[at], &vertex))
        {
            return 0;
        }
    }
    for (embed_u32 at = 0u; at < args->count; at += 3u)
    {
        MeshVertex a;
        MeshVertex b;
        MeshVertex c;
        (void)mesh_vertex_read(args, args->triangles[at], &a);
        (void)mesh_vertex_read(args, args->triangles[at + 1u], &b);
        (void)mesh_vertex_read(args, args->triangles[at + 2u], &c);
        long long area = mesh_edge(&a, &b, c.x, c.y);
        area = ((args->culled != 0) && mesh_faces_away(&a, &b, &c, area)) ? 0LL : area;
        if (area < 0LL)
        {
            const MeshVertex turned = b;
            b = c;
            c = turned;
            area = -area;
        }
        if (area != 0LL)
        {
            mesh_triangle_filled(args, &a, &b, &c, area);
        }
    }
    return 1;
}
