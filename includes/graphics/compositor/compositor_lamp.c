// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_lamp.c: the lamps of a surface, the 2D lights of Unity. A lamp lights the layers that its bits name. A lit
// layer draws straight into the tile, not through the pool, in four steps.
//
// First, the normal of each pixel. Each command of the layer goes alone into a clear work tile. Its coverage blends its
// normal over the normal under it. A region or a sprite with a normal map gives the normal of its texel, and each other
// command gives the flat normal. Then, for a lamp of the tile with shadows, the casters make the self plane, the
// stencil and the unshadow plane of the tile.
//
// Second, the light of each blend style over the tile. Each lamp gives its color and its share at each pixel. The
// normal and the shadow scale that color. Then the lamp joins the lamps before it by its overlap.
//
// Third, the color. Each command goes alone into the clear work tile again. Each pixel of it takes the light of the
// styles, scaled by its mask, as the combine of Unity gives it. The pixel then goes over the target. A glyph run goes
// straight over the target, with no light.
//
// Last, each lamp with a volume, whose top layer this is, adds its light in empty space.
#include "compositor_internal.h"

#include "../../base/arith/arith.h"

// The step of a byte of a color, and of a byte of a normal. The least length of a way, which keeps a divide off 0.
// Half a turn, and the angle of the edge of a shadow at a softness of 1. The angle that the test of a cone adds to
// each side of it, which keeps the test safe. The greatest float below 1, the last share of
// a cookie that stays inside its rectangle
#define LAMP_BYTE (1.0f / 255.0f)
#define LAMP_UNIT (1.0f / 127.0f)
#define LAMP_NEAR 1.0e-6f
#define LAMP_HALF_TURN 3.14159265f
#define LAMP_SOFT_ANGLE (LAMP_HALF_TURN / 8.0f)
#define LAMP_CONE_MORE (LAMP_HALF_TURN / 360.0f)
#define LAMP_UNDER_ONE 0.99999994f

// the least light render scale, as Unity's 2D renderer gives it
#define LAMP_SCALE_LEAST 0.0625f

// the cone of a spot
#define LAMP_CONE_NONE 0u
#define LAMP_CONE_NARROW 1u
#define LAMP_CONE_WIDE 2u

// the place of a lamp that shares and keeps no light
#define LAMP_NO_PLACE 0xffffffffu

// the side of a block of a tile, whose pixels share one list of edges
#define LAMP_BLOCK 8

// the bits of the layers of a surface
#define LAMP_LAYER_BITS ((1u << COMPOSITOR_LAYERS) - 1u)

// The terms of a lamp that each pixel reads, made once for each tile. They are the lamp and its color times its
// intensity and the alpha of the color. Then comes the box that it lights in the tile, both ends in.
//
// For a spot, they are the unit of the way that it faces and the inner multiplier of Unity. Then come the outer and the
// inner angle as shares of a full turn, and 1 where it lights all round. Last come the powers of the falloff and of the
// edge of a shadow. Then come the sine of the half width of that edge, and how many edges reach the tile. `aimed` is
// 1 where every shadow goes the one way `aim_x`, `aim_y`, a unit.
//
// Last come the share of each channel that a full shadow keeps, and the volume color times the intensity and the
// alpha. The unit of the way that a cookie faces follows, up where the lamp faces nowhere.
//
// For fast normals, they hold the unit way to the lamp at each corner of the whole box of the lamp. The corners are top
// left, top right, bottom left and bottom right. Then come the top left corner and 1 over the width and the height of
// the box.
//
// Last is the cone of a spot, LAMP_CONE_NONE where the spot lights all round. A narrow cone is less than half a turn,
// and a wide cone is half a turn or more. Then come the ways along its two sides, the side toward -y from +x first.
//
// `soft_cosine` is the cosine of the half width of the edge of a shadow. Then come the terms of a block of the tile.
// The first is the count of the edges that cast at its pixels one by one. Then comes the shadow that covers the whole
// block, and that of the edges with no self shadows
typedef struct
{
    const CompositorLamp *lamp;
    float red;
    float green;
    float blue;
    float shadow_kept[3];
    float volume[3];
    float cookie_x;
    float cookie_y;
    embed_i32 left;
    embed_i32 top;
    embed_i32 right;
    embed_i32 bottom;
    float facing_x;
    float facing_y;
    float inner_share;
    float outer_turn;
    float inner_turn;
    int full;
    float power;
    float shadow_power;
    float soft;
    int aimed;
    float aim_x;
    float aim_y;
    embed_u32 edges;
    float corner[4][3];
    float corner_x;
    float corner_y;
    float corner_across;
    float corner_down;
    embed_u32 cone;
    float cone_x[2];
    float cone_y[2];
    float soft_cosine;
    embed_u32 near;
    float whole;
    float whole_other;
} LampTerms;

// the sides of the box that a lamp lights, in surface pixels and not cut to the surface
typedef struct
{
    float left;
    float top;
    float right;
    float bottom;
} LampExtent;

// The light of a lamp at a place, before the normal and the shadow. It holds its share, 0 to 1. It holds the color of
// its cookie on each channel, 1 where it has none
typedef struct
{
    float share;
    float red;
    float green;
    float blue;
} LampLight;

// The work of a lit tile: the compositor and the lane of the worker, the surface, the layer and its number. It is the
// target, its stride and the tile.
// Then comes the work, the tile and the reach of a texel of the light about it, cut to the surface. The normals and the
// planes of the shadows cover the work.
//
// Where the light has a render scale below 1, the light texture has `texels_x` by `texels_y` texels. `step_x` and
// `step_y` are the pixels of a texel, and `share_x` and `share_y` the texels of a pixel. The tile reads the texels from
// `texel_left` to `texel_right` and `texel_top` to `texel_bottom`, both ends in. `texels_x` is 0 where the light is
// whole.
//
// Last come the digests of the normals and of the planes of the work, which a kept light reads
typedef struct
{
    Compositor *compositor;
    CompositorLane *lane;
    const CompositorSurface *surface;
    const CompositorLayer *layer;
    embed_u32 layer_index;
    embed_u32 *target;
    embed_u32 stride;
    CompositorRect rect;
    CompositorRect work;
    embed_u32 texels_x;
    embed_u32 texels_y;
    float step_x;
    float step_y;
    float share_x;
    float share_y;
    embed_i32 texel_left;
    embed_i32 texel_top;
    embed_i32 texel_right;
    embed_i32 texel_bottom;
    embed_u64 normals_digest;
    embed_u64 planes_digest;
} LampTile;

// The two texels of a side whose light a pixel blends, as a bilinear sample of Unity reads them, and the share of the
// second. Each counts from the first texel that the tile reads
typedef struct
{
    embed_u32 low;
    embed_u32 high;
    float share;
} LampSpan;

EMBED_INLINE float lamp_saturate(float value)
{
    return (value < 0.0f) ? 0.0f : ((value > 1.0f) ? 1.0f : value);
}

// the place of the pixel `column`, `row` of the tile in the tile of light and the tile of pixels
EMBED_INLINE embed_u32 lamp_place(const LampTile *tile, embed_i32 column, embed_i32 row)
{
    // the pixel lies in the tile. Thus neither step is negative
    return ((embed_u32)(row - tile->rect.y) * COMPOSITOR_TILE) + (embed_u32)(column - tile->rect.x);
}

// the place of the pixel `column`, `row` of the work in the normals and the planes, row after row of the work
EMBED_INLINE embed_u32 lamp_work_place(const LampTile *tile, embed_i32 column, embed_i32 row)
{
    // the pixel lies in the work. Thus neither step is negative
    return ((embed_u32)(row - tile->work.y) * (embed_u32)tile->work.width) + (embed_u32)(column - tile->work.x);
}

// The texels about the pixel `pixel` along a side of `texels` texels, `share` texels to a pixel. The center of the
// pixel falls between the centers of two texels. A texel past an end of the side is the texel at that end, as a
// sampler that clamps reads it. The texels count from the texel `first`
static LampSpan lamp_span(embed_i32 pixel, float share, embed_u32 texels, embed_i32 first)
{
    const float place = (((float)pixel + 0.5f) * share) - 0.5f;
    // the place lies within a texel of the side, far inside an int. The side has 1 texel at least
    const embed_i32 low = (embed_i32)arith_floor_whole_f32(place);
    const float below = (float)low;
    const embed_i32 last = (embed_i32)texels - 1;
    const embed_i32 kept_low = (low < 0) ? 0 : ((low > last) ? last : low);
    const embed_i32 kept_high = ((low + 1) < 0) ? 0 : (((low + 1) > last) ? last : (low + 1));
    // the texels of the tile start at `first`, and a kept texel is one of them
    return (LampSpan){(embed_u32)(kept_low - first), (embed_u32)(kept_high - first), place - below};
}

// The power of the falloff curve of Unity for `strength`, 0 to 1. The curve is the share to the power ln(1 - b) /
// ln(b), with b = (127 * strength + 64) / 256. That b is the base of a row of the falloff lookup of Unity
// (Light2DLookupTexture.cs), whose 128 rows give b from 64 / 256 to 191 / 256
static float lamp_power(float strength)
{
    const float base = ((127.0f * lamp_saturate(strength)) + 64.0f) / 256.0f;
    return arith_log_f32(1.0f - base) / arith_log_f32(base);
}

// `share` on the falloff curve of the power `power`
static float lamp_curve(float share, float power)
{
    if (share <= 0.0f)
    {
        return 0.0f;
    }
    if (share >= 1.0f)
    {
        return 1.0f;
    }
    return arith_pow_f32(share, power);
}

float compositor_lamp_falloff(float share, float strength)
{
    return lamp_curve(share, lamp_power(strength));
}

void compositor_lamp_styles(CompositorStyle *style, const CompositorStyle *styles)
{
    if (styles != EMBED_NULL)
    {
        for (embed_u32 at = 0u; at < COMPOSITOR_STYLES; at += 1u)
        {
            style[at] = styles[at];
        }
        return;
    }
    style[0] = (CompositorStyle){.multiplicative = 1.0f, .additive = 0.0f, .channel = COMPOSITOR_MASK_NONE};
    style[1] = (CompositorStyle){.multiplicative = 0.0f, .additive = 1.0f, .channel = COMPOSITOR_MASK_NONE};
    style[2] = (CompositorStyle){.multiplicative = 1.0f, .additive = 0.0f, .channel = COMPOSITOR_MASK_RED};
    style[3] = (CompositorStyle){.multiplicative = 0.0f, .additive = 1.0f, .channel = COMPOSITOR_MASK_RED};
}

// 1 where two styles are the same, field by field
static int lamp_style_same(const CompositorStyle *one, const CompositorStyle *other)
{
    return (one->multiplicative == other->multiplicative) && (one->additive == other->additive) &&
           (one->channel == other->channel) && (one->inverted == other->inverted);
}

// 1 where two lamps are the same, field by field
static int lamp_same(const CompositorLamp *one, const CompositorLamp *other)
{
    return (one->kind == other->kind) && (one->layers == other->layers) && (one->style == other->style) &&
           (one->overlap == other->overlap) && (one->color == other->color) && (one->intensity == other->intensity) &&
           (one->x == other->x) && (one->y == other->y) && (one->facing_x == other->facing_x) &&
           (one->facing_y == other->facing_y) && (one->inner_radius == other->inner_radius) &&
           (one->outer_radius == other->outer_radius) && (one->inner_angle == other->inner_angle) &&
           (one->outer_angle == other->outer_angle) && (one->falloff == other->falloff) &&
           (one->falloff_strength == other->falloff_strength) && (one->first_point == other->first_point) &&
           (one->point_count == other->point_count) && (one->image == other->image) &&
           (one->source_x == other->source_x) && (one->source_y == other->source_y) && (one->width == other->width) &&
           (one->height == other->height) && (one->left == other->left) && (one->top == other->top) &&
           (one->wide == other->wide) && (one->high == other->high) &&
           (one->shadow_strength == other->shadow_strength) && (one->shadow_softness == other->shadow_softness) &&
           (one->shadow_falloff == other->shadow_falloff) && (one->volume == other->volume) &&
           (one->volume_shadow == other->volume_shadow) && (one->normals == other->normals) &&
           (one->normal_distance == other->normal_distance) && (one->cookie == other->cookie) &&
           (one->shadow_color == other->shadow_color) && (one->volume_color == other->volume_color) &&
           (one->shadow_length == other->shadow_length) && (one->shadow_way_x == other->shadow_way_x) &&
           (one->shadow_way_y == other->shadow_way_y) && (one->shadow_back == other->shadow_back) &&
           (one->rendering == other->rendering);
}

// 1 where two edges are the same, field by field. The shape of `other` starts `moved` edges after the shape of `one`,
// and an edge with no shape has no such step. The step wraps as an unsigned count
static int lamp_edge_same(const CompositorEdge *one, const CompositorEdge *other, embed_u32 moved)
{
    const embed_u32 first = one->first + ((one->count != 0u) ? moved : 0u);
    return (one->x0 == other->x0) && (one->y0 == other->y0) && (one->x1 == other->x1) && (one->y1 == other->y1) &&
           (one->layers == other->layers) && (one->cast == other->cast) && (one->self == other->self) &&
           (one->fills == other->fills) && (first == other->first) && (one->count == other->count);
}

// 1 where the edge at `at` of the `count` edges given names a shape among them that holds it, or names no shape
static int lamp_edge_whole(const CompositorEdge *edge, embed_u32 at, embed_u32 count)
{
    const embed_u64 end = (embed_u64)edge->first + edge->count;
    return (edge->count == 0u) || ((at >= edge->first) && (at < end) && (end <= count));
}

// 1 where the lamp `lamp` is whole: each field in its table, its points in the points given, its cookie in its image
static int lamp_valid(const Compositor *compositor, const CompositorLamp *lamp, embed_u32 point_count)
{
    const int pointed = (lamp->kind == COMPOSITOR_LAMP_FREEFORM) || (lamp->kind == COMPOSITOR_LAMP_MESH);
    const int cookied = (lamp->kind == COMPOSITOR_LAMP_SPOT) || (lamp->kind == COMPOSITOR_LAMP_SPRITE) || pointed;
    if ((lamp->kind >= COMPOSITOR_LAMP_KINDS) || (lamp->style >= COMPOSITOR_STYLES) ||
        (lamp->overlap > COMPOSITOR_OVERLAP_ALPHA_BLEND) || (lamp->normals > COMPOSITOR_NORMALS_ACCURATE) ||
        (lamp->cookie > 1u) || ((lamp->cookie == 1u) && !cookied))
    {
        return 0;
    }
    if (pointed && ((lamp->point_count < 3u) || (lamp->first_point > point_count) ||
                    (lamp->point_count > (point_count - lamp->first_point))))
    {
        return 0;
    }
    // the points of a mesh lamp are whole triangles
    if ((lamp->kind == COMPOSITOR_LAMP_MESH) && ((lamp->point_count % 3u) != 0u))
    {
        return 0;
    }
    if ((lamp->kind == COMPOSITOR_LAMP_SPRITE) || (lamp->cookie == 1u))
    {
        if ((lamp->image >= COMPOSITOR_IMAGES) || (compositor->image[lamp->image].pixels == EMBED_NULL) ||
            (lamp->width == 0u) || (lamp->height == 0u))
        {
            return 0;
        }
        const CompositorImage *const image = &compositor->image[lamp->image];
        const int boxed = (lamp->cookie == 0u) || ((lamp->wide > 0.0f) && (lamp->high > 0.0f));
        return boxed && (lamp->source_x <= image->width) && (lamp->width <= (image->width - lamp->source_x)) &&
               (lamp->source_y <= image->height) && (lamp->height <= (image->height - lamp->source_y));
    }
    return 1;
}

