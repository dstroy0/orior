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
// target has its colors multiplied by its alpha
#include "../arith/arith.h"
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

// The texel at `x`, `y` of the image, with its colors multiplied by its alpha
EMBED_INLINE embed_u32 mesh_texel(const GuiCompositorTrianglesCfg *args, embed_u32 x, embed_u32 y)
{
    const embed_u32 pixel = args->source->pixels[((size_t)y * args->source->width) + x];
    if (args->premultiplied != 0)
    {
        return pixel;
    }
    const embed_u32 alpha = pixel >> 24u;
    embed_u32 made = alpha << 24u;
    for (embed_u32 shift = 0u; shift < 24u; shift += 8u)
    {
        made |= compositor_scaled((pixel >> shift) & 0xffu, alpha) << shift;
    }
    return made;
}

// The column or row of the image at `place`. A place past an edge of the image takes the texel at that edge
EMBED_INLINE embed_u32 mesh_texel_place(float place, embed_u32 size)
{
    // The place is past -1 and below the side of the image plus 1. Thus its whole part fits
    const long long whole = (long long)arith_floor_f32(place);
    return (whole < 0LL) ? 0u : ((whole >= (long long)size) ? (size - 1u) : (embed_u32)whole);
}

// The color of the image at `u`, `v`, each 0 to 1 across the image: the nearest texel, or the mix of the four nearest
EMBED_INLINE embed_u32 mesh_sampled(const GuiCompositorTrianglesCfg *args, float u, float v)
{
    const float across = u * (float)args->source->width;
    const float down = v * (float)args->source->height;
    if (args->linear == 0)
    {
        return mesh_texel(args, mesh_texel_place(across, args->source->width),
                          mesh_texel_place(down, args->source->height));
    }
    const float left = across - 0.5f;
    const float top = down - 0.5f;
    const float left_whole = arith_floor_f32(left);
    const float top_whole = arith_floor_f32(top);
    // each share is 0 to 256
    const embed_u32 share_x = (embed_u32)(((left - left_whole) * 256.0f) + 0.5f);
    const embed_u32 share_y = (embed_u32)(((top - top_whole) * 256.0f) + 0.5f);
    const embed_u32 x0 = mesh_texel_place(left_whole, args->source->width);
    const embed_u32 x1 = mesh_texel_place(left_whole + 1.0f, args->source->width);
    const embed_u32 y0 = mesh_texel_place(top_whole, args->source->height);
    const embed_u32 y1 = mesh_texel_place(top_whole + 1.0f, args->source->height);
    const unsigned long long upper =
        mesh_mixed(mesh_spread(mesh_texel(args, x0, y0)), mesh_spread(mesh_texel(args, x1, y0)), share_x);
    const unsigned long long lower =
        mesh_mixed(mesh_spread(mesh_texel(args, x0, y1)), mesh_spread(mesh_texel(args, x1, y1)), share_x);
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
static int mesh_vertex_read(const GuiCompositorTrianglesCfg *args, embed_u32 index, MeshVertex *vertex)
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

// The triangle `a`, `b`, `c` filled into the target, whose area `area` is above 0. The box of the triangle goes one
// pixel past each side, since a divide of a place below 0 rounds toward 0
static void mesh_triangle_filled(const GuiCompositorTrianglesCfg *args, const MeshVertex *a, const MeshVertex *b,
                                 const MeshVertex *c, long long area)
{
    const GuiRaster *const target = args->target;
    const long long last_x = (long long)target->width - 1LL;
    const long long last_y = (long long)target->height - 1LL;
    const long long left = mesh_bounded((mesh_lowest(a->x, b->x, c->x) / MESH_STEPS) - 1LL, 0LL, last_x);
    const long long right = mesh_bounded((mesh_highest(a->x, b->x, c->x) / MESH_STEPS) + 1LL, 0LL, last_x);
    const long long top = mesh_bounded((mesh_lowest(a->y, b->y, c->y) / MESH_STEPS) - 1LL, 0LL, last_y);
    const long long bottom = mesh_bounded((mesh_highest(a->y, b->y, c->y) / MESH_STEPS) + 1LL, 0LL, last_y);
    // a pixel on an edge that its triangle does not take needs the edge above 0
    const long long bias_a = mesh_edge_takes(b, c) ? 0LL : -1LL;
    const long long bias_b = mesh_edge_takes(c, a) ? 0LL : -1LL;
    const long long bias_c = mesh_edge_takes(a, b) ? 0LL : -1LL;
    const float share = 1.0f / (float)area;
    for (long long y = top; y <= bottom; y += 1LL)
    {
        const long long center_y = (y * MESH_STEPS) + MESH_HALF;
        GuiColor *const row = target->pixels + ((size_t)y * target->width);
        for (long long x = left; x <= right; x += 1LL)
        {
            const long long center_x = (x * MESH_STEPS) + MESH_HALF;
            const long long weight_a = mesh_edge(b, c, center_x, center_y);
            const long long weight_b = mesh_edge(c, a, center_x, center_y);
            const long long weight_c = mesh_edge(a, b, center_x, center_y);
            if (((weight_a + bias_a) < 0LL) || ((weight_b + bias_b) < 0LL) || ((weight_c + bias_c) < 0LL))
            {
                continue;
            }
            const float part_a = (float)weight_a * share;
            const float part_b = (float)weight_b * share;
            const float part_c = (float)weight_c * share;
            const float u = (part_a * a->u) + (part_b * b->u) + (part_c * c->u);
            const float v = (part_a * a->v) + (part_b * b->v) + (part_c * c->v);
            row[x] = mesh_over(row[x], mesh_sampled(args, u, v));
        }
    }
}

int gui_compositor_triangles(const GuiCompositorTrianglesCfg *args)
{
    if (((args->count % 3u) != 0u) || (args->source == NULL) || (args->source->width == 0u) ||
        (args->source->height == 0u))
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