// The box that a lamp lights, as the mesh of its light covers it in Unity. A global lamp lights the whole surface. The
// turned box of a sprite lamp has a box along the axes that holds it
static LampExtent lamp_extent(const CompositorSurface *surface, const CompositorLamp *lamp,
                              const CompositorPoint *points)
{
    float left = 0.0f;
    float top = 0.0f;
    float right = (float)surface->width;
    float bottom = (float)surface->height;
    if (lamp->kind == COMPOSITOR_LAMP_SPOT)
    {
        left = lamp->x - lamp->outer_radius;
        top = lamp->y - lamp->outer_radius;
        right = lamp->x + lamp->outer_radius;
        bottom = lamp->y + lamp->outer_radius;
    }
    else if ((lamp->kind == COMPOSITOR_LAMP_FREEFORM) || (lamp->kind == COMPOSITOR_LAMP_MESH))
    {
        const CompositorPoint *const point = points + lamp->first_point;
        left = point[0].x;
        right = point[0].x;
        top = point[0].y;
        bottom = point[0].y;
        for (embed_u32 at = 1u; at < lamp->point_count; at += 1u)
        {
            left = (point[at].x < left) ? point[at].x : left;
            right = (point[at].x > right) ? point[at].x : right;
            top = (point[at].y < top) ? point[at].y : top;
            bottom = (point[at].y > bottom) ? point[at].y : bottom;
        }
        // a mesh lamp has no band
        const int banded = (lamp->kind == COMPOSITOR_LAMP_FREEFORM) && (lamp->falloff > 0.0f);
        const float band = banded ? lamp->falloff : 0.0f;
        left -= band;
        top -= band;
        right += band;
        bottom += band;
    }
    else if (lamp->kind == COMPOSITOR_LAMP_SPRITE)
    {
        left = lamp->left;
        top = lamp->top;
        right = lamp->left + lamp->wide;
        bottom = lamp->top + lamp->high;
        const float way = arith_root_f32((lamp->facing_x * lamp->facing_x) + (lamp->facing_y * lamp->facing_y));
        if ((lamp->cookie == 1u) && (way >= LAMP_NEAR))
        {
            const float lean_x = arith_abs_f32(lamp->facing_x) / way;
            const float lean_y = arith_abs_f32(lamp->facing_y) / way;
            const float half_wide = 0.5f * ((lamp->wide * lean_y) + (lamp->high * lean_x));
            const float half_high = 0.5f * ((lamp->wide * lean_x) + (lamp->high * lean_y));
            const float middle_x = lamp->left + (0.5f * lamp->wide);
            const float middle_y = lamp->top + (0.5f * lamp->high);
            left = middle_x - half_wide;
            top = middle_y - half_high;
            right = middle_x + half_wide;
            bottom = middle_y + half_high;
        }
    }
    return (LampExtent){left, top, right, bottom};
}

// The box that a lamp lights, cut to the surface, in whole pixels. The box is empty where the lamp lights nothing on
// the surface
static CompositorRect lamp_box(const CompositorSurface *surface, const CompositorLamp *lamp,
                               const CompositorPoint *points)
{
    const LampExtent extent = lamp_extent(surface, lamp, points);
    float left = extent.left;
    float top = extent.top;
    float right = extent.right;
    float bottom = extent.bottom;
    left = (left < 0.0f) ? 0.0f : left;
    top = (top < 0.0f) ? 0.0f : top;
    right = (right > (float)surface->width) ? (float)surface->width : right;
    bottom = (bottom > (float)surface->height) ? (float)surface->height : bottom;
    if ((right <= left) || (bottom <= top))
    {
        return (CompositorRect){0, 0, 0, 0};
    }
    // the sides lie inside the surface, far inside an int
    const embed_i32 from_x = (embed_i32)arith_floor_whole_f32(left);
    const embed_i32 from_y = (embed_i32)arith_floor_whole_f32(top);
    const embed_i32 to_x = (embed_i32)arith_ceil_whole_f32(right);
    const embed_i32 to_y = (embed_i32)arith_ceil_whole_f32(bottom);
    return (CompositorRect){from_x, from_y, to_x - from_x, to_y - from_y};
}

// The box `rect` of `surface` marked dirty, where it is not empty. Where the light has a render scale below 1, the box
// grows by the reach of a texel. A pixel blends the light of the texels about it
static void lamp_damage(Compositor *compositor, embed_u32 surface, CompositorRect rect)
{
    const CompositorSurface *const read = &compositor->surface[surface];
    const embed_i32 across = compositor_lamp_reach(read->width, read->light_scale);
    const embed_i32 down = compositor_lamp_reach(read->height, read->light_scale);
    if ((rect.width > 0) && (rect.height > 0))
    {
        const CompositorRect grown = {rect.x - across, rect.y - down, rect.width + (2 * across),
                                      rect.height + (2 * down)};
        compositor_damage(&(CompositorDamageCfg){.compositor = compositor, .surface = surface, .rect = grown});
    }
}

// each tile of the layers of `layers` marked for a new draw, so that a pool tile from before the lamps draws again
static void lamp_layers_mark(CompositorSurface *surface, embed_u32 layers)
{
    const embed_u32 cells = surface->columns * surface->rows;
    for (embed_u32 at = 0u; at < COMPOSITOR_LAYERS; at += 1u)
    {
        if (((layers >> at) & 1u) == 0u)
        {
            continue;
        }
        for (embed_u32 cell = 0u; cell < cells; cell += 1u)
        {
            surface->layer[at].dirty[cell >> 6u] |= 1ULL << (cell & 63u);
        }
    }
}

int compositor_lamps(const CompositorLampsCfg *args)
{
    Compositor *const compositor = args->compositor;
    if ((args->surface >= COMPOSITOR_SURFACES) || !compositor->surface[args->surface].open ||
        (args->count > compositor->lamps_room) || (args->point_count > compositor->points_room) ||
        ((args->count != 0u) && (args->lamps == EMBED_NULL)) ||
        ((args->point_count != 0u) && (args->points == EMBED_NULL)) ||
        ((args->hdr_scale != 0.0f) && !((args->hdr_scale >= 1.0f) && (args->hdr_scale <= 32767.0f))) ||
        ((args->light_scale != 0.0f) && !((args->light_scale >= LAMP_SCALE_LEAST) && (args->light_scale <= 1.0f))))
    {
        return 0;
    }
    // a light render scale of 0 is the whole light
    const float light_scale = (args->light_scale == 0.0f) ? 1.0f : args->light_scale;
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        if (!lamp_valid(compositor, &args->lamps[at], args->point_count))
        {
            return 0;
        }
    }
    CompositorSurface *const surface = &compositor->surface[args->surface];
    const CompositorRect whole = {0, 0, (embed_i32)surface->width, (embed_i32)surface->height};
    CompositorStyle style[COMPOSITOR_STYLES];
    compositor_lamp_styles(style, args->styles);
    int changed_all = 0;
    for (embed_u32 at = 0u; at < COMPOSITOR_STYLES; at += 1u)
    {
        changed_all |= !lamp_style_same(&style[at], &surface->style[at]);
    }
    embed_u32 lamp_layers = 0u;
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        lamp_layers |= args->lamps[at].layers & LAMP_LAYER_BITS;
    }
    changed_all |= (lamp_layers != surface->lamp_layers) || (args->hdr_scale != surface->hdr_scale) ||
                   (light_scale != surface->light_scale);
    // Each lamp that changed marks the box that it lit and the box that it lights now. A lamp compares its fields, and
    // a freeform or a mesh lamp its points too. The old box and the old lamp at a place go before the new ones take
    // that place
    const embed_u32 most = (args->count > surface->lamps) ? args->count : surface->lamps;
    for (embed_u32 at = 0u; at < most; at += 1u)
    {
        const CompositorLamp *const lamp = (at < args->count) ? &args->lamps[at] : EMBED_NULL;
        const CompositorLamp *const old = (at < surface->lamps) ? &surface->lamp[at] : EMBED_NULL;
        int changed = (lamp == EMBED_NULL) || (old == EMBED_NULL) || !lamp_same(lamp, old);
        if (!changed && ((lamp->kind == COMPOSITOR_LAMP_FREEFORM) || (lamp->kind == COMPOSITOR_LAMP_MESH)))
        {
            for (embed_u32 point = 0u; point < lamp->point_count; point += 1u)
            {
                const CompositorPoint *const now = &args->points[lamp->first_point + point];
                const CompositorPoint *const before = &surface->point[old->first_point + point];
                changed |= (now->x != before->x) || (now->y != before->y);
            }
        }
        if (old != EMBED_NULL)
        {
            if (changed)
            {
                lamp_damage(compositor, args->surface, surface->lamp_box[at]);
            }
        }
        if (lamp != EMBED_NULL)
        {
            surface->lamp_box[at] = lamp_box(surface, lamp, args->points);
            if (changed)
            {
                lamp_damage(compositor, args->surface, surface->lamp_box[at]);
            }
            surface->lamp[at] = *lamp;
        }
    }
    for (embed_u32 at = 0u; at < args->point_count; at += 1u)
    {
        surface->point[at] = args->points[at];
    }
    if (changed_all)
    {
        lamp_layers_mark(surface, surface->lamp_layers & ~lamp_layers);
        lamp_damage(compositor, args->surface, whole);
    }
    compositor_lamp_styles(surface->style, style);
    surface->lamps = args->count;
    surface->points = args->point_count;
    surface->lamp_layers = lamp_layers;
    surface->hdr_scale = args->hdr_scale;
    surface->light_scale = light_scale;
    return 1;
}

// 1 where the casters block the light of `lamp`, or its light in empty space
static int lamp_shadowed(const CompositorLamp *lamp)
{
    return (lamp->kind != COMPOSITOR_LAMP_GLOBAL) &&
           ((lamp->shadow_strength > 0.0f) || ((lamp->volume > 0.0f) && (lamp->volume_shadow > 0.0f)));
}

// the cross of the ways `one` and `other`: positive where `other` turns from `one` toward +y from +x
EMBED_INLINE float lamp_cross(float one_x, float one_y, float other_x, float other_y)
{
    return (one_x * other_y) - (one_y * other_x);
}

// The way from the light to a corner of an edge, turned out from the edge by the half width of the shadow's edge.
// `turn` is +1 or -1, the way that the turn goes
typedef struct
{
    float x;
    float y;
} LampWay;

static LampWay lamp_way_turned(float way_x, float way_y, float sine, float cosine, float turn)
{
    const float signed_sine = sine * turn;
    return (LampWay){(way_x * cosine) - (way_y * signed_sine), (way_x * signed_sine) + (way_y * cosine)};
}

// 1 where the cone of the spot of `terms` holds no part of the ways from the lamp that `way` bounds, `count` of them.
// The ways bound a convex set, less than half a turn or a whole box. A narrow cone is the ground inside both its sides.
// It holds none of the set where every way is outside one side. The ground outside a wide cone is outside both sides
static int lamp_cone_misses(const LampTerms *terms, const LampWay *way, embed_u32 count)
{
    if (terms->cone == LAMP_CONE_NONE)
    {
        return 0;
    }
    int inside[2] = {0, 0};
    int inside_either = 0;
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        const int first = lamp_cross(terms->cone_x[0], terms->cone_y[0], way[at].x, way[at].y) >= 0.0f;
        const int second = lamp_cross(terms->cone_x[1], terms->cone_y[1], way[at].x, way[at].y) <= 0.0f;
        inside[0] |= first;
        inside[1] |= second;
        inside_either |= first || second;
    }
    return (terms->cone == LAMP_CONE_NARROW) ? (!inside[0] || !inside[1]) : !inside_either;
}

// 1 where the spot of `terms` can light some pixel of the box `left` to `right`, `top` to `bottom` of its terms. The
// box is out of its light past its radius, and where its cone misses the box
static int lamp_spot_lights(const LampTerms *terms)
{
    const CompositorLamp *const lamp = terms->lamp;
    const float left = (float)terms->left - lamp->x;
    const float top = (float)terms->top - lamp->y;
    const float right = ((float)terms->right + 1.0f) - lamp->x;
    const float bottom = ((float)terms->bottom + 1.0f) - lamp->y;
    // the way to the nearest place of the box
    const float near_x = (left > 0.0f) ? left : ((right < 0.0f) ? right : 0.0f);
    const float near_y = (top > 0.0f) ? top : ((bottom < 0.0f) ? bottom : 0.0f);
    if (((near_x * near_x) + (near_y * near_y)) > (lamp->outer_radius * lamp->outer_radius))
    {
        return 0;
    }
    const LampWay corner[4] = {{left, top}, {right, top}, {left, bottom}, {right, bottom}};
    return !lamp_cone_misses(terms, corner, 4u);
}

// 1 where the edge `edge` can shadow some pixel of the box `left` to `right`, `top` to `bottom`, from the lamp at
// `light_x`, `light_y`. Each face of an edge casts, as Unity draws the shadow with no cull. An edge on the line of the
// light casts nothing. The test is safe: it keeps an edge that shadows no pixel at times, but it never drops one that
// shadows a pixel. An edge whose shadow lies out of the cone of a spot shadows nothing that the spot lights.
//
// A shadow with a length ends inside the box of the edge, grown by that length over the cosine of the softness. A fin
// goes that far at its side
static int lamp_edge_reaches(const LampTerms *terms, const CompositorEdge *edge, float light_x, float light_y,
                             float soft_cosine)
{
    const float edge_x = edge->x1 - edge->x0;
    const float edge_y = edge->y1 - edge->y0;
    const float corner_x[4] = {(float)terms->left, (float)terms->right + 1.0f, (float)terms->left,
                               (float)terms->right + 1.0f};
    const float corner_y[4] = {(float)terms->top, (float)terms->top, (float)terms->bottom + 1.0f,
                               (float)terms->bottom + 1.0f};
    if (terms->lamp->shadow_length > 0.0f)
    {
        const float grown = terms->lamp->shadow_length / soft_cosine;
        const float least_x = ((edge_x < 0.0f) ? edge->x1 : edge->x0) - grown;
        const float least_y = ((edge_y < 0.0f) ? edge->y1 : edge->y0) - grown;
        const float most_x = ((edge_x < 0.0f) ? edge->x0 : edge->x1) + grown;
        const float most_y = ((edge_y < 0.0f) ? edge->y0 : edge->y1) + grown;
        if ((corner_x[1] < least_x) || (corner_x[0] > most_x) || (corner_y[2] < least_y) || (corner_y[0] > most_y))
        {
            return 0;
        }
    }
    if (terms->aimed)
    {
        // An aimed shadow reaches a box that some corner of it lies past the edge's line on the aim. A fin also
        // reaches a corner past an end of the edge on the aim. An edge along the aim casts nothing.
        //
        // The shadow lies between two lines. Each goes through an end of the edge, along the aim turned out by the
        // softness. For each line, some corner lies on the side of the shadow
        const float aim_side = lamp_cross(edge_x, edge_y, terms->aim_x, terms->aim_y);
        const LampWay left = lamp_way_turned(terms->aim_x, terms->aim_y, terms->soft, soft_cosine, -1.0f);
        const LampWay right = lamp_way_turned(terms->aim_x, terms->aim_y, terms->soft, soft_cosine, 1.0f);
        const float left_first = lamp_cross(left.x, left.y, edge->x0, edge->y0);
        const float left_second = lamp_cross(left.x, left.y, edge->x1, edge->y1);
        const float right_first = lamp_cross(right.x, right.y, edge->x0, edge->y0);
        const float right_second = lamp_cross(right.x, right.y, edge->x1, edge->y1);
        const float left_line = (left_first < left_second) ? left_first : left_second;
        const float right_line = (right_first > right_second) ? right_first : right_second;
        int past = 0;
        int inside_left = 0;
        int inside_right = 0;
        for (embed_u32 at = 0u; (at < 4u) && (aim_side != 0.0f); at += 1u)
        {
            past |= (lamp_cross(edge_x, edge_y, corner_x[at] - edge->x0, corner_y[at] - edge->y0) * aim_side) > 0.0f;
            past |= (terms->soft > 0.0f) &&
                    ((((corner_x[at] - edge->x0) * terms->aim_x) + ((corner_y[at] - edge->y0) * terms->aim_y)) > 0.0f);
            past |= (terms->soft > 0.0f) &&
                    ((((corner_x[at] - edge->x1) * terms->aim_x) + ((corner_y[at] - edge->y1) * terms->aim_y)) > 0.0f);
            inside_left |= lamp_cross(left.x, left.y, corner_x[at], corner_y[at]) >= left_line;
            inside_right |= lamp_cross(right.x, right.y, corner_x[at], corner_y[at]) <= right_line;
        }
        return past && inside_left && inside_right;
    }
    const float light_side = lamp_cross(edge_x, edge_y, light_x - edge->x0, light_y - edge->y0);
    if (light_side == 0.0f)
    {
        return 0;
    }
    // The box lies on the side of the light of the edge's line: it is not behind the edge. A fin of a soft shadow also
    // reaches a box past an end of the edge on the way from the light
    const int soft = terms->soft > 0.0f;
    int behind = 0;
    for (embed_u32 at = 0u; at < 4u; at += 1u)
    {
        behind |= (lamp_cross(edge_x, edge_y, corner_x[at] - edge->x0, corner_y[at] - edge->y0) * light_side) < 0.0f;
        behind |= soft && ((((corner_x[at] - edge->x0) * (edge->x0 - light_x)) +
                            ((corner_y[at] - edge->y0) * (edge->y0 - light_y))) > 0.0f);
        behind |= soft && ((((corner_x[at] - edge->x1) * (edge->x1 - light_x)) +
                            ((corner_y[at] - edge->y1) * (edge->y1 - light_y))) > 0.0f);
    }
    if (!behind)
    {
        return 0;
    }
    // The box lies past one side of the wedge from the light through the two ends, widened by the edge of the shadow.
    // The test holds only while the widened wedge is less than half a turn
    const float first_x = edge->x0 - light_x;
    const float first_y = edge->y0 - light_y;
    const float second_x = edge->x1 - light_x;
    const float second_y = edge->y1 - light_y;
    const float orient = (lamp_cross(first_x, first_y, second_x, second_y) >= 0.0f) ? 1.0f : -1.0f;
    const LampWay first = lamp_way_turned(first_x, first_y, terms->soft, soft_cosine, -orient);
    const LampWay second = lamp_way_turned(second_x, second_y, terms->soft, soft_cosine, orient);
    if ((lamp_cross(first.x, first.y, second.x, second.y) * orient) <= 0.0f)
    {
        return 1;
    }
    const LampWay sides[2] = {first, second};
    if (lamp_cone_misses(terms, sides, 2u))
    {
        return 0;
    }
    int inside_first = 0;
    int inside_second = 0;
    for (embed_u32 at = 0u; at < 4u; at += 1u)
    {
        const float corner_way_x = corner_x[at] - light_x;
        const float corner_way_y = corner_y[at] - light_y;
        inside_first |= (lamp_cross(first.x, first.y, corner_way_x, corner_way_y) * orient) > 0.0f;
        inside_second |= (lamp_cross(second.x, second.y, corner_way_x, corner_way_y) * orient) < 0.0f;
    }
    return inside_first && inside_second;
}

// 1 where the pixel lies inside a side of the wedge, else 0. `sine` is the sine from the side to the pixel, positive
// inward, and `cosine` its cosine. Past a quarter turn, the sign of the sine alone tells the side.
//
// The side holds the way along it where `closed` is 1, and else lets it go. The first side of an edge holds that way,
// and the second side lets it go. Two edges that meet at a corner find the same sine there, with opposite signs. Thus
// the way through the corner is in exactly one of the two shadows
static int lamp_side(float sine, float cosine, int closed)
{
    const float toward = (cosine >= 0.0f) ? sine : ((sine >= 0.0f) ? 1.0f : -1.0f);
    return (toward > 0.0f) || (closed && (toward == 0.0f));
}

// The share of a shadow at `depth` pixels past the edge that casts it. A lamp with no shadow length gives 1. Past the
// length it gives 0. Over the back band of the length, the share falls from 1 to 0
static float lamp_end(const LampTerms *terms, float depth)
{
    const float length = terms->lamp->shadow_length;
    if (length <= 0.0f)
    {
        return 1.0f;
    }
    if (depth > length)
    {
        return 0.0f;
    }
    const float band = length * lamp_saturate(terms->lamp->shadow_back);
    return (depth <= (length - band)) ? 1.0f : lamp_saturate((length - depth) / band);
}

// The fin of the soft shadow at the corner `corner_x`, `corner_y`, as Unity draws it. `unit_x`, `unit_y` is the way
// from the light through the corner. The fin starts at the corner and covers each way from it that turns less than the
// angle of the softness. It is 1 along the way from the light and falls to 0 at that angle. A place before the
// corner is out of the fin. The fin ends with the length of the shadow
static float lamp_fin(const LampTerms *terms, float corner_x, float corner_y, float unit_x, float unit_y, float x,
                      float y)
{
    const float gap_x = x - corner_x;
    const float gap_y = y - corner_y;
    const float along = (gap_x * unit_x) + (gap_y * unit_y);
    if ((terms->soft <= 0.0f) || (along <= 0.0f))
    {
        return 0.0f;
    }
    const float gap = arith_root_f32((gap_x * gap_x) + (gap_y * gap_y));
    const float across = lamp_cross(unit_x, unit_y, gap_x, gap_y) / gap;
    return lamp_saturate(1.0f - (((across < 0.0f) ? -across : across) / terms->soft)) * lamp_end(terms, along);
}

// 1 where the place `x`, `y` lies inside the shape of the edge `edge`, by the rule of an odd count of crossings
static int lamp_within(const CompositorSurface *surface, const CompositorEdge *edge, float x, float y)
{
    int inside = 0;
    for (embed_u32 at = edge->first; at < (edge->first + edge->count); at += 1u)
    {
        const CompositorEdge *const side = &surface->edge[at];
        if (((side->y0 > y) != (side->y1 > y)) &&
            (x < ((((side->x1 - side->x0) * (y - side->y0)) / (side->y1 - side->y0)) + side->x0)))
        {
            inside = !inside;
        }
    }
    return inside;
}

// the box of the closed outline of the `count` edges of `side`
static LampExtent lamp_shape_extent(const CompositorEdge *side, embed_u32 count)
{
    LampExtent extent = {side->x0, side->y0, side->x0, side->y0};
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        extent.left = (side[at].x1 < extent.left) ? side[at].x1 : extent.left;
        extent.top = (side[at].y1 < extent.top) ? side[at].y1 : extent.top;
        extent.right = (side[at].x1 > extent.right) ? side[at].x1 : extent.right;
        extent.bottom = (side[at].y1 > extent.bottom) ? side[at].y1 : extent.bottom;
    }
    return extent;
}

// The inside of the shape of `edge` put into the planes of the work at full cover. A shape with self shadows fills the
// self plane. Another shape sets the stencil and fills the unshadow plane. The test covers the box of the shape in the
// work, and a pixel is inside where its center is
static void lamp_shape_fill(const LampTile *tile, const CompositorEdge *edge)
{
    const LampExtent shape = lamp_shape_extent(&tile->surface->edge[edge->first], edge->count);
    float left = shape.left;
    float top = shape.top;
    float right = shape.right;
    float bottom = shape.bottom;
    const float work_right = (float)(tile->work.x + tile->work.width);
    const float work_bottom = (float)(tile->work.y + tile->work.height);
    left = (left < (float)tile->work.x) ? (float)tile->work.x : left;
    top = (top < (float)tile->work.y) ? (float)tile->work.y : top;
    right = (right > work_right) ? work_right : right;
    bottom = (bottom > work_bottom) ? work_bottom : bottom;
    if ((right <= left) || (bottom <= top))
    {
        return;
    }
    // the box lies inside the work, far inside an int
    const embed_i32 from_x = (embed_i32)arith_floor_whole_f32(left);
    const embed_i32 from_y = (embed_i32)arith_floor_whole_f32(top);
    const embed_i32 to_x = (embed_i32)arith_ceil_whole_f32(right);
    const embed_i32 to_y = (embed_i32)arith_ceil_whole_f32(bottom);
    float *const planes = tile->lane->lamp_planes;
    for (embed_i32 row = from_y; row < to_y; row += 1)
    {
        for (embed_i32 column = from_x; column < to_x; column += 1)
        {
            if (!lamp_within(tile->surface, edge, (float)column + 0.5f, (float)row + 0.5f))
            {
                continue;
            }
            float *const plane = planes + ((embed_u64)lamp_work_place(tile, column, row) * 3u);
            plane[0] = edge->self ? 1.0f : plane[0];
            plane[1] = edge->self ? plane[1] : 1.0f;
            plane[2] = edge->self ? plane[2] : 1.0f;
        }
    }
}

// The shadow of the edge `edge` at the place `x`, `y`, where every shadow goes the one aim of the lamp. The hard
// shadow is the strip from the edge along the aim, and its two sides keep the rule of lamp_side. Each end of the edge
// gives a fin along the aim. The edge gives the most of the three
static float lamp_shadow_aimed(const LampTerms *terms, const CompositorEdge *edge, float x, float y)
{
    const float edge_x = edge->x1 - edge->x0;
    const float edge_y = edge->y1 - edge->y0;
    const float aim_side = lamp_cross(edge_x, edge_y, terms->aim_x, terms->aim_y);
    if (aim_side == 0.0f)
    {
        return 0.0f;
    }
    // the place lies `depth` pixels past the edge's line along the aim, and the aim is a unit
    const float depth = lamp_cross(edge_x, edge_y, x - edge->x0, y - edge->y0) / aim_side;
    const float orient = (aim_side < 0.0f) ? 1.0f : -1.0f;
    const int hard = (depth > 0.0f) &&
                     lamp_side(lamp_cross(terms->aim_x, terms->aim_y, x - edge->x0, y - edge->y0) * orient, 1.0f, 1) &&
                     lamp_side(lamp_cross(terms->aim_x, terms->aim_y, x - edge->x1, y - edge->y1) * -orient, 1.0f, 0);
    const float first_fin = lamp_fin(terms, edge->x0, edge->y0, terms->aim_x, terms->aim_y, x, y);
    const float second_fin = lamp_fin(terms, edge->x1, edge->y1, terms->aim_x, terms->aim_y, x, y);
    const float fin = (first_fin > second_fin) ? first_fin : second_fin;
    const float body = hard ? lamp_end(terms, depth) : 0.0f;
    return (body > fin) ? body : fin;
}

// The shadow at the place `x`, `y`, the pixel `place` of the tile, from 0 to 1, as Unity's APPLY_SHADOWS gives it.
// Each edge that reaches the tile gives a hard shadow, the product of its two sides, where the place is behind it.
// Each end of the edge gives a fin of the soft shadow, and the edge gives the most of the three. The edges join by
// their greatest, and the hard shadows of the edges of one caster meet with no line of light. The falloff curve of the
// shadow then shapes the greatest.
//
// The hard shadow ends with the length of the shadow, past the place where the ray from the lamp crosses the edge. An
// aimed lamp takes lamp_shadow_aimed for each edge.
//
// The greatest shadow of the edges goes into `cast`. The greatest shadow of the edges with no self shadows goes into
// `cast_other`. Neither reads a plane of a layer. Thus the layers of a tile share them. The edges are those of the
// block of the place, as lamp_block_make lists them.
//
// Off the stencil, the shadow is the greatest of the self plane and the shadow of every edge. On the stencil, the
// edges of casters with self shadows give nothing. There the shadow of the other edges takes 1 less the unshadow
// plane, and the self plane joins it by the greatest
static void lamp_cast(const LampTile *tile, const LampTerms *terms, float x, float y, CompositorReach *reach)
{
    const CompositorLamp *const lamp = terms->lamp;
    const embed_u32 *const reaching = tile->lane->edge_reaching;
    const CompositorWedge *const wedges = tile->lane->edge_wedge;
    reach->cast = terms->whole;
    reach->cast_other = terms->whole_other;
    const float way_x = x - lamp->x;
    const float way_y = y - lamp->y;
    const float length = arith_root_f32((way_x * way_x) + (way_y * way_y));
    if (!terms->aimed && (length < LAMP_NEAR))
    {
        return;
    }
    const float unit_x = terms->aimed ? 0.0f : (way_x / length);
    const float unit_y = terms->aimed ? 0.0f : (way_y / length);
    float shadow = terms->whole;
    float other = terms->whole_other;
    for (embed_u32 next = 0u; (next < terms->near) && (other < 1.0f); next += 1u)
    {
        const embed_u32 at = tile->lane->edge_block[next];
        const CompositorEdge *const edge = &tile->surface->edge[reaching[at]];
        // an edge with self shadows adds nothing once the shadow of all the edges is full
        if (edge->self && (shadow >= 1.0f))
        {
            continue;
        }
        if (terms->aimed)
        {
            const float cast = lamp_shadow_aimed(terms, edge, x, y);
            shadow = (cast > shadow) ? cast : shadow;
            other = (!edge->self && (cast > other)) ? cast : other;
            continue;
        }
        const CompositorWedge *const wedge = &wedges[at];
        const float edge_x = edge->x1 - edge->x0;
        const float edge_y = edge->y1 - edge->y0;
        const int behind = (lamp_cross(edge_x, edge_y, x - edge->x0, y - edge->y0) * wedge->light_side) < 0.0f;
        const int hard = behind &&
                         lamp_side(lamp_cross(wedge->first_x, wedge->first_y, unit_x, unit_y) * wedge->orient,
                                   (wedge->first_x * unit_x) + (wedge->first_y * unit_y), 1) &&
                         lamp_side(lamp_cross(wedge->second_x, wedge->second_y, unit_x, unit_y) * -wedge->orient,
                                   (wedge->second_x * unit_x) + (wedge->second_y * unit_y), 0);
        const float first_fin = lamp_fin(terms, edge->x0, edge->y0, wedge->first_x, wedge->first_y, x, y);
        const float second_fin = lamp_fin(terms, edge->x1, edge->y1, wedge->second_x, wedge->second_y, x, y);
        const float fin = (first_fin > second_fin) ? first_fin : second_fin;
        // The ray from the lamp through the place crosses the edge's line `crossing` pixels from the lamp. The place
        // is behind the edge only where that cross is not zero
        const float crossing = hard ? (-wedge->light_side / lamp_cross(edge_x, edge_y, unit_x, unit_y)) : 0.0f;
        const float body = hard ? lamp_end(terms, length - crossing) : 0.0f;
        const float cast = (body > fin) ? body : fin;
        shadow = (cast > shadow) ? cast : shadow;
        other = (!edge->self && (cast > other)) ? cast : other;
    }
    reach->cast = shadow;
    reach->cast_other = other;
}

// The shadow of `reach` on the pixel `place` of the work, from 0 to 1, with the planes of the layer. The falloff curve
// shapes the cast of the edges first
static float lamp_shadow(const LampTile *tile, const LampTerms *terms, const CompositorReach *reach, embed_u32 place)
{
    const float *const plane = tile->lane->lamp_planes + ((embed_u64)place * 3u);
    const int stencil = plane[1] > 0.0f;
    const float curved = lamp_curve(stencil ? reach->cast_other : reach->cast, terms->shadow_power);
    const float projected = stencil ? (curved * (1.0f - plane[2])) : curved;
    return (plane[0] > projected) ? plane[0] : projected;
}

// The work of the tile cut at the sides of the tiles of the surface, into `piece`. compositor_part_draw draws inside
// one tile of the surface. The result is the count of the pieces, 9 at most
static embed_u32 lamp_pieces(const LampTile *tile, CompositorRect *piece)
{
    const embed_i32 work_right = tile->work.x + tile->work.width;
    const embed_i32 work_bottom = tile->work.y + tile->work.height;
    embed_u32 count = 0u;
    embed_i32 top = tile->work.y;
    while (top < work_bottom)
    {
        // a place in the work is not negative, and the next side of a tile lies far inside an int
        const embed_i32 next_top =
            (embed_i32)((((embed_u32)top >> COMPOSITOR_TILE_SHIFT) + 1u) << COMPOSITOR_TILE_SHIFT);
        const embed_i32 bottom = (next_top < work_bottom) ? next_top : work_bottom;
        embed_i32 left = tile->work.x;
        while (left < work_right)
        {
            const embed_i32 next_left =
                (embed_i32)((((embed_u32)left >> COMPOSITOR_TILE_SHIFT) + 1u) << COMPOSITOR_TILE_SHIFT);
            const embed_i32 right = (next_left < work_right) ? next_left : work_right;
            piece[count] = (CompositorRect){left, top, right - left, bottom - top};
            count += 1u;
            left = right;
        }
        top = bottom;
    }
    return count;
}

// The command `command` of the layer `read` drawn alone into the clear pixels of the work, over the piece `piece`. The
// result is 1 with the part that it drew in `part`, or 0 where it draws nothing there
static int lamp_piece_draw(const LampTile *tile, const CompositorLayer *read, const CompositorCommand *command,
                           const CompositorRect *piece, CompositorRect *part)
{
    return compositor_part_draw(
        &(CompositorPartCfg){.compositor = tile->compositor,
                             .surface_read = tile->surface,
                             .layer_read = read,
                             .command = command,
                             .target = tile->lane->lamp_pixels + lamp_work_place(tile, piece->x, piece->y),
                             .stride = (embed_u32)tile->work.width,
                             .rect = *piece,
                             .lamps = 1,
                             .part_out = part});
}

// The cover of the caster `command` over the part `part` of the work put into the planes, as its role gives. The
// pixels of the part are clear after
static void lamp_planes_part(const LampTile *tile, const CompositorCommand *command, const CompositorRect *part)
{
    embed_u32 *const pixels = tile->lane->lamp_pixels;
    float *const planes = tile->lane->lamp_planes;
    for (embed_i32 row = part->y; row < (part->y + part->height); row += 1)
    {
        for (embed_i32 column = part->x; column < (part->x + part->width); column += 1)
        {
            const embed_u32 place = lamp_work_place(tile, column, row);
            const embed_u32 alpha = pixels[place] >> 24u;
            pixels[place] = 0u;
            float *const plane = planes + ((embed_u64)place * 3u);
            const float cover = (float)alpha * LAMP_BYTE;
            if (command->shadow == COMPOSITOR_SHADOW_SELF)
            {
                plane[0] = (cover > plane[0]) ? cover : plane[0];
                continue;
            }
            plane[1] = ((alpha != 0u) && (alpha >= command->cutoff)) ? 1.0f : plane[1];
            plane[2] = lamp_saturate(plane[2] + cover);
        }
    }
}

// The planes of the work for the lit layer of `tile`, as the caster passes of Unity's Shadow2D shader make them. Each
// command of a role on any layer whose caster layers hold the lit layer draws alone into the clear work pixels. A self
// command puts its cover in the self plane by the greatest. An unshadowed command sets the stencil where its alpha is
// its cutoff or more, and adds its cover to the unshadow plane. Then each shape that fills goes into the planes whole,
// as its role gives. The work pixels are clear after each command
static void lamp_planes_make(const LampTile *tile)
{
    const CompositorSurface *const surface = tile->surface;
    __builtin_memset(tile->lane->lamp_planes, 0,
                     (embed_u64)tile->work.width * (embed_u64)tile->work.height * 3ULL * EMBED_SIZEOF(float));
    CompositorRect piece[9];
    const embed_u32 pieces = lamp_pieces(tile, piece);
    for (embed_u32 layer = 0u; layer < COMPOSITOR_LAYERS; layer += 1u)
    {
        const CompositorLayer *const read = &surface->layer[layer];
        for (embed_u32 at = 0u; at < read->shown_count; at += 1u)
        {
            const CompositorCommand *const command = &read->shown[at];
            const embed_u32 targets = (command->caster_layers != 0u) ? command->caster_layers : (1u << layer);
            if ((command->shadow == COMPOSITOR_SHADOW_TAKES) || (command->type == COMPOSITOR_GLYPH_RUN) ||
                (((targets >> tile->layer_index) & 1u) == 0u))
            {
                continue;
            }
            for (embed_u32 at_piece = 0u; at_piece < pieces; at_piece += 1u)
            {
                CompositorRect part = {0, 0, 0, 0};
                if (lamp_piece_draw(tile, read, command, &piece[at_piece], &part))
                {
                    lamp_planes_part(tile, command, &part);
                }
            }
        }
    }
    for (embed_u32 at = 0u; at < surface->edges; at += 1u)
    {
        const CompositorEdge *const edge = &surface->edge[at];
        if (edge->fills && (edge->count != 0u) && (edge->first == at) &&
            (((edge->layers >> tile->layer_index) & 1u) != 0u))
        {
            lamp_shape_fill(tile, edge);
        }
    }
}

// 1 where the place `x`, `y` lies inside the polygon of the freeform lamp, by the rule of an odd count of crossings
static int lamp_inside(const CompositorPoint *point, embed_u32 count, float x, float y)
{
    int inside = 0;
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        const embed_u32 before = (at == 0u) ? (count - 1u) : (at - 1u);
        if (((point[at].y > y) != (point[before].y > y)) &&
            (x <
             (((point[before].x - point[at].x) * (y - point[at].y)) / (point[before].y - point[at].y)) + point[at].x))
        {
            inside = !inside;
        }
    }
    return inside;
}

// 1 where the place `x`, `y` lies inside one of the triangles of the mesh lamp, three points for each. A place inside
// has the same side of each edge of its triangle, by the sign of the cross product. A place on an edge is inside
static int lamp_inside_mesh(const CompositorPoint *point, embed_u32 count, float x, float y)
{
    for (embed_u32 at = 0u; (at + 2u) < count; at += 3u)
    {
        const CompositorPoint *const corner = point + at;
        const float first =
            ((corner[1].x - corner[0].x) * (y - corner[0].y)) - ((corner[1].y - corner[0].y) * (x - corner[0].x));
        const float second =
            ((corner[2].x - corner[1].x) * (y - corner[1].y)) - ((corner[2].y - corner[1].y) * (x - corner[1].x));
        const float third =
            ((corner[0].x - corner[2].x) * (y - corner[2].y)) - ((corner[0].y - corner[2].y) * (x - corner[2].x));
        const int below = (first < 0.0f) || (second < 0.0f) || (third < 0.0f);
        const int above = (first > 0.0f) || (second > 0.0f) || (third > 0.0f);
        if (!(below && above))
        {
            return 1;
        }
    }
    return 0;
}

// the least distance from the place `x`, `y` to a side of the polygon of the freeform lamp
static float lamp_reach_freeform(const CompositorPoint *point, embed_u32 count, float x, float y)
{
    float least = -1.0f;
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        const embed_u32 before = (at == 0u) ? (count - 1u) : (at - 1u);
        const float side_x = point[at].x - point[before].x;
        const float side_y = point[at].y - point[before].y;
        const float length = (side_x * side_x) + (side_y * side_y);
        const float along =
            (length > LAMP_NEAR)
                ? lamp_saturate((((x - point[before].x) * side_x) + ((y - point[before].y) * side_y)) / length)
                : 0.0f;
        const float near_x = point[before].x + (side_x * along) - x;
        const float near_y = point[before].y + (side_y * along) - y;
        const float distance = (near_x * near_x) + (near_y * near_y);
        least = ((least < 0.0f) || (distance < least)) ? distance : least;
    }
    return arith_root_f32(least);
}

// The nearest texel of the cookie of `lamp` at the shares `across` and `down` of its rectangle, each in [0, 1). The
// share of the result is the alpha of the texel, and its channels are the color of the texel
static LampLight lamp_cookie_texel(const LampTile *tile, const CompositorLamp *lamp, float across, float down)
{
    LampLight light = {0.0f, 1.0f, 1.0f, 1.0f};
    const CompositorImage *const image = &tile->compositor->image[lamp->image];
    // the shares lie in [0, 1). Thus each texel lies inside the rectangle of the cookie
    const embed_u32 column = (embed_u32)(across * (float)lamp->width);
    const embed_u32 row = (embed_u32)(down * (float)lamp->height);
    const embed_u32 texel = image->pixels[((embed_u64)(lamp->source_y + row) * image->width) + lamp->source_x + column];
    const float alpha = (float)(texel >> 24u);
    if (alpha <= 0.0f)
    {
        return light;
    }
    // a texel holds its color times its alpha. A divide by the alpha gives its color
    light.share = alpha * LAMP_BYTE;
    light.red = (float)((texel >> 16u) & 0xffu) / alpha;
    light.green = (float)((texel >> 8u) & 0xffu) / alpha;
    light.blue = (float)(texel & 0xffu) / alpha;
    return light;
}

// The light of the lamp of `terms` at the place `x`, `y`, as the lights of Unity give it (Light2D.shader,
// LightingUtility.hlsl). A spot takes the multiplier of its inner radius and its cone, then the falloff curve. A
// freeform lamp is whole inside its polygon and fades over its band, then the falloff curve. A mesh lamp is whole
// inside its triangles. A sprite lamp takes the nearest texel of its cookie, and it lights nothing past its box. A
// spot, a freeform lamp or a mesh lamp with a cookie multiplies by the texel of its turned box
static LampLight lamp_light(const LampTile *tile, const LampTerms *terms, float x, float y)
{
    const CompositorLamp *const lamp = terms->lamp;
    LampLight light = {0.0f, 1.0f, 1.0f, 1.0f};
    if (lamp->kind == COMPOSITOR_LAMP_GLOBAL)
    {
        light.share = 1.0f;
    }
    else if (lamp->kind == COMPOSITOR_LAMP_SPOT)
    {
        if (lamp->outer_radius <= 0.0f)
        {
            return light;
        }
        const float way_x = x - lamp->x;
        const float way_y = y - lamp->y;
        const float distance = arith_root_f32((way_x * way_x) + (way_y * way_y));
        const float radial = lamp_saturate(terms->inner_share * (1.0f - (distance / lamp->outer_radius)));
        if (radial <= 0.0f)
        {
            return light;
        }
        float cone = 1.0f;
        if (!terms->full && (distance > LAMP_NEAR))
        {
            const float cosine =
                arith_clamp_f32(((way_x * terms->facing_x) + (way_y * terms->facing_y)) / distance, -1.0f, 1.0f);
            const float turn = arith_acos_f32(cosine) / LAMP_HALF_TURN;
            const float span = terms->outer_turn - terms->inner_turn;
            cone = (span > 0.0f) ? lamp_saturate((terms->outer_turn - turn) / span)
                                 : ((turn <= terms->outer_turn) ? 1.0f : 0.0f);
        }
        light.share = lamp_curve(radial * cone, terms->power);
    }
    else if (lamp->kind == COMPOSITOR_LAMP_FREEFORM)
    {
        const CompositorPoint *const point = tile->surface->point + lamp->first_point;
        if (lamp_inside(point, lamp->point_count, x, y))
        {
            light.share = 1.0f;
        }
        else if (lamp->falloff > 0.0f)
        {
            const float band = 1.0f - (lamp_reach_freeform(point, lamp->point_count, x, y) / lamp->falloff);
            light.share = lamp_curve(band, terms->power);
        }
    }
    else if (lamp->kind == COMPOSITOR_LAMP_MESH)
    {
        const CompositorPoint *const point = tile->surface->point + lamp->first_point;
        light.share = lamp_inside_mesh(point, lamp->point_count, x, y) ? 1.0f : 0.0f;
    }
    else
    {
        // a turned box goes about its middle. Its up is the way that the lamp faces
        const int turned = lamp->cookie == 1u;
        const float from_x = x - (lamp->left + (0.5f * lamp->wide));
        const float from_y = y - (lamp->top + (0.5f * lamp->high));
        const float right = (from_x * -terms->cookie_y) + (from_y * terms->cookie_x);
        const float ahead = (from_x * terms->cookie_x) + (from_y * terms->cookie_y);
        const float across = turned ? (0.5f + (right / lamp->wide)) : ((x - lamp->left) / lamp->wide);
        const float down = turned ? (0.5f - (ahead / lamp->high)) : ((y - lamp->top) / lamp->high);
        if ((across < 0.0f) || (across >= 1.0f) || (down < 0.0f) || (down >= 1.0f))
        {
            return light;
        }
        return lamp_cookie_texel(tile, lamp, across, down);
    }
    if ((lamp->cookie == 1u) && (light.share > 0.0f))
    {
        // the box turns about its middle. Its up is the way that the lamp faces, and its right is a quarter turn on
        const float from_x = x - (lamp->left + (0.5f * lamp->wide));
        const float from_y = y - (lamp->top + (0.5f * lamp->high));
        const float right = (from_x * -terms->cookie_y) + (from_y * terms->cookie_x);
        const float ahead = (from_x * terms->cookie_x) + (from_y * terms->cookie_y);
        const float across = arith_clamp_f32(0.5f + (right / lamp->wide), 0.0f, LAMP_UNDER_ONE);
        const float down = arith_clamp_f32(0.5f - (ahead / lamp->high), 0.0f, LAMP_UNDER_ONE);
        const LampLight cookie = lamp_cookie_texel(tile, lamp, across, down);
        light.share *= cookie.share;
        light.red = cookie.red;
        light.green = cookie.green;
        light.blue = cookie.blue;
    }
    return light;
}

// The unit way to the lamp at each corner of its whole box, for the fast normals of Unity. Its vertex shader takes the
// way at each vertex of the mesh of the light. Then each pixel blends the ways of the vertices without a new unit
// length
static void lamp_corners_make(const CompositorSurface *surface, const CompositorLamp *lamp, LampTerms *terms)
{
    const LampExtent extent = lamp_extent(surface, lamp, surface->point);
    const float wide = extent.right - extent.left;
    const float high = extent.bottom - extent.top;
    terms->corner_x = extent.left;
    terms->corner_y = extent.top;
    terms->corner_across = (wide > LAMP_NEAR) ? (1.0f / wide) : 0.0f;
    terms->corner_down = (high > LAMP_NEAR) ? (1.0f / high) : 0.0f;
    for (embed_u32 at = 0u; at < 4u; at += 1u)
    {
        // bit 0 of a corner is its right side, and bit 1 is its bottom side
        const float x = ((at & 1u) != 0u) ? extent.right : extent.left;
        const float y = ((at & 2u) != 0u) ? extent.bottom : extent.top;
        const float way_x = lamp->x - x;
        const float way_y = lamp->y - y;
        const float way_z = lamp->normal_distance;
        const float length = arith_root_f32((way_x * way_x) + (way_y * way_y) + (way_z * way_z));
        const float unit = (length < LAMP_NEAR) ? 0.0f : (1.0f / length);
        terms->corner[at][0] = way_x * unit;
        terms->corner[at][1] = way_y * unit;
        terms->corner[at][2] = way_z * unit;
    }
}

// The terms of the edge `edge` for the lamp `lamp` at a point, into `wedge`. The answer is 1, or 0 where an end of the
// edge is at the lamp. Such an edge casts nothing
static int lamp_wedge_make(const CompositorLamp *lamp, const CompositorEdge *edge, CompositorWedge *wedge)
{
    const float first_x = edge->x0 - lamp->x;
    const float first_y = edge->y0 - lamp->y;
    const float second_x = edge->x1 - lamp->x;
    const float second_y = edge->y1 - lamp->y;
    const float first_length = arith_root_f32((first_x * first_x) + (first_y * first_y));
    const float second_length = arith_root_f32((second_x * second_x) + (second_y * second_y));
    if ((first_length < LAMP_NEAR) || (second_length < LAMP_NEAR))
    {
        return 0;
    }
    *wedge = (CompositorWedge){
        .first_x = first_x / first_length,
        .first_y = first_y / first_length,
        .second_x = second_x / second_length,
        .second_y = second_y / second_length,
        .light_side = lamp_cross(edge->x1 - edge->x0, edge->y1 - edge->y0, lamp->x - edge->x0, lamp->y - edge->y0),
        .orient = (lamp_cross(first_x, first_y, second_x, second_y) >= 0.0f) ? 1.0f : -1.0f};
    return 1;
}

// The terms of the lamp `lamp` over the area `area` of the work, and the edges that reach the box that it lights
// there. The light takes the work, and a volume the tile. The result is 0 where the lamp does not reach the area
static int lamp_terms_make(const LampTile *tile, const CompositorLamp *lamp, const CompositorRect *box,
                           const CompositorRect *area, LampTerms *terms, int shadows)
{
    const embed_i32 left = (box->x > area->x) ? box->x : area->x;
    const embed_i32 top = (box->y > area->y) ? box->y : area->y;
    const embed_i32 right =
        ((box->x + box->width) < (area->x + area->width)) ? (box->x + box->width - 1) : (area->x + area->width - 1);
    const embed_i32 bottom =
        ((box->y + box->height) < (area->y + area->height)) ? (box->y + box->height - 1) : (area->y + area->height - 1);
    if ((box->width <= 0) || (box->height <= 0) || (right < left) || (bottom < top))
    {
        return 0;
    }
    const float strength = lamp->intensity * (float)(lamp->color >> 24u) * LAMP_BYTE;
    *terms = (LampTerms){.lamp = lamp,
                         .red = (float)((lamp->color >> 16u) & 0xffu) * LAMP_BYTE * strength,
                         .green = (float)((lamp->color >> 8u) & 0xffu) * LAMP_BYTE * strength,
                         .blue = (float)(lamp->color & 0xffu) * LAMP_BYTE * strength,
                         .left = left,
                         .top = top,
                         .right = right,
                         .bottom = bottom,
                         .power = lamp_power(lamp->falloff_strength),
                         .shadow_power = lamp_power(lamp->shadow_falloff),
                         .soft = arith_sin_f32(lamp_saturate(lamp->shadow_softness) * LAMP_SOFT_ANGLE),
                         .full = 1};
    if (lamp->kind == COMPOSITOR_LAMP_SPOT)
    {
        // Unity's inner radius multiplier is 1 / (1 - inner / outer). An inner radius at the outer one lights the
        // whole disc at full strength
        const float inner = (lamp->outer_radius > 0.0f) ? (lamp->inner_radius / lamp->outer_radius) : 0.0f;
        terms->inner_share = (inner < 1.0f) ? (1.0f / (1.0f - lamp_saturate(inner))) : 1.0e30f;
        const float facing = arith_root_f32((lamp->facing_x * lamp->facing_x) + (lamp->facing_y * lamp->facing_y));
        terms->full = (lamp->inner_angle >= 360.0f) || (facing < LAMP_NEAR);
        terms->facing_x = (facing < LAMP_NEAR) ? 0.0f : (lamp->facing_x / facing);
        terms->facing_y = (facing < LAMP_NEAR) ? 0.0f : (lamp->facing_y / facing);
        terms->outer_turn = lamp_saturate(lamp->outer_angle / 360.0f);
        terms->inner_turn = lamp_saturate(lamp->inner_angle / 360.0f);
        const float half_cone = (terms->outer_turn * LAMP_HALF_TURN) + LAMP_CONE_MORE;
        if (!terms->full && (half_cone < LAMP_HALF_TURN))
        {
            const float sine = arith_sin_f32(half_cone);
            const float cosine = arith_cos_f32(half_cone);
            const LampWay first = lamp_way_turned(terms->facing_x, terms->facing_y, sine, cosine, -1.0f);
            const LampWay second = lamp_way_turned(terms->facing_x, terms->facing_y, sine, cosine, 1.0f);
            terms->cone = ((half_cone * 2.0f) < LAMP_HALF_TURN) ? LAMP_CONE_NARROW : LAMP_CONE_WIDE;
            terms->cone_x[0] = first.x;
            terms->cone_y[0] = first.y;
            terms->cone_x[1] = second.x;
            terms->cone_y[1] = second.y;
        }
        if (!lamp_spot_lights(terms))
        {
            return 0;
        }
    }
    for (embed_u32 channel = 0u; channel < 3u; channel += 1u)
    {
        // the channels lie at the bits 16, 8 and 0
        const embed_u32 shift = 16u - (8u * channel);
        terms->shadow_kept[channel] = (float)((lamp->shadow_color >> shift) & 0xffu) * LAMP_BYTE;
        terms->volume[channel] = (float)((lamp->volume_color >> shift) & 0xffu) * LAMP_BYTE * strength;
    }
    const float way = arith_root_f32((lamp->facing_x * lamp->facing_x) + (lamp->facing_y * lamp->facing_y));
    terms->cookie_x = (way < LAMP_NEAR) ? 0.0f : (lamp->facing_x / way);
    terms->cookie_y = (way < LAMP_NEAR) ? -1.0f : (lamp->facing_y / way);
    const float aim =
        arith_root_f32((lamp->shadow_way_x * lamp->shadow_way_x) + (lamp->shadow_way_y * lamp->shadow_way_y));
    terms->aimed = aim >= LAMP_NEAR;
    terms->aim_x = terms->aimed ? (lamp->shadow_way_x / aim) : 0.0f;
    terms->aim_y = terms->aimed ? (lamp->shadow_way_y / aim) : 0.0f;
    if (lamp->normals == COMPOSITOR_NORMALS_FAST)
    {
        lamp_corners_make(tile->surface, lamp, terms);
    }
    terms->edges = 0u;
    terms->soft_cosine = 1.0f;
    terms->near = 0u;
    terms->whole = 0.0f;
    terms->whole_other = 0.0f;
    if (!shadows || (lamp->kind == COMPOSITOR_LAMP_GLOBAL))
    {
        return 1;
    }
    const float soft_cosine = arith_cos_f32(lamp_saturate(lamp->shadow_softness) * LAMP_SOFT_ANGLE);
    terms->soft_cosine = soft_cosine;
    embed_u32 *const reaching = tile->lane->edge_reaching;
    for (embed_u32 at = 0u; at < tile->surface->edges; at += 1u)
    {
        const CompositorEdge *const edge = &tile->surface->edge[at];
        if (edge->cast && (((edge->layers >> tile->layer_index) & 1u) != 0u) &&
            lamp_edge_reaches(terms, edge, lamp->x, lamp->y, soft_cosine) &&
            (terms->aimed || lamp_wedge_make(lamp, edge, &tile->lane->edge_wedge[terms->edges])))
        {
            reaching[terms->edges] = at;
            terms->edges += 1u;
        }
    }
    return 1;
}

// The edges `from` to `end` of `edge` that change, and the lamp `lamp` of the surface `surface` whose light they block.
// `edge` holds each edge of the shapes that they name
typedef struct
{
    Compositor *compositor;
    embed_u32 surface;
    embed_u32 lamp;
    const CompositorEdge *edge;
    embed_u32 from;
    embed_u32 end;
} LampChange;

// 1 where a shadow of an edge of `change` reaches the box of `terms`
static int lamp_change_reaches(const LampChange *change, const LampTerms *terms, float soft_cosine)
{
    const CompositorLamp *const lamp = terms->lamp;
    int reaches = 0;
    for (embed_u32 at = change->from; (at < change->end) && !reaches; at += 1u)
    {
        const CompositorEdge *const edge = &change->edge[at];
        reaches = edge->cast && ((edge->layers & lamp->layers) != 0u) &&
                  lamp_edge_reaches(terms, edge, lamp->x, lamp->y, soft_cosine);
    }
    return reaches;
}

// The tiles in the box of the lamp marked where a shadow of an edge of `change` reaches them. A shape that fills the
// planes marks its box too, once for each shape that `change` holds an edge of
static void lamp_change_mark(const LampChange *change)
{
    const CompositorSurface *const surface = &change->compositor->surface[change->surface];
    const CompositorLamp *const lamp = &surface->lamp[change->lamp];
    const CompositorRect *const box = &surface->lamp_box[change->lamp];
    if ((change->from >= change->end) || (box->width <= 0) || (box->height <= 0))
    {
        return;
    }
    const LampTile tile = {.compositor = change->compositor, .lane = &change->compositor->lane[0], .surface = surface};
    const float soft_cosine = arith_cos_f32(lamp_saturate(lamp->shadow_softness) * LAMP_SOFT_ANGLE);
    // a tile is far inside an int
    const embed_i32 side = (embed_i32)COMPOSITOR_TILE;
    for (embed_i32 y = (box->y / side) * side; y < (box->y + box->height); y += side)
    {
        for (embed_i32 x = (box->x / side) * side; x < (box->x + box->width); x += side)
        {
            const CompositorRect area = {x, y, side, side};
            LampTerms terms;
            if (lamp_terms_make(&tile, lamp, box, &area, &terms, 0) && lamp_change_reaches(change, &terms, soft_cosine))
            {
                lamp_damage(change->compositor, change->surface,
                            (CompositorRect){terms.left, terms.top, terms.right - terms.left + 1,
                                             terms.bottom - terms.top + 1});
            }
        }
    }
    for (embed_u32 at = change->from; at < change->end; at += 1u)
    {
        const CompositorEdge *const edge = &change->edge[at];
        if ((edge->count == 0u) || !change->edge[edge->first].fills || ((at != change->from) && (at != edge->first)))
        {
            continue;
        }
        // the box of the shape inside the box of the lamp. Its sides are then far inside an int
        const LampExtent shape = lamp_shape_extent(&change->edge[edge->first], edge->count);
        const float left = (shape.left < (float)box->x) ? (float)box->x : shape.left;
        const float top = (shape.top < (float)box->y) ? (float)box->y : shape.top;
        const float right = (shape.right > (float)(box->x + box->width)) ? (float)(box->x + box->width) : shape.right;
        const float bottom =
            (shape.bottom > (float)(box->y + box->height)) ? (float)(box->y + box->height) : shape.bottom;
        if ((right > left) && (bottom > top))
        {
            const embed_i32 from_x = (embed_i32)arith_floor_whole_f32(left);
            const embed_i32 from_y = (embed_i32)arith_floor_whole_f32(top);
            const embed_i32 to_x = (embed_i32)arith_ceil_whole_f32(right);
            const embed_i32 to_y = (embed_i32)arith_ceil_whole_f32(bottom);
            lamp_damage(change->compositor, change->surface,
                        (CompositorRect){from_x, from_y, to_x - from_x, to_y - from_y});
        }
    }
}

int compositor_casters(const CompositorCastersCfg *args)
{
    Compositor *const compositor = args->compositor;
    if ((args->surface >= COMPOSITOR_SURFACES) || !compositor->surface[args->surface].open ||
        (args->count > compositor->edges_room) || ((args->count != 0u) && (args->edges == EMBED_NULL)))
    {
        return 0;
    }
    int whole = 1;
    for (embed_u32 at = 0u; (at < args->count) && whole; at += 1u)
    {
        whole = lamp_edge_whole(&args->edges[at], at, args->count);
    }
    if (!whole)
    {
        return 0;
    }
    // The edges that stay at the head and at the tail of the list. A shape in the tail starts at another edge where the
    // count changed
    CompositorSurface *const surface = &compositor->surface[args->surface];
    const embed_u32 least = (args->count < surface->edges) ? args->count : surface->edges;
    embed_u32 head = 0u;
    while ((head < least) && lamp_edge_same(&surface->edge[head], &args->edges[head], 0u))
    {
        head += 1u;
    }
    embed_u32 tail = 0u;
    while ((tail < (least - head)) &&
           lamp_edge_same(&surface->edge[surface->edges - tail - 1u], &args->edges[args->count - tail - 1u],
                          args->count - surface->edges))
    {
        tail += 1u;
    }
    if ((head == args->count) && (head == surface->edges))
    {
        return 1;
    }
    // each lamp whose light a caster blocks lights the tiles again that the old and the new shadows reach
    for (embed_u32 at = 0u; at < surface->lamps; at += 1u)
    {
        if (lamp_shadowed(&surface->lamp[at]))
        {
            EMBED_CALL(lamp_change_mark, LampChange, .compositor = compositor, .surface = args->surface, .lamp = at,
                       .edge = surface->edge, .from = head, .end = surface->edges - tail);
            EMBED_CALL(lamp_change_mark, LampChange, .compositor = compositor, .surface = args->surface, .lamp = at,
                       .edge = args->edges, .from = head, .end = args->count - tail);
        }
    }
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        surface->edge[at] = args->edges[at];
    }
    surface->edges = args->count;
    return 1;
}

// The texel of the image `image` under the pixel `column`, `row` of the region `command`, after its flips, or of the
// sprite `command`, through its matrix. The image has the layout of the image of the command. Thus the texel is at the
// same place in each
static embed_u32 lamp_texel(const CompositorCommand *command, const CompositorImage *image, embed_i32 column,
                            embed_i32 row)
{
    if (command->type == COMPOSITOR_SPRITE)
    {
        return compositor_sprite_texel(command, image, column, row);
    }
    // the pixel lies in the region. Thus neither step is negative. The sides are whole pixel counts
    const embed_u32 across = (embed_u32)(column - COMPOSITOR_PIXEL(command->x));
    const embed_u32 down = (embed_u32)(row - COMPOSITOR_PIXEL(command->y));
    const embed_u32 width = (embed_u32)COMPOSITOR_PIXEL(command->width);
    const embed_u32 height = (embed_u32)COMPOSITOR_PIXEL(command->height);
    const embed_u32 source_x = ((command->flip & COMPOSITOR_FLIP_ACROSS) != 0u) ? (width - 1u - across) : across;
    const embed_u32 source_y = ((command->flip & COMPOSITOR_FLIP_DOWN) != 0u) ? (height - 1u - down) : down;
    // the diagonal comes before the other flips, and thus its inverse comes last
    const int diagonal = (command->flip & COMPOSITOR_FLIP_DIAGONAL) != 0u;
    const embed_u32 texel_x = diagonal ? source_y : source_x;
    const embed_u32 texel_y = diagonal ? source_x : source_y;
    return image->pixels[((embed_u64)(command->source_y + texel_y) * image->width) + command->source_x + texel_x];
}

// The image of a region or a sprite that `handle` names, its handle plus 1, or EMBED_NULL for none or for an image no
// longer there
static const CompositorImage *lamp_image(const Compositor *compositor, const CompositorCommand *command,
                                         embed_u32 handle)
{
    const int mapped = (command->type == COMPOSITOR_REGION) || (command->type == COMPOSITOR_SPRITE);
    if (!mapped || (handle == 0u) || (handle > COMPOSITOR_IMAGES) ||
        (compositor->image[handle - 1u].pixels == EMBED_NULL))
    {
        return EMBED_NULL;
    }
    return &compositor->image[handle - 1u];
}

// The ways on the surface of a normal across and up its image, into `way`, from the flips or the matrix of the command.
// The way across is in 0 and 1, and the way up in 2 and 3, each with a length of 1
static void lamp_normal_ways(const CompositorCommand *command, float way[4])
{
    // Green is the way up the image, and down the surface is the other way. The diagonal takes the way across the image
    // down the surface, and the way up the image to the left
    const int diagonal = (command->flip & COMPOSITOR_FLIP_DIAGONAL) != 0u;
    const float over_x = ((command->flip & COMPOSITOR_FLIP_ACROSS) != 0u) ? -1.0f : 1.0f;
    const float over_y = ((command->flip & COMPOSITOR_FLIP_DOWN) != 0u) ? -1.0f : 1.0f;
    way[0] = diagonal ? 0.0f : over_x;
    way[1] = diagonal ? over_y : 0.0f;
    way[2] = diagonal ? -over_x : 0.0f;
    way[3] = diagonal ? 0.0f : -over_y;
    if (command->type == COMPOSITOR_SPRITE)
    {
        // The columns of a matrix are those of its inverse turned a quarter, times its area. A record has an area. Thus
        // neither length is 0
        const float *const back = command->inverse;
        const float turn = (((back[0] * back[3]) - (back[1] * back[2])) < 0.0f) ? -1.0f : 1.0f;
        const float across = arith_root_f32((back[3] * back[3]) + (back[2] * back[2]));
        const float down = arith_root_f32((back[1] * back[1]) + (back[0] * back[0]));
        way[0] = (turn * back[3]) / across;
        way[1] = (-turn * back[2]) / across;
        way[2] = (turn * back[1]) / down;
        way[3] = (-turn * back[0]) / down;
    }
}

// The normals of the command `command` over the part `part` of the work. Its cover blends its normal over the normal
// under it. A region or a sprite with a normal map gives the normal of its texel, and each other command the flat
// normal. The pixels of the part are clear after
static void lamp_normals_part(const LampTile *tile, const CompositorCommand *command, const CompositorRect *part)
{
    const Compositor *const compositor = tile->compositor;
    float *const normal = tile->lane->lamp_normals;
    embed_u32 *const pixels = tile->lane->lamp_pixels;
    const CompositorImage *const map = lamp_image(compositor, command, command->normals);
    float way[4];
    lamp_normal_ways(command, way);
    for (embed_i32 row = part->y; row < (part->y + part->height); row += 1)
    {
        for (embed_i32 column = part->x; column < (part->x + part->width); column += 1)
        {
            const embed_u32 place = lamp_work_place(tile, column, row);
            const float cover = (float)(pixels[place] >> 24u) * LAMP_BYTE;
            pixels[place] = 0u;
            if (cover <= 0.0f)
            {
                continue;
            }
            float way_x = 0.0f;
            float way_y = 0.0f;
            float way_z = 1.0f;
            if (map != EMBED_NULL)
            {
                const embed_u32 texel = lamp_texel(command, map, column, row);
                const float red = ((float)((texel >> 16u) & 0xffu) - 128.0f) * LAMP_UNIT;
                const float green = ((float)((texel >> 8u) & 0xffu) - 128.0f) * LAMP_UNIT;
                way_x = (red * way[0]) + (green * way[2]);
                way_y = (red * way[1]) + (green * way[3]);
                way_z = ((float)(texel & 0xffu) - 128.0f) * LAMP_UNIT;
            }
            float *const at_normal = normal + ((embed_u64)place * 4u);
            const float keep = 1.0f - cover;
            at_normal[0] = (way_x * cover) + (at_normal[0] * keep);
            at_normal[1] = (way_y * cover) + (at_normal[1] * keep);
            at_normal[2] = (way_z * cover) + (at_normal[2] * keep);
            at_normal[3] = cover + (at_normal[3] * keep);
        }
    }
}

// The normal of each pixel of the work. Each command of the layer but a glyph run draws alone into the clear work
// pixels, a piece at a time. The work pixels are clear after each command
static void lamp_normals_make(const LampTile *tile)
{
    __builtin_memset(tile->lane->lamp_normals, 0,
                     (embed_u64)tile->work.width * (embed_u64)tile->work.height * 4ULL * EMBED_SIZEOF(float));
    CompositorRect piece[9];
    const embed_u32 pieces = lamp_pieces(tile, piece);
    for (embed_u32 at = 0u; at < tile->layer->shown_count; at += 1u)
    {
        const CompositorCommand *const command = &tile->layer->shown[at];
        if (command->type == COMPOSITOR_GLYPH_RUN)
        {
            continue;
        }
        for (embed_u32 at_piece = 0u; at_piece < pieces; at_piece += 1u)
        {
            CompositorRect part = {0, 0, 0, 0};
            if (lamp_piece_draw(tile, tile->layer, command, &piece[at_piece], &part))
            {
                lamp_normals_part(tile, command, &part);
            }
        }
    }
}

// The share of the light of a lamp that the normal at `place` takes, as Unity gives it. The share is the dot of the
// normal and the unit way to the light, which its normal distance raises. Accurate normals take the way at the pixel.
// Fast normals blend the ways at the corners of the box of the lamp. A pixel with no normal takes the whole light
static float lamp_facing(const LampTile *tile, const LampTerms *terms, embed_u32 place, float x, float y)
{
    const CompositorLamp *const lamp = terms->lamp;
    const float *const normal = tile->lane->lamp_normals + ((embed_u64)place * 4u);
    const float normal_length =
        arith_root_f32((normal[0] * normal[0]) + (normal[1] * normal[1]) + (normal[2] * normal[2]));
    if ((normal[3] <= 0.0f) || (normal_length < LAMP_NEAR))
    {
        return 1.0f;
    }
    if (lamp->normals == COMPOSITOR_NORMALS_FAST)
    {
        const float across = lamp_saturate((x - terms->corner_x) * terms->corner_across);
        const float down = lamp_saturate((y - terms->corner_y) * terms->corner_down);
        float dot = 0.0f;
        for (embed_u32 axis = 0u; axis < 3u; axis += 1u)
        {
            const float top = terms->corner[0][axis] + ((terms->corner[1][axis] - terms->corner[0][axis]) * across);
            const float bottom = terms->corner[2][axis] + ((terms->corner[3][axis] - terms->corner[2][axis]) * across);
            dot += (top + ((bottom - top) * down)) * normal[axis];
        }
        return lamp_saturate(dot / normal_length);
    }
    const float way_x = lamp->x - x;
    const float way_y = lamp->y - y;
    const float way_z = lamp->normal_distance;
    const float way_length = arith_root_f32((way_x * way_x) + (way_y * way_y) + (way_z * way_z));
    if (way_length < LAMP_NEAR)
    {
        return 1.0f;
    }
    return lamp_saturate(((way_x * normal[0]) + (way_y * normal[1]) + (way_z * normal[2])) /
                         (way_length * normal_length));
}

// 1 where the hard shadow of the edge `at` of the tile covers the whole box of `terms` at full strength.
//
// The hard shadow is the common part of three half planes. Thus it holds the box where it holds the four corners. The
// box of the test is half a pixel wider on each side, which keeps the test safe. A shadow with a length can fade in the
// box, and it covers none
static int lamp_edge_covers(const LampTile *tile, const LampTerms *terms, embed_u32 at)
{
    const CompositorEdge *const edge = &tile->surface->edge[tile->lane->edge_reaching[at]];
    const float edge_x = edge->x1 - edge->x0;
    const float edge_y = edge->y1 - edge->y0;
    const float aim_side = lamp_cross(edge_x, edge_y, terms->aim_x, terms->aim_y);
    if ((terms->lamp->shadow_length > 0.0f) || (terms->aimed && (aim_side == 0.0f)))
    {
        return 0;
    }
    const CompositorWedge aimed = {.first_x = terms->aim_x,
                                   .first_y = terms->aim_y,
                                   .second_x = terms->aim_x,
                                   .second_y = terms->aim_y,
                                   .light_side = -aim_side,
                                   .orient = (aim_side < 0.0f) ? 1.0f : -1.0f};
    const CompositorWedge wedge = terms->aimed ? aimed : tile->lane->edge_wedge[at];
    const float corner_x[2] = {(float)terms->left - 0.5f, (float)terms->right + 1.5f};
    const float corner_y[2] = {(float)terms->top - 0.5f, (float)terms->bottom + 1.5f};
    int covers = 1;
    for (embed_u32 corner = 0u; (corner < 4u) && covers; corner += 1u)
    {
        const float x = corner_x[corner & 1u];
        const float y = corner_y[corner >> 1u];
        covers = ((lamp_cross(edge_x, edge_y, x - edge->x0, y - edge->y0) * wedge.light_side) < 0.0f) &&
                 ((lamp_cross(wedge.first_x, wedge.first_y, x - edge->x0, y - edge->y0) * wedge.orient) > 0.0f) &&
                 ((lamp_cross(wedge.second_x, wedge.second_y, x - edge->x1, y - edge->y1) * wedge.orient) < 0.0f);
    }
    return covers;
}

// The terms of the block `left` to `right`, `top` to `bottom` of the tile, from the terms of the tile. The edges whose
// shadow can reach the block go into the list of the block. An edge whose shadow covers the block gives it a whole
// shadow, and it is not in the list. Where the whole shadow is that of an edge with no self shadows, the list is empty.
//
// The blocks are those of the first stage of Hierarchical Shadow Volumes, by Aila and Akenine-Moller. Only the blocks
// on the side of a shadow test an edge at each pixel
static LampTerms lamp_block_make(const LampTile *tile, const LampTerms *terms, embed_i32 left, embed_i32 right,
                                 embed_i32 top, embed_i32 bottom)
{
    LampTerms block = *terms;
    block.left = left;
    block.right = right;
    block.top = top;
    block.bottom = bottom;
    embed_u32 *const list = tile->lane->edge_block;
    for (embed_u32 at = 0u; (at < terms->edges) && (block.whole_other < 1.0f); at += 1u)
    {
        const CompositorEdge *const edge = &tile->surface->edge[tile->lane->edge_reaching[at]];
        if (!lamp_edge_reaches(&block, edge, terms->lamp->x, terms->lamp->y, terms->soft_cosine))
        {
            continue;
        }
        if (lamp_edge_covers(tile, &block, at))
        {
            block.whole = 1.0f;
            block.whole_other = edge->self ? block.whole_other : 1.0f;
            continue;
        }
        list[block.near] = at;
        block.near += 1u;
    }
    block.near = (block.whole_other < 1.0f) ? block.near : 0u;
    return block;
}

// the lesser of `value` and `most`
static embed_i32 lamp_least(embed_i32 value, embed_i32 most)
{
    return (value < most) ? value : most;
}

// What the lamp of `terms` gives at the place `x`, `y`, with the cast of its edges where its terms hold shadows. A
// place with no light takes no cast
static CompositorReach lamp_reached_at(const LampTile *tile, const LampTerms *terms, float x, float y)
{
    const LampLight light = lamp_light(tile, terms, x, y);
    CompositorReach reach = {light.share, light.red, light.green, light.blue, 0.0f, 0.0f};
    if (light.share > 0.0f)
    {
        lamp_cast(tile, terms, x, y, &reach);
    }
    return reach;
}

// The light of the lamp of `terms` at the place `x`, `y` added to the light of its style at `at_field`, three floats.
// `reach` is what the lamp gives there. `place` is the pixel of the work under the place, whose normal and planes the
// light reads
static void lamp_point_add(const LampTile *tile, const LampTerms *terms, const CompositorReach *reach, float x, float y,
                           embed_u32 place, float *at_field)
{
    const CompositorLamp *const lamp = terms->lamp;
    const CompositorReach light = *reach;
    if (light.share <= 0.0f)
    {
        return;
    }
    float scale = light.share;
    if ((lamp->normals != COMPOSITOR_NORMALS_OFF) && (lamp->kind != COMPOSITOR_LAMP_GLOBAL))
    {
        scale *= lamp_facing(tile, terms, place, x, y);
    }
    // the share of each channel that the shadow keeps. A full shadow keeps the shadow color of the channel
    float kept[3] = {1.0f, 1.0f, 1.0f};
    if ((lamp->shadow_strength > 0.0f) && (lamp->kind != COMPOSITOR_LAMP_GLOBAL))
    {
        const float blocked = lamp_saturate(lamp->shadow_strength) * lamp_shadow(tile, terms, reach, place);
        for (embed_u32 channel = 0u; channel < 3u; channel += 1u)
        {
            kept[channel] = 1.0f - (blocked * (1.0f - terms->shadow_kept[channel]));
        }
    }
    const float red = terms->red * light.red * scale * kept[0];
    const float green = terms->green * light.green * scale * kept[1];
    const float blue = terms->blue * light.blue * scale * kept[2];
    if (lamp->overlap == COMPOSITOR_OVERLAP_ADDITIVE)
    {
        at_field[0] += red;
        at_field[1] += green;
        at_field[2] += blue;
        return;
    }
    // Unity blends this light by its attenuation: Blend SrcAlpha OneMinusSrcAlpha
    const float keep = 1.0f - light.share;
    at_field[0] = red + (at_field[0] * keep);
    at_field[1] = green + (at_field[1] * keep);
    at_field[2] = blue + (at_field[2] * keep);
}

// The light of the lamp of `block` added to `field` at each pixel of the box `box`, a block of the tile. `shared` and
// `filled` are those of lamp_field_add
static void lamp_block_add(const LampTile *tile, const LampTerms *block, CompositorRect box, CompositorReach *shared,
                           int filled, float *field)
{
    for (embed_i32 row = box.y; row < (box.y + box.height); row += 1)
    {
        for (embed_i32 column = box.x; column < (box.x + box.width); column += 1)
        {
            // a pixel's place is its center
            const embed_u32 pixel = lamp_place(tile, column, row);
            const float x = (float)column + 0.5f;
            const float y = (float)row + 0.5f;
            const CompositorReach reach = filled ? shared[pixel] : lamp_reached_at(tile, block, x, y);
            if ((shared != EMBED_NULL) && !filled)
            {
                shared[pixel] = reach;
            }
            lamp_point_add(tile, block, &reach, x, y, lamp_work_place(tile, column, row),
                           field + ((embed_u64)pixel * 3u));
        }
    }
}

// The light of the lamp of `terms` added to `field`, three floats for each pixel of the tile. It goes to each pixel of
// the box that it lights in the tile. An additive global lamp gives each pixel its color.
//
// `shared` is what the lamp gives at each pixel of the tile, for each layer, or EMBED_NULL for a lamp that shares
// nothing. Where `filled` is 0, the call fills it
static void lamp_field_add(const LampTile *tile, const LampTerms *terms, CompositorReach *shared, int filled,
                           float *field)
{
    const int even =
        (terms->lamp->kind == COMPOSITOR_LAMP_GLOBAL) && (terms->lamp->overlap == COMPOSITOR_OVERLAP_ADDITIVE);
    for (embed_i32 row = terms->top; row <= terms->bottom; row += 1)
    {
        for (embed_i32 column = terms->left; even && (column <= terms->right); column += 1)
        {
            float *const at_field = field + ((embed_u64)lamp_place(tile, column, row) * 3u);
            at_field[0] += terms->red;
            at_field[1] += terms->green;
            at_field[2] += terms->blue;
        }
    }
    for (embed_i32 top = terms->top; !even && (top <= terms->bottom); top += LAMP_BLOCK)
    {
        for (embed_i32 left = terms->left; left <= terms->right; left += LAMP_BLOCK)
        {
            const embed_i32 right = lamp_least(left + LAMP_BLOCK - 1, terms->right);
            const embed_i32 bottom = lamp_least(top + LAMP_BLOCK - 1, terms->bottom);
            const LampTerms block = filled ? *terms : lamp_block_make(tile, terms, left, right, top, bottom);
            lamp_block_add(tile, &block, (CompositorRect){left, top, right - left + 1, bottom - top + 1}, shared,
                           filled, field);
        }
    }
}

// The light of the lamp of `terms` added to `field` at the texel `across`, `down` of the light, where the lamp lights
// the pixel under its center. `block` is the terms of the block of the texel
static void lamp_texel_add(const LampTile *tile, const LampTerms *terms, const LampTerms *block, embed_i32 across,
                           embed_i32 down, CompositorReach *shared, int filled, float *field)
{
    const float x = ((float)across + 0.5f) * tile->step_x;
    const float y = ((float)down + 0.5f) * tile->step_y;
    // a texel center lies inside the surface. Thus it is not negative, and its pixel is in the work
    const embed_i32 column = (embed_i32)x;
    const embed_i32 row = (embed_i32)y;
    if ((row < terms->top) || (row > terms->bottom) || (column < terms->left) || (column > terms->right))
    {
        return;
    }
    // the texel is one of the tile. Thus neither step is negative
    const embed_u32 texel =
        ((embed_u32)(down - tile->texel_top) * COMPOSITOR_LAMP_TEXELS) + (embed_u32)(across - tile->texel_left);
    const CompositorReach reach = filled ? shared[texel] : lamp_reached_at(tile, block, x, y);
    if ((shared != EMBED_NULL) && !filled)
    {
        shared[texel] = reach;
    }
    lamp_point_add(tile, terms, &reach, x, y, lamp_work_place(tile, column, row), field + ((embed_u64)texel * 3u));
}

// The light of the lamp of `terms` added to `field`, three floats for each texel. It goes to each texel of the tile
// whose center lies in the box that it lights. Unity makes the light of a light texture there. The normal and the
// planes are those of the pixel under the center
static void lamp_texels_add(const LampTile *tile, const LampTerms *terms, CompositorReach *shared, int filled,
                            float *field)
{
    for (embed_i32 top = tile->texel_top; top <= tile->texel_bottom; top += LAMP_BLOCK)
    {
        for (embed_i32 left = tile->texel_left; left <= tile->texel_right; left += LAMP_BLOCK)
        {
            const embed_i32 right = lamp_least(left + LAMP_BLOCK - 1, tile->texel_right);
            const embed_i32 bottom = lamp_least(top + LAMP_BLOCK - 1, tile->texel_bottom);
            // The centers of the texels lie inside the surface. Thus their pixels are not negative. The box of the
            // block is a pixel wider on each side, as a center can lie on the side of a pixel
            const LampTerms block =
                filled ? *terms
                       : lamp_block_make(tile, terms, (embed_i32)(((float)left + 0.5f) * tile->step_x) - 1,
                                         (embed_i32)(((float)right + 0.5f) * tile->step_x) + 1,
                                         (embed_i32)(((float)top + 0.5f) * tile->step_y) - 1,
                                         (embed_i32)(((float)bottom + 0.5f) * tile->step_y) + 1);
            for (embed_i32 down = top; down <= bottom; down += 1)
            {
                for (embed_i32 across = left; across <= right; across += 1)
                {
                    lamp_texel_add(tile, terms, &block, across, down, shared, filled, field);
                }
            }
        }
    }
}

// The light of each style of `used` at each pixel of the tile in `light`. Each pixel blends the four texels about it,
// as a bilinear sample of the light texture of Unity reads them
static void lamp_texels_spread(const LampTile *tile, embed_u32 used, float *light)
{
    for (embed_u32 style = 0u; style < COMPOSITOR_STYLES; style += 1u)
    {
        if (((used >> style) & 1u) == 0u)
        {
            continue;
        }
        const float *const texels = tile->lane->lamp_texels + ((embed_u64)style * COMPOSITOR_LAMP_TEXELS_ALL * 3u);
        float *const field = light + ((embed_u64)style * COMPOSITOR_TILE_PIXELS * 3u);
        for (embed_i32 row = tile->rect.y; row < (tile->rect.y + tile->rect.height); row += 1)
        {
            const LampSpan down = lamp_span(row, tile->share_y, tile->texels_y, tile->texel_top);
            const float *const upper = texels + ((embed_u64)down.low * COMPOSITOR_LAMP_TEXELS * 3u);
            const float *const lower = texels + ((embed_u64)down.high * COMPOSITOR_LAMP_TEXELS * 3u);
            for (embed_i32 column = tile->rect.x; column < (tile->rect.x + tile->rect.width); column += 1)
            {
                const LampSpan across = lamp_span(column, tile->share_x, tile->texels_x, tile->texel_left);
                float *const at_field = field + ((embed_u64)lamp_place(tile, column, row) * 3u);
                for (embed_u32 channel = 0u; channel < 3u; channel += 1u)
                {
                    const float top_left = upper[(across.low * 3u) + channel];
                    const float top = top_left + ((upper[(across.high * 3u) + channel] - top_left) * across.share);
                    const float bottom_left = lower[(across.low * 3u) + channel];
                    const float bottom =
                        bottom_left + ((lower[(across.high * 3u) + channel] - bottom_left) * across.share);
                    at_field[channel] = top + ((bottom - top) * down.share);
                }
            }
        }
    }
}

// The share of the mask of `style` at a texel: 1 for a style with no channel, and white for a region with no mask.
// Each channel of a mask is a value of its own, as in the shader of Unity. The alpha of the texel scales no other
// channel. An inverted style counts from 1 down
static float lamp_mask(const CompositorStyle *style, int masked, embed_u32 texel)
{
    if (style->channel == COMPOSITOR_MASK_NONE)
    {
        return 1.0f;
    }
    // the red, green and blue channels start at the bits 16, 8 and 0, and the alpha starts at 24
    const embed_u32 shift =
        (style->channel == COMPOSITOR_MASK_ALPHA) ? 24u : (8u * (COMPOSITOR_MASK_BLUE - style->channel));
    // a byte of a texel is a whole number that a float holds
    const float share = masked ? ((float)((texel >> shift) & 0xffu) * LAMP_BYTE) : 1.0f;
    return style->inverted ? (1.0f - share) : share;
}

// 1 where a lamp with the rendering layers `lamp` lights a command with the rendering layers `command`. A 0 holds each
// layer
static int lamp_renders(embed_u32 lamp, embed_u32 command)
{
    return (lamp == 0u) || (command == 0u) || ((lamp & command) != 0u);
}

// The light of each style of `used` in `light` kept from 0 to `scale`, and stepped to 255 levels of it. Unity writes
// the light over `scale` to a light texture of 8 bits. Then the combine reads it back times `scale`. A style holds
// `floats` floats
static void lamp_set_kept(float scale, embed_u32 used, float *light, embed_u64 floats)
{
    const float step = scale / 255.0f;
    for (embed_u32 style = 0u; style < COMPOSITOR_STYLES; style += 1u)
    {
        if (((used >> style) & 1u) == 0u)
        {
            continue;
        }
        float *const field = light + (style * floats);
        for (embed_u64 at = 0u; at < floats; at += 1u)
        {
            const float kept = (field[at] < 0.0f) ? 0.0f : ((field[at] > scale) ? scale : field[at]);
            // the level lies from 0 to 255, and the add of a half rounds it to the nearest
            field[at] = (float)(embed_u32)((kept / step) + 0.5f) * step;
        }
    }
}

// The digest of all that the lamp of `terms` gives over the tile before the normals and the planes. It is the tile, the
// size of the surface and the render scale of its light, and the images. It is the lamp with its points, and the edges
// that reach the tile. Two layers with the same digest share what the lamp gives
static embed_u64 lamp_digest(const LampTile *tile, const LampTerms *terms)
{
    const Compositor *const compositor = tile->compositor;
    const CompositorSurface *const surface = tile->surface;
    const CompositorLamp *const lamp = terms->lamp;
    const embed_u64 reads[4] = {((embed_u64)surface->width << 32u) | surface->height,
                                // a tile lies inside its surface. Thus neither place is negative
                                ((embed_u64)(embed_u32)tile->rect.x << 32u) | (embed_u32)tile->rect.y,
                                ((embed_u64)tile->texels_x << 32u) | tile->texels_y, compositor->image_stamp};
    embed_u64 digest =
        EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .bytes = reads, .count = EMBED_SIZEOF(reads));
    digest = EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .seed = digest, .bytes = lamp,
                        .count = EMBED_SIZEOF(*lamp));
    if ((lamp->kind == COMPOSITOR_LAMP_FREEFORM) || (lamp->kind == COMPOSITOR_LAMP_MESH))
    {
        digest = EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .seed = digest,
                            .bytes = surface->point + lamp->first_point,
                            .count = (embed_u64)lamp->point_count * EMBED_SIZEOF(CompositorPoint));
    }
    for (embed_u32 at = 0u; at < terms->edges; at += 1u)
    {
        CompositorEdge edge = surface->edge[tile->lane->edge_reaching[at]];
        // the place of a shape in the list changes no light
        edge.first = 0u;
        digest = EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .seed = digest, .bytes = &edge,
                            .count = EMBED_SIZEOF(edge));
    }
    return digest;
}

// The digest of the light of the lamp of `terms` over the tile of a layer. It goes on from `given`, the digest of what
// the lamp gives, with the normals and the planes that the lamp reads
static embed_u64 lamp_light_digest(const LampTile *tile, const LampTerms *terms, embed_u64 given)
{
    const embed_u64 reads[2] = {(terms->lamp->normals != COMPOSITOR_NORMALS_OFF) ? tile->normals_digest : 0ULL,
                                (terms->lamp->shadow_strength > 0.0f) ? tile->planes_digest : 0ULL};
    return EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .seed = given, .bytes = reads,
                      .count = EMBED_SIZEOF(reads));
}

// The light of the lamp of `terms` added to `field`, the light of its style over the tile. `keeping` is the place of
// the lamp among the lamps of the tile, or LAMP_NO_PLACE for a lamp that shares and keeps nothing.
//
// The layers of the tile share what the lamp gives before the normals and the planes. A lamp that adds its light can
// keep it too, from the light place `place` on. A kept light goes in whole. The light of an empty light tile comes from
// the lamp first
static void lamp_light_add(const LampTile *tile, const LampTerms *terms, embed_u32 keeping, embed_u32 place,
                           float *field)
{
    Compositor *const compositor = tile->compositor;
    const int scaled = tile->texels_x != 0u;
    const int shares = keeping != LAMP_NO_PLACE;
    const embed_u64 given = shares ? lamp_digest(tile, terms) : 0ULL;
    const int keeps =
        shares && (compositor->limits.light_tiles != 0u) && (terms->lamp->overlap == COMPOSITOR_OVERLAP_ADDITIVE);
    int empty = 0;
    float *const kept =
        keeps ? EMBED_CALL(compositor_kept_light, CompositorKeptCfg, .compositor = compositor, .place = place + keeping,
                           .digest = lamp_light_digest(tile, terms, given), .empty_out = &empty)
              : EMBED_NULL;
    const int lights = (kept == EMBED_NULL) || empty;
    float *const target = (kept == EMBED_NULL) ? field : kept;
    CompositorReach *const shared =
        shares ? (tile->lane->lamp_reach + ((embed_u64)keeping * COMPOSITOR_LAMP_TEXELS_ALL)) : EMBED_NULL;
    const int filled = shares && (tile->lane->reach_digest[keeping] == given);
    if (lights && scaled)
    {
        lamp_texels_add(tile, terms, shared, filled, target);
    }
    if (lights && !scaled)
    {
        lamp_field_add(tile, terms, shared, filled, target);
    }
    if (lights && shares)
    {
        tile->lane->reach_digest[keeping] = given;
    }
    if (tile->lane->profile != EMBED_NULL)
    {
        tile->lane->profile->lamps_lit += 1u;
        tile->lane->profile->lamps_kept += lights ? 0u : 1u;
    }
    if (kept == EMBED_NULL)
    {
        return;
    }
    const embed_u64 floats = scaled ? (COMPOSITOR_LAMP_TEXELS_ALL * 3ULL) : (COMPOSITOR_TILE_PIXELS * 3ULL);
    for (embed_u64 at = 0u; at < floats; at += 1u)
    {
        field[at] += kept[at];
    }
}

// The light of each style in `light` for the commands with the rendering layers `rendering`. It is the sum of the
// light of the `reached` lamps of the tile that light those layers. The styles of `used` start at 0.
//
// Where the light has a render scale below 1, the lamps light the texels of the tile first. The HDR emulation scale
// keeps the texels, as the light texture holds them. Then each pixel blends the texels about it.
//
// The first lamps of the tile share what they give with the other layers, and they can keep their light. A global lamp
// costs less than that
static void lamp_set_make(const LampTile *tile, embed_u32 reached, embed_u32 used, embed_u32 rendering, float *light)
{
    const Compositor *const compositor = tile->compositor;
    const CompositorSurface *const surface = tile->surface;
    const int scaled = tile->texels_x != 0u;
    float *const made = scaled ? tile->lane->lamp_texels : light;
    const embed_u64 floats = scaled ? (COMPOSITOR_LAMP_TEXELS_ALL * 3ULL) : (COMPOSITOR_TILE_PIXELS * 3ULL);
    for (embed_u32 style = 0u; style < COMPOSITOR_STYLES; style += 1u)
    {
        if ((used >> style) & 1u)
        {
            __builtin_memset(made + (style * floats), 0, floats * EMBED_SIZEOF(float));
        }
    }
    const int keeps = compositor->limits.light_tiles != 0u;
    const embed_u32 first_place =
        keeps ? compositor_kept_place(compositor, surface, &tile->rect, tile->layer_index) : 0u;
    embed_u32 keeping = 0u;
    for (embed_u32 at = 0u; at < reached; at += 1u)
    {
        const embed_u32 index = tile->lane->lamp_reaching[at];
        const CompositorLamp *const lamp = &surface->lamp[index];
        embed_u32 own = LAMP_NO_PLACE;
        if ((keeping < COMPOSITOR_KEPT_LAMPS) && (lamp->kind != COMPOSITOR_LAMP_GLOBAL))
        {
            own = keeping;
            keeping += 1u;
        }
        LampTerms terms;
        if (!lamp_renders(lamp->rendering, rendering) ||
            !lamp_terms_make(tile, lamp, &surface->lamp_box[index], &tile->work, &terms, lamp->shadow_strength > 0.0f))
        {
            continue;
        }
        lamp_light_add(tile, &terms, own, first_place, made + (lamp->style * floats));
    }
    if (surface->hdr_scale > 0.0f)
    {
        lamp_set_kept(surface->hdr_scale, used, made, floats);
    }
    if (scaled)
    {
        lamp_texels_spread(tile, used, light);
    }
}

// The sets of rendering layers whose light the tile keeps. A set holds the rendering layers of a command and the light
// of each style for them. The tile keeps `count` sets, and `next` is the set that the next new one takes once all are
// in use
typedef struct
{
    embed_u32 rendering[COMPOSITOR_LIGHT_SETS];
    embed_u32 count;
    embed_u32 next;
} LampSets;

// the clock of the profile of `lane` in nanoseconds, or 0 where it has none
static unsigned long long lamp_clock(const CompositorLane *lane)
{
    return (lane->profile != EMBED_NULL) ? lane->profile->clock_ns() : 0ULL;
}

// the time since `from` added to the step `step` of the profile of `lane`, where it has one
static void lamp_clocked(const CompositorLane *lane, embed_u32 step, unsigned long long from)
{
    if (lane->profile != EMBED_NULL)
    {
        lane->profile->ns[step] += lane->profile->clock_ns() - from;
    }
}

// The light of each style for the rendering layers of `command`. A set that the tile keeps for those layers gives it.
// Else a free set, or the next set in turn, takes the light of those layers
static const float *lamp_set_light(const LampTile *tile, LampSets *sets, embed_u32 reached, embed_u32 used,
                                   const CompositorCommand *command)
{
    Compositor *const compositor = tile->compositor;
    const embed_u64 set_floats = (embed_u64)COMPOSITOR_STYLES * COMPOSITOR_TILE_PIXELS * 3u;
    for (embed_u32 at = 0u; at < sets->count; at += 1u)
    {
        if (sets->rendering[at] == command->rendering)
        {
            return tile->lane->lamp_field + (at * set_floats);
        }
    }
    embed_u32 set = sets->next;
    if (sets->count < compositor->limits.lit)
    {
        set = sets->count;
        sets->count += 1u;
    }
    else
    {
        sets->next = (sets->next + 1u) % compositor->limits.lit;
    }
    sets->rendering[set] = command->rendering;
    float *const light = tile->lane->lamp_field + (set * set_floats);
    const unsigned long long from = lamp_clock(tile->lane);
    lamp_set_make(tile, reached, used, command->rendering, light);
    lamp_clocked(tile->lane, COMPOSITOR_PROFILE_FIELD, from);
    return light;
}

// The pixels of each command of the layer lit and put over the target, as the combine of Unity gives them
// (CombinedShapeLightShared.hlsl). The color is the color times the sum of the light of each style times its
// multiplicative share and its mask. The add is the sum of the light of each style times its additive share and its
// mask. The pixel is the color plus the add times its alpha, from 0 to its alpha.
//
// The light of a command comes from the `reached` lamps that light its rendering layers. A glyph run and an unlit
// command go over the target with no light. A blend mode other than normal acts on a clear ground, and the pixel then
// goes over the target
static void lamp_colors_draw(const LampTile *tile, embed_u32 used, embed_u32 reached)
{
    Compositor *const compositor = tile->compositor;
    embed_u32 *const pixels = tile->lane->lamp_pixels;
    LampSets sets = {.count = 0u, .next = 0u};
    for (embed_u32 at = 0u; at < tile->layer->shown_count; at += 1u)
    {
        const CompositorCommand *const command = &tile->layer->shown[at];
        if ((command->type == COMPOSITOR_GLYPH_RUN) || (command->unlit != 0u))
        {
            compositor_part_draw(&(CompositorPartCfg){.compositor = compositor,
                                                      .surface_read = tile->surface,
                                                      .layer_read = tile->layer,
                                                      .command = command,
                                                      .target = tile->target,
                                                      .stride = tile->stride,
                                                      .rect = tile->rect});
            continue;
        }
        CompositorRect part = {0, 0, 0, 0};
        if (!compositor_part_draw(&(CompositorPartCfg){.compositor = compositor,
                                                       .surface_read = tile->surface,
                                                       .layer_read = tile->layer,
                                                       .command = command,
                                                       .target = pixels,
                                                       .stride = COMPOSITOR_TILE,
                                                       .rect = tile->rect,
                                                       .lamps = 1,
                                                       .part_out = &part}))
        {
            continue;
        }
        const float *const field = lamp_set_light(tile, &sets, reached, used, command);
        const CompositorImage *const mask = lamp_image(compositor, command, command->mask);
        for (embed_i32 row = part.y; row < (part.y + part.height); row += 1)
        {
            // the row lies inside the tile and the target: it is not negative
            embed_u32 *const line = tile->target + ((embed_u64)(embed_u32)(row - tile->rect.y) * tile->stride);
            for (embed_i32 column = part.x; column < (part.x + part.width); column += 1)
            {
                const embed_u32 place = lamp_place(tile, column, row);
                const embed_u32 pixel = pixels[place];
                pixels[place] = 0u;
                const embed_u32 alpha = pixel >> 24u;
                if (alpha == 0u)
                {
                    continue;
                }
                const embed_u32 texel = (mask != EMBED_NULL) ? lamp_texel(command, mask, column, row) : 0u;
                float modulate[3] = {0.0f, 0.0f, 0.0f};
                float add[3] = {0.0f, 0.0f, 0.0f};
                for (embed_u32 style = 0u; style < COMPOSITOR_STYLES; style += 1u)
                {
                    if (((used >> style) & 1u) == 0u)
                    {
                        continue;
                    }
                    const CompositorStyle *const blend = &tile->surface->style[style];
                    const float share = lamp_mask(blend, mask != EMBED_NULL, texel);
                    const float *const light = field + ((((embed_u64)style * COMPOSITOR_TILE_PIXELS) + place) * 3u);
                    for (embed_u32 channel = 0u; channel < 3u; channel += 1u)
                    {
                        modulate[channel] += light[channel] * blend->multiplicative * share;
                        add[channel] += light[channel] * blend->additive * share;
                    }
                }
                const float most = (float)alpha;
                embed_u32 made = pixel & 0xff000000u;
                for (embed_u32 channel = 0u; channel < 3u; channel += 1u)
                {
                    // the channels lie at the bits 16, 8 and 0
                    const embed_u32 shift = 16u - (8u * channel);
                    const float value = ((float)((pixel >> shift) & 0xffu) * modulate[channel]) + (add[channel] * most);
                    const float kept = (value < 0.0f) ? 0.0f : ((value > most) ? most : value);
                    // the value lies from 0 to the alpha, a byte, and the add of a half rounds it
                    made |= (embed_u32)(kept + 0.5f) << shift;
                }
                line[column - tile->rect.x] = compositor_over_one(line[column - tile->rect.x], made);
            }
        }
    }
}

// The light of the lamp of the block `terms` in empty space added onto the target, as the volumetric light of Unity
// adds it. Its color is the volume color of the lamp, and its shadow takes the volume shadow strength. Each channel
// saturates at 255, and the alpha rises to the greatest channel
static void lamp_volume_block(const LampTile *tile, const LampTerms *terms)
{
    const CompositorLamp *const lamp = terms->lamp;
    const float volume = lamp_saturate(lamp->volume) * 255.0f;
    const int shadowed = (lamp->volume_shadow > 0.0f) && (lamp->kind != COMPOSITOR_LAMP_GLOBAL);
    for (embed_i32 row = terms->top; row <= terms->bottom; row += 1)
    {
        // the row lies inside the tile and the target: it is not negative
        embed_u32 *const line = tile->target + ((embed_u64)(embed_u32)(row - tile->rect.y) * tile->stride);
        for (embed_i32 column = terms->left; column <= terms->right; column += 1)
        {
            const float x = (float)column + 0.5f;
            const float y = (float)row + 0.5f;
            const CompositorReach light = lamp_reached_at(tile, terms, x, y);
            if (light.share <= 0.0f)
            {
                continue;
            }
            float scale = light.share * volume;
            if (shadowed)
            {
                scale *= 1.0f - (lamp_saturate(lamp->volume_shadow) *
                                 lamp_shadow(tile, terms, &light, lamp_work_place(tile, column, row)));
            }
            const float add[3] = {terms->volume[0] * light.red * scale, terms->volume[1] * light.green * scale,
                                  terms->volume[2] * light.blue * scale};
            const embed_u32 pixel = line[column - tile->rect.x];
            embed_u32 alpha = pixel >> 24u;
            embed_u32 made = 0u;
            for (embed_u32 channel = 0u; channel < 3u; channel += 1u)
            {
                const embed_u32 shift = 16u - (8u * channel);
                const float value = (float)((pixel >> shift) & 0xffu) + add[channel];
                // the value lies from 0 to 255, a byte, and the add of a half rounds it
                const embed_u32 byte = (value >= 255.0f) ? 255u : (embed_u32)(value + 0.5f);
                alpha = (byte > alpha) ? byte : alpha;
                made |= byte << shift;
            }
            line[column - tile->rect.x] = made | (alpha << 24u);
        }
    }
}

// the light of the lamp of `terms` in empty space added onto the target, block by block
static void lamp_volume_add(const LampTile *tile, const LampTerms *terms)
{
    for (embed_i32 top = terms->top; top <= terms->bottom; top += LAMP_BLOCK)
    {
        for (embed_i32 left = terms->left; left <= terms->right; left += LAMP_BLOCK)
        {
            const LampTerms block = lamp_block_make(tile, terms, left, lamp_least(left + LAMP_BLOCK - 1, terms->right),
                                                    top, lamp_least(top + LAMP_BLOCK - 1, terms->bottom));
            lamp_volume_block(tile, &block);
        }
    }
}

// The tiles along a side of `count` tiles whose light the `length` pixels from `from` change. `reach` is the reach of a
// texel of the light. The first of them goes into `first_out`, and the answer is their count
static embed_i32 lamp_tiles_reached(embed_i32 from, embed_i32 length, embed_i32 reach, embed_u32 count,
                                    embed_i32 *first_out)
{
    // a tile and a count of tiles are far inside an int
    const embed_i32 side = (embed_i32)COMPOSITOR_TILE;
    const embed_i32 last_tile = (embed_i32)count - 1;
    const embed_i32 low = ((from - reach) < 0) ? 0 : ((from - reach) / side);
    const embed_i32 high = (from + length + reach - 1) / side;
    *first_out = low;
    return ((high < last_tile) ? high : last_tile) - low + 1;
}

int compositor_lamp_reached(const CompositorReachedCfg *args)
{
    Compositor *const compositor = args->compositor;
    if ((args->surface >= COMPOSITOR_SURFACES) || !compositor->surface[args->surface].open ||
        (args->lamp >= compositor->surface[args->surface].lamps) || (args->layer >= COMPOSITOR_LAYERS))
    {
        return 0;
    }
    const CompositorSurface *const surface = &compositor->surface[args->surface];
    const CompositorLamp *const lamp = &surface->lamp[args->lamp];
    const CompositorRect *const box = &surface->lamp_box[args->lamp];
    if (((lamp->layers >> args->layer) & 1u) == 0u)
    {
        return 0;
    }
    CompositorReached reached = {*box, {0, 0, 0, 0}, 0u};
    if ((box->width > 0) && (box->height > 0))
    {
        reached.tiles.width =
            lamp_tiles_reached(box->x, box->width, compositor_lamp_reach(surface->width, surface->light_scale),
                               surface->columns, &reached.tiles.x);
        reached.tiles.height =
            lamp_tiles_reached(box->y, box->height, compositor_lamp_reach(surface->height, surface->light_scale),
                               surface->rows, &reached.tiles.y);
        const LampTile tile = {
            .compositor = compositor, .lane = &compositor->lane[0], .surface = surface, .layer_index = args->layer};
        LampTerms terms;
        reached.edges = lamp_terms_make(&tile, lamp, box, box, &terms, lamp_shadowed(lamp)) ? terms.edges : 0u;
    }
    *args->reached_out = reached;
    return 1;
}

// the top layer of the bits `layers`, or COMPOSITOR_LAYERS for none
static embed_u32 lamp_top_layer(embed_u32 layers)
{
    const embed_u32 kept = layers & LAMP_LAYER_BITS;
    // a word with a bit set has fewer than 32 leading zeros
    return (kept == 0u) ? COMPOSITOR_LAYERS : (31u - (embed_u32)__builtin_clz(kept));
}

void compositor_lamp_layer(const CompositorPartCfg *args)
{
    Compositor *const compositor = args->compositor;
    CompositorLane *const lane = args->lane;
    const CompositorSurface *const surface = args->surface_read;
    LampTile tile = {.compositor = compositor,
                     .lane = lane,
                     .surface = surface,
                     .layer = args->layer_read,
                     .layer_index = args->layer,
                     .target = args->target,
                     .stride = args->stride,
                     .rect = args->rect,
                     .work = args->rect};
    // Where the light has a render scale below 1, the work is the tile and the reach of a texel about it. The surface
    // cuts it. The texels of the tile are those that a pixel of the tile blends
    if (surface->light_scale < 1.0f)
    {
        const embed_i32 reach_x = compositor_lamp_reach(surface->width, surface->light_scale);
        const embed_i32 reach_y = compositor_lamp_reach(surface->height, surface->light_scale);
        // a surface side is below the limits, and fits an int
        const embed_i32 width = (embed_i32)surface->width;
        const embed_i32 height = (embed_i32)surface->height;
        const embed_i32 left = ((args->rect.x - reach_x) < 0) ? 0 : (args->rect.x - reach_x);
        const embed_i32 top = ((args->rect.y - reach_y) < 0) ? 0 : (args->rect.y - reach_y);
        const embed_i32 right =
            ((args->rect.x + args->rect.width + reach_x) > width) ? width : (args->rect.x + args->rect.width + reach_x);
        const embed_i32 bottom = ((args->rect.y + args->rect.height + reach_y) > height)
                                     ? height
                                     : (args->rect.y + args->rect.height + reach_y);
        tile.work = (CompositorRect){left, top, right - left, bottom - top};
        tile.texels_x = compositor_lamp_texels(surface->width, surface->light_scale);
        tile.texels_y = compositor_lamp_texels(surface->height, surface->light_scale);
        tile.step_x = (float)surface->width / (float)tile.texels_x;
        tile.step_y = (float)surface->height / (float)tile.texels_y;
        tile.share_x = (float)tile.texels_x / (float)surface->width;
        tile.share_y = (float)tile.texels_y / (float)surface->height;
        // the texels count from 0 here, and a kept texel is not negative and fits an int
        tile.texel_left = (embed_i32)lamp_span(args->rect.x, tile.share_x, tile.texels_x, 0).low;
        tile.texel_right =
            (embed_i32)lamp_span(args->rect.x + args->rect.width - 1, tile.share_x, tile.texels_x, 0).high;
        tile.texel_top = (embed_i32)lamp_span(args->rect.y, tile.share_y, tile.texels_y, 0).low;
        tile.texel_bottom =
            (embed_i32)lamp_span(args->rect.y + args->rect.height - 1, tile.share_y, tile.texels_y, 0).high;
    }
    // The styles that some lamp of the layer uses, anywhere on the surface. A style in use gives no light where no lamp
    // of it reaches, as in Unity. The lamps of the layer that reach the work, in their order
    embed_u32 used = 0u;
    embed_u32 reached = 0u;
    int normals = 0;
    int shadows = 0;
    for (embed_u32 at = 0u; at < surface->lamps; at += 1u)
    {
        const CompositorLamp *const lamp = &surface->lamp[at];
        if (((lamp->layers >> args->layer) & 1u) == 0u)
        {
            continue;
        }
        used |= 1u << lamp->style;
        const CompositorRect *const box = &surface->lamp_box[at];
        if ((box->width <= 0) || (box->height <= 0) || (box->x >= (tile.work.x + tile.work.width)) ||
            (box->y >= (tile.work.y + tile.work.height)) || ((box->x + box->width) <= tile.work.x) ||
            ((box->y + box->height) <= tile.work.y))
        {
            continue;
        }
        lane->lamp_reaching[reached] = at;
        reached += 1u;
        normals |= (lamp->normals != COMPOSITOR_NORMALS_OFF) && (lamp->kind != COMPOSITOR_LAMP_GLOBAL);
        shadows |= lamp_shadowed(lamp);
    }
    // the work pixels serve the work, and then the tile at the stride of a tile
    const embed_u64 work_pixels = (embed_u64)tile.work.width * (embed_u64)tile.work.height;
    __builtin_memset(lane->lamp_pixels, 0,
                     ((work_pixels > COMPOSITOR_TILE_PIXELS) ? work_pixels : COMPOSITOR_TILE_PIXELS) *
                         EMBED_SIZEOF(embed_u32));
    const int shown = args->layer_read->shown_count != 0u;
    // the planes of the shadows serve each lamp of the tile, and the volumes on an empty layer too
    const unsigned long long planes_from = lamp_clock(lane);
    if (shadows)
    {
        lamp_planes_make(&tile);
    }
    if (shown && normals)
    {
        lamp_normals_make(&tile);
    }
    if (shown && (compositor->limits.light_tiles != 0u))
    {
        tile.normals_digest = normals
                                  ? EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .bytes = lane->lamp_normals,
                                               .count = work_pixels * 4ULL * EMBED_SIZEOF(float))
                                  : 0ULL;
        tile.planes_digest = shadows
                                 ? EMBED_CALL(compositor_kept_digest, CompositorDigestCfg, .bytes = lane->lamp_planes,
                                              .count = work_pixels * 3ULL * EMBED_SIZEOF(float))
                                 : 0ULL;
    }
    lamp_clocked(lane, COMPOSITOR_PROFILE_PLANES, planes_from);
    if (shown)
    {
        // the draw of the colors makes the fields that it needs, and the time of a field is no time of the color
        const unsigned long long field =
            (lane->profile != EMBED_NULL) ? lane->profile->ns[COMPOSITOR_PROFILE_FIELD] : 0ULL;
        const unsigned long long colors_from = lamp_clock(lane);
        lamp_colors_draw(&tile, used, reached);
        lamp_clocked(lane, COMPOSITOR_PROFILE_COLOR, colors_from);
        if (lane->profile != EMBED_NULL)
        {
            lane->profile->ns[COMPOSITOR_PROFILE_COLOR] -= lane->profile->ns[COMPOSITOR_PROFILE_FIELD] - field;
        }
    }
    const unsigned long long volumes_from = lamp_clock(lane);
    for (embed_u32 at = 0u; at < reached; at += 1u)
    {
        const embed_u32 index = lane->lamp_reaching[at];
        const CompositorLamp *const lamp = &surface->lamp[index];
        if ((lamp->volume <= 0.0f) || (lamp_top_layer(lamp->layers) != args->layer))
        {
            continue;
        }
        LampTerms terms;
        if (lamp_terms_make(&tile, lamp, &surface->lamp_box[index], &tile.rect, &terms, lamp->volume_shadow > 0.0f))
        {
            lamp_volume_add(&tile, &terms);
        }
    }
    lamp_clocked(lane, COMPOSITOR_PROFILE_VOLUME, volumes_from);
}
