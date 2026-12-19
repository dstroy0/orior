// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_draw.c: the draw of a world through the compositor. A layer of tiles records the tiles in the view alone, and
// the parallax of the layer moves it by a share of the view. The instances draw in the order of their depth, the
// deepest first, and in the order of their rows inside one depth. The draw sorts them only where that order changes.
//
// Each place of the view goes to the pixels of the window times the drawn scale of the scene. Each frame is a drawn
// frame at that scale. A sprite of live limbs draws a capsule for each stroke instead, at the joints of its pose. The
// texts of the GUI draw over the window apart from the view (scene_gui.c).
//
// The lamps of the game come first (scene_light.c). A region on a layer that a lamp lights reads the normal map and
// the mask of its image, where the play read them
#include "../../arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "scene_internal.h"

// the reach of a place of the window in pixels, past which a command draws nothing that a window shows
#define DRAW_REACH 30000

// A draw. It holds the scene, the world, the surface of the compositor and the view in 16.16. Then it holds the
// share of the way between the two steps and the scale of the drawn frames. Then it holds the count of the commands
// that the compositor refused. Last are the bits of the layers that a lamp lights
typedef struct
{
    Reddo2dScene *scene;
    const Reddo2dWorld *world;
    Compositor *compositor;
    embed_u32 surface;
    embed_i32 view_x;
    embed_i32 view_y;
    embed_i32 alpha;
    embed_i32 scale;
    unsigned int refused;
    embed_u32 lit;
} SceneDraw;

// `value` over `size`, rounded down, with `size` above 0
static embed_i32 draw_floored(embed_i32 value, embed_i32 size)
{
    const embed_i32 quotient = value / size;
    return quotient - (((value % size) != 0) && (value < 0));
}

// `value` kept from `low` to `high`
static embed_i32 draw_inside(embed_i32 value, embed_i32 low, embed_i32 high)
{
    const embed_i32 raised = (value < low) ? low : value;
    return (raised > high) ? high : raised;
}

// the light of the tint of an opacity in 16.16, white times the opacity on each channel
static embed_u32 draw_light(embed_i32 opacity)
{
    const embed_i32 share = draw_inside(opacity, 0, SCENE_WHOLE);
    // a share of 65536 at most times 255 stays inside 32 bits, and the result is a byte
    const embed_u32 alpha = (embed_u32)(((share * 255) + (SCENE_WHOLE / 2)) / SCENE_WHOLE);
    return alpha * 0x01010101u;
}

// The light of the tint `blend`, 0x00rrggbb, at the opacity `opacity` in 16.16. Each channel is the color times the
// opacity, as the compositor takes a premultiplied light
static embed_u32 draw_tinted(embed_i32 opacity, embed_i32 blend)
{
    const embed_u32 light = draw_light(opacity);
    const embed_u32 alpha = light & 0xffu;
    // the bits of a color go as they are
    const embed_u32 color = (embed_u32)blend;
    // each channel times the alpha is below 65536, and the divide by 255 gives back a byte
    const embed_u32 red = ((((color >> 16u) & 0xffu) * alpha) + 127u) / 255u;
    const embed_u32 green = ((((color >> 8u) & 0xffu) * alpha) + 127u) / 255u;
    const embed_u32 blue = (((color & 0xffu) * alpha) + 127u) / 255u;
    return (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
}

// The place `place` of the view in 16.16 as a place of the window: times the scale, then moved by `pixels` pixels of
// the window. It stays inside DRAW_REACH pixels, as a place past it draws nothing that a window shows
static embed_i32 draw_scaled(const SceneDraw *draw, embed_i32 place, embed_i32 pixels)
{
    const embed_i64 scaled = ((embed_i64)place * draw->scale) + ((embed_i64)pixels * SCENE_WHOLE);
    const embed_i64 reach = (embed_i64)DRAW_REACH * SCENE_WHOLE;
    const embed_i64 kept = (scaled < -reach) ? -reach : ((scaled > reach) ? reach : scaled);
    // a place inside DRAW_REACH pixels holds in 16.16
    return (embed_i32)kept;
}

// The role of a region or a capsule in the shadows, a code of COMPOSITOR_SHADOW_*. Then the alpha cutoff of its
// stencil as a byte, and the bits of the layers that it shadows as the renderer of a caster
typedef struct
{
    embed_u32 shadow;
    embed_u32 cutoff;
    embed_u32 caster_layers;
} DrawRole;

// The role in the shadows of a region or a capsule of an instance of `object`. The renderer of a caster whose casting
// option has self shadows takes COMPOSITOR_SHADOW_SELF. The renderer of another caster takes
// COMPOSITOR_SHADOW_UNSHADOWED, and any other renderer takes the shadow. The renderer of a caster takes the alpha
// cutoff and the caster layers of its object. A pixel at or above the cutoff marks the stencil, as Unity's test keeps
// it, and so the cutoff in a byte rounds up
static DrawRole draw_role(const Reddo2dObject *object)
{
    const embed_i32 *const value = object->value;
    // a code of a table is a small whole number, 0 or more
    const embed_u32 caster = (embed_u32)(value[REDDO2D_OBJECT_SHADOW_CASTER] >> REDDO2D_FIXED_SHIFT);
    const embed_u32 casting = (embed_u32)(value[REDDO2D_OBJECT_CASTING_OPTION] >> REDDO2D_FIXED_SHIFT);
    const int self = (casting == REDDO2D_CASTING_SELF) || (casting == REDDO2D_CASTING_CAST_AND_SELF);
    const embed_u32 renderer = self ? COMPOSITOR_SHADOW_SELF : COMPOSITOR_SHADOW_UNSHADOWED;
    // a cutoff from 0 to 1 in 16.16 times 255, rounded up, is a byte
    const embed_u32 cutoff =
        (embed_u32)((((embed_i64)value[REDDO2D_OBJECT_ALPHA_CUTOFF] * 255) + (SCENE_WHOLE - 1)) / SCENE_WHOLE);
    return (DrawRole){(caster == REDDO2D_CASTER_NONE) ? COMPOSITOR_SHADOW_TAKES : renderer, cutoff,
                      object->caster_layers};
}

// The rectangle of the image of `frame` from its source, at the place x, y of the view in 16.16 moved by `left`, `top`
// pixels of the window. On a layer that a lamp lights, the region reads the normal map and the mask of its image. It
// reads each where the compositor holds its pixels. The region has the role `role` in the shadows
static void draw_region(SceneDraw *draw, embed_u32 layer, embed_i32 x, embed_i32 y, embed_i32 left, embed_i32 top,
                        const Reddo2dSceneFrame *frame, embed_u32 light, embed_u32 flip, DrawRole role)
{
    const unsigned int bases = draw->scene->bases;
    const int lit = (((draw->lit >> layer) & 1u) != 0u) && (frame->image < bases);
    const embed_u32 normals = lit ? (frame->image + bases) : 0u;
    const embed_u32 mask = lit ? (frame->image + (2u * bases)) : 0u;
    const int recorded = EMBED_CALL(
        compositor_compositor_record.region, CompositorRegionCfg, .compositor = draw->compositor,
        .surface = draw->surface, .layer = layer, .x = draw_scaled(draw, x, left), .y = draw_scaled(draw, y, top),
        .image = frame->image, .source_x = frame->source_x, .source_y = frame->source_y, .width = frame->width,
        .height = frame->height, .light = light, .dark = 0u, .mode = COMPOSITOR_NORMAL, .flip = flip,
        .lit = lit && (draw->compositor->image[normals].pixels != NULL), .normals = normals,
        .masked = lit && (draw->compositor->image[mask].pixels != NULL), .mask = mask, .shadow = role.shadow,
        .cutoff = role.cutoff, .caster_layers = role.caster_layers);
    draw->refused += recorded ? 0u : 1u;
}

// The top left in 16.16 of the layer `at` of `map`, moved by the share of the view that its parallax gives. It also
// moves by the place that its speed gives, between the two steps
static void draw_origin(const SceneDraw *draw, const Reddo2dMap *map, unsigned int at, embed_i32 *x, embed_i32 *y)
{
    const Reddo2dMapLayer *const layer = &map->layers[at];
    const Reddo2dWorld *const world = draw->world;
    const embed_i32 moved_x = scene_between(world->layer_xprevious[at], world->layer_x[at], draw->alpha);
    const embed_i32 moved_y = scene_between(world->layer_yprevious[at], world->layer_y[at], draw->alpha);
    // a view inside 32767 pixels times a parallax stays inside 32 bits after the shift
    *x = layer->offset_x + moved_x - (embed_i32)(((embed_i64)draw->view_x * layer->parallax_x) / SCENE_WHOLE);
    *y = layer->offset_y + moved_y - (embed_i32)(((embed_i64)draw->view_y * layer->parallax_y) / SCENE_WHOLE);
}

// The tile of the gid `raw` of `map`, with its flips, at the top left of its cell `x`, `y` in 16.16. A tile taller
// than the cell grows up from the bottom of the cell, as Tiled draws it. A tile with the flag `shadow` is the renderer
// of a caster with no self shadows, at the cutoff of Unity, on each layer
static void draw_tile(SceneDraw *draw, const Reddo2dMap *map, unsigned int file, embed_u32 raw, embed_i32 x,
                      embed_i32 y, embed_u32 layer, embed_u32 light)
{
    const unsigned int gid = raw & REDDO2D_MAP_GID;
    const embed_u32 bits = map->gid_bits[(gid < map->gid_end) ? gid : 0u];
    const DrawRole role = {((bits & draw->scene->shadow_bit[file]) != 0u) ? COMPOSITOR_SHADOW_UNSHADOWED
                                                                          : COMPOSITOR_SHADOW_TAKES,
                           SCENE_CASTER_CUTOFF, REDDO2D_LAYERS_ALL};
    const unsigned int at = EMBED_CALL(reddo2d_map.tileset, Reddo2dMapCfg, .map_read = map, .gid = gid);
    const Reddo2dMapTileset *const tileset = &map->tilesets[at];
    const unsigned int local = gid - tileset->first_gid;
    // the scale of a window is a small whole number
    const unsigned int scale = (unsigned int)draw->scale;
    const Reddo2dSceneFrame frame = {
        draw->scene->tileset_image[file][at],
        (tileset->margin + ((local % tileset->columns) * (tileset->tile_width + tileset->spacing))) * scale,
        (tileset->margin + ((local / tileset->columns) * (tileset->tile_height + tileset->spacing))) * scale,
        tileset->tile_width * scale,
        tileset->tile_height * scale,
        0,
        0,
    };
    const embed_u32 flip = (((raw & REDDO2D_MAP_FLIP_ACROSS) != 0u) ? COMPOSITOR_FLIP_ACROSS : 0u) |
                           (((raw & REDDO2D_MAP_FLIP_DOWN) != 0u) ? COMPOSITOR_FLIP_DOWN : 0u);
    // the tiles of a tileset are inside 32767 pixels
    draw_region(draw, layer, x, y + REDDO2D_FIXED(map->tile_size) - REDDO2D_FIXED((embed_i32)tileset->tile_height), 0,
                0, &frame, light, flip, role);
}

// The tiles of the layer `at` of `map` that the view shows. The cells reach past the view by the tiles that the largest
// tile of the map covers, to the left and down
static void draw_tiles(SceneDraw *draw, const Reddo2dMap *map, unsigned int file, unsigned int at)
{
    const Reddo2dMapLayer *const layer = &map->layers[at];
    const embed_i32 size = REDDO2D_FIXED(map->tile_size);
    // the columns and the rows of a map, and its reach, hold to 65535, which an int holds
    const embed_i32 columns = (embed_i32)map->width;
    const embed_i32 rows = (embed_i32)map->height;
    const embed_i32 reach = (embed_i32)draw->scene->reach[file];
    embed_i32 origin_x = 0;
    embed_i32 origin_y = 0;
    draw_origin(draw, map, at, &origin_x, &origin_y);
    const embed_i32 left = draw_inside(draw_floored(-origin_x, size) - reach, 0, columns);
    const embed_i32 right = draw_inside(draw_floored(draw->world->view_width - 1 - origin_x, size) + 1, 0, columns);
    const embed_i32 top = draw_inside(draw_floored(-origin_y, size), 0, rows);
    const embed_i32 bottom =
        draw_inside(draw_floored(draw->world->view_height - 1 - origin_y, size) + 1 + reach, 0, rows);
    const embed_u32 place = draw->scene->layer_place[file][at];
    const embed_u32 light = draw_light(layer->opacity);
    for (embed_i32 row = top; row < bottom; row += 1)
    {
        // a cell inside the map, which the clamps keep
        const embed_u32 *const gids = &map->gids[layer->first + ((unsigned int)row * map->width)];
        for (embed_i32 column = left; column < right; column += 1)
        {
            if ((gids[column] & REDDO2D_MAP_GID) != 0u)
            {
                draw_tile(draw, map, file, gids[column], origin_x + (column * size), origin_y + (row * size), place,
                          light);
            }
        }
    }
}

// the image of the image layer `at` of `map`, whole, at the origin of the layer
static void draw_picture(SceneDraw *draw, const Reddo2dMap *map, unsigned int file, unsigned int at)
{
    const Reddo2dMapLayer *const layer = &map->layers[at];
    const unsigned int image = draw->scene->layer_image[file][at];
    const CompositorImage *const held = &draw->compositor->image[image];
    const Reddo2dSceneFrame frame = {image, 0u, 0u, held->width, held->height, 0, 0};
    embed_i32 origin_x = 0;
    embed_i32 origin_y = 0;
    draw_origin(draw, map, at, &origin_x, &origin_y);
    draw_region(draw, draw->scene->layer_place[file][at], origin_x, origin_y, 0, 0, &frame, draw_light(layer->opacity),
                0u, (DrawRole){COMPOSITOR_SHADOW_TAKES, 0u, 0u});
}

// the order of two keys of the draw of the instances
static int draw_key_order(const void *left, const void *right)
{
    const embed_u64 one = *(const embed_u64 *)left;
    const embed_u64 other = *(const embed_u64 *)right;
    return (one > other) - (one < other);
}

// The order of the draw of the instances of the world: a key for each row, the deepest first, then the row. The keys
// sort only where a key comes before the key of the row before it
static void draw_ordered(SceneDraw *draw)
{
    const Reddo2dWorld *const world = draw->world;
    embed_u64 *const order = draw->scene->order;
    unsigned int descents = 0u;
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        // the bits of a depth, its sign turned, so that the order of the words is the order of the depths
        const embed_u32 depth = (embed_u32)world->depth[row] ^ 0x80000000u;
        order[row] = ((embed_u64)(~depth) << 32u) | row;
        descents += ((row > 0u) && (order[row] < order[row - 1u])) ? 1u : 0u;
    }
    if (descents != 0u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = order, .bytes = sizeof(embed_u64),
                         .scratch = draw->scene->order_spare, .count = world->count, .order = draw_key_order);
    }
}

// A pose of live limbs: the frame of the live limbs before and after an image index. Then comes the share of the way
// from one to the other in 16.16
typedef struct
{
    unsigned int from;
    unsigned int to;
    embed_i32 share;
} DrawPose;

// The pose of the sprite `sprite` at the image index `index` in 16.16. The frame after the last frame is the first
static DrawPose draw_pose(const Reddo2dScene *scene, unsigned int sprite, embed_i32 index)
{
    // a sprite has far fewer than 32768 frames
    const embed_i32 frames = (embed_i32)scene->sprites[sprite].frames;
    const embed_i32 frame = draw_inside(index >> REDDO2D_FIXED_SHIFT, 0, frames - 1);
    const embed_i32 next = ((frame + 1) == frames) ? 0 : (frame + 1);
    // a frame inside the frames of a sprite is above 0
    const unsigned int first = scene->first[sprite];
    return (DrawPose){scene->live_frame[first + (unsigned int)frame], scene->live_frame[first + (unsigned int)next],
                      index & (SCENE_WHOLE - 1)};
}

// The value `at` of the joint `slot` of `live` in the pose `pose`, the share of the way between its two frames. The
// values 0 to 5 are the matrix, and the value 6 is the scale of the pen
static embed_i32 draw_joint_value(const Reddo2dLive *live, const DrawPose *pose, unsigned int slot, unsigned int at)
{
    const Reddo2dLiveJoint *const from = &live->joints[((size_t)pose->from * live->slots) + slot];
    const Reddo2dLiveJoint *const to = &live->joints[((size_t)pose->to * live->slots) + slot];
    const embed_i32 one = (at < 6u) ? from->matrix[at] : from->pen;
    const embed_i32 other = (at < 6u) ? to->matrix[at] : to->pen;
    return scene_between(one, other, pose->share);
}

// the channel at `shift` of two colors multiplied by their alpha, multiplied together and rounded as the compositor
// rounds it
static embed_u32 draw_channel(embed_u32 one, embed_u32 other, unsigned int shift)
{
    const embed_u32 product = (((one >> shift) & 0xffu) * ((other >> shift) & 0xffu)) + 128u;
    return ((product + (product >> 8u)) >> 8u) << shift;
}

// two colors multiplied by their alpha, multiplied together on each channel
static embed_u32 draw_product(embed_u32 one, embed_u32 other)
{
    return draw_channel(one, other, 0u) | draw_channel(one, other, 8u) | draw_channel(one, other, 16u) |
           draw_channel(one, other, 24u);
}

// A live instance. It holds its place in the view in 16.16, the sign of each of its image scales, its tint and its role
// in the shadows. Then come its live limbs, and its pose before the step and after it. Then come the pose that its
// blend starts from, and the share of the way from it in 16.16, the whole share where no blend runs. Last is its
// ragdoll, NULL for none
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    embed_i32 across;
    embed_i32 down;
    embed_u32 light;
    DrawRole role;
    const Reddo2dLive *live;
    DrawPose before;
    DrawPose after;
    DrawPose start;
    embed_i32 blend;
    const PhysicsRagdoll *ragdoll;
} DrawLive;

// The body of a joint in a ragdoll. It holds the place of the origin of its bone in the view in 16.16. It also holds
// the turn from the bone of the pose to the bone of the ragdoll. `held` is 0 where the joint has no body
typedef struct
{
    embed_i32 x;
    embed_i32 y;
    float cosine;
    float sine;
    int held;
} DrawBody;

// The place of the point `point` of `ragdoll` the share of the way between the two steps. The answer is across where
// `down` is 0, else down
static embed_i32 draw_point(const SceneDraw *draw, const PhysicsRagdoll *ragdoll, unsigned int point, int down)
{
    const embed_i32 *const before = down ? ragdoll->y_previous : ragdoll->x_previous;
    const embed_i32 *const after = down ? ragdoll->y : ragdoll->x;
    return scene_between(before[point], after[point], draw->alpha) - (down ? draw->view_y : draw->view_x);
}

// The place of the point `point` in the pose that the capsules draw, from the root of the frame and mirrored by the
// instance. It takes the share of the way between the two steps. Then it takes the share of the blend from its start,
// as the matrices of draw_joint take them. The answer is across where `down` is 0, else down
static embed_i32 draw_pose_point(const SceneDraw *draw, const DrawLive *instance, unsigned int point, unsigned int down)
{
    const Reddo2dLive *const live = instance->live;
    const DrawPose *const poses[3] = {&instance->start, &instance->before, &instance->after};
    embed_i32 place[3] = {0, 0, 0};
    for (unsigned int pose = 0u; pose < 3u; pose += 1u)
    {
        const size_t at = ((size_t)point * 2u) + down;
        const embed_i32 from = live->targets[((size_t)poses[pose]->from * REDDO2D_LIVE_POINTS * 2u) + at];
        const embed_i32 to = live->targets[((size_t)poses[pose]->to * REDDO2D_LIVE_POINTS * 2u) + at];
        place[pose] = scene_between(from, to, poses[pose]->share);
    }
    const embed_i32 sign = (down != 0u) ? instance->down : instance->across;
    return sign * scene_between(place[0], scene_between(place[1], place[2], draw->alpha), instance->blend);
}

// The body of the joint `slot` of a live instance. The turn takes the bone from its origin to its end in the pose
// that its capsules draw onto the same bone in the ragdoll. A reach moves the targets of the ragdoll and not that
// pose, and so the turn holds the turn of the reach too. A body with no end does not turn
static DrawBody draw_body(const SceneDraw *draw, const DrawLive *instance, unsigned int slot)
{
    const PhysicsRagdoll *const ragdoll = instance->ragdoll;
    const Reddo2dLiveBody body = instance->live->bodies[slot];
    if ((ragdoll == NULL) || (body.origin >= ragdoll->count))
    {
        return (DrawBody){0, 0, 1.0f, 0.0f, 0};
    }
    const embed_i32 x = draw_point(draw, ragdoll, body.origin, 0);
    const embed_i32 y = draw_point(draw, ragdoll, body.origin, 1);
    const int ends = body.tip < ragdoll->count;
    const unsigned int tip = ends ? body.tip : body.origin;
    // a bone of a ragdoll lies inside 32767 pixels, which a float holds close enough for its turn
    const float aimed_x =
        (float)(draw_pose_point(draw, instance, tip, 0u) - draw_pose_point(draw, instance, body.origin, 0u));
    const float aimed_y =
        (float)(draw_pose_point(draw, instance, tip, 1u) - draw_pose_point(draw, instance, body.origin, 1u));
    const float held_x = (float)(draw_point(draw, ragdoll, tip, 0) - x);
    const float held_y = (float)(draw_point(draw, ragdoll, tip, 1) - y);
    const float lengths =
        arith_root_f32(((aimed_x * aimed_x) + (aimed_y * aimed_y)) * ((held_x * held_x) + (held_y * held_y)));
    const int turns = ends && (lengths > 0.0f);
    return (DrawBody){x, y, turns ? (((aimed_x * held_x) + (aimed_y * held_y)) / lengths) : 1.0f,
                      turns ? (((aimed_x * held_y) - (aimed_y * held_x)) / lengths) : 0.0f, 1};
}

// The capsules of the joint `slot` of a live instance. Its matrix is the share of the way between the two steps, and
// then the share of the blend from the start of the blend
static void draw_joint(SceneDraw *draw, const DrawLive *instance, unsigned int slot, const Reddo2dLiveJoint *joint)
{
    embed_i32 value[7];
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        const embed_i32 target =
            scene_between(draw_joint_value(instance->live, &instance->before, slot, at),
                          draw_joint_value(instance->live, &instance->after, slot, at), draw->alpha);
        value[at] =
            scene_between(draw_joint_value(instance->live, &instance->start, slot, at), target, instance->blend);
    }
    const embed_u32 light = draw_product(joint->light, instance->light);
    const DrawBody body = draw_body(draw, instance, slot);
    for (unsigned int at = joint->first; at < (joint->first + joint->count); at += 1u)
    {
        const Reddo2dLiveCapsule *const capsule = &instance->live->capsules[at];
        embed_i32 end[4];
        for (unsigned int point = 0u; point < 2u; point += 1u)
        {
            const embed_i64 x = (point == 0u) ? capsule->x0 : capsule->x1;
            const embed_i64 y = (point == 0u) ? capsule->y0 : capsule->y1;
            // a place of a limb lies inside 32767 units of the skeleton, and its matrix holds small scales
            const embed_i32 bone_x = instance->across * (embed_i32)(((value[0] * x) + (value[1] * y)) / SCENE_WHOLE);
            const embed_i32 bone_y = instance->down * (embed_i32)(((value[2] * x) + (value[3] * y)) / SCENE_WHOLE);
            // a turned place of a limb stays inside 32767 pixels, and its float holds it close enough to draw
            const embed_i32 turned_x = (embed_i32)((body.cosine * (float)bone_x) - (body.sine * (float)bone_y));
            const embed_i32 turned_y = (embed_i32)((body.sine * (float)bone_x) + (body.cosine * (float)bone_y));
            end[2u * point] = body.held ? (body.x + turned_x) : (instance->x + bone_x + (instance->across * value[4]));
            end[(2u * point) + 1u] =
                body.held ? (body.y + turned_y) : (instance->y + bone_y + (instance->down * value[5]));
        }
        // a radius of a limb times its pen and the scale of the window stays inside 32767 pixels
        const embed_i32 radius = (embed_i32)(((embed_i64)capsule->radius * value[6]) / SCENE_WHOLE) * draw->scale;
        const int recorded = EMBED_CALL(
            compositor_compositor_record.capsule, CompositorCapsuleCfg, .compositor = draw->compositor,
            .surface = draw->surface, .layer = REDDO2D_LAYER_INSTANCES, .x0 = draw_scaled(draw, end[0], 0),
            .y0 = draw_scaled(draw, end[1], 0), .x1 = draw_scaled(draw, end[2], 0), .y1 = draw_scaled(draw, end[3], 0),
            .radius = radius, .color = draw_product(capsule->color, light), .shadow = instance->role.shadow,
            .cutoff = instance->role.cutoff, .caster_layers = instance->role.caster_layers);
        draw->refused += recorded ? 0u : 1u;
    }
}

// The live limbs of the instance at `row` with the sprite `sprite`, in the draw order of its pose. The pose of each
// step is the share of the way between two frames by its image index. The draw then takes the share `alpha` of the
// way from the pose before the step to the pose after it. A sprite before the step with other limbs takes the pose
// after.
//
// A blend after a change of the sprite goes from the pose where it starts to that pose, over REDDO2D_BLEND_TICKS steps.
// Its share grows by the share `alpha` inside a step too. A blend from a sprite with other limbs does not run
static void draw_live(SceneDraw *draw, unsigned int row, unsigned int sprite, embed_i32 x, embed_i32 y, embed_u32 light,
                      DrawRole role)
{
    const Reddo2dWorld *const world = draw->world;
    const Reddo2dScene *const scene = draw->scene;
    const unsigned int before = world->sprite_previous[row];
    const unsigned int start = world->blend_sprite[row];
    const embed_i32 left = world->blend_ticks[row];
    const int same = (before < scene->sprites_count) && (scene->live[before] == scene->live[sprite]);
    const int blends = (left > 0) && (start < scene->sprites_count) && (scene->live[start] == scene->live[sprite]);
    const unsigned int held = world->ragdoll[row];
    const DrawPose after = draw_pose(scene, sprite, world->image_index[row]);
    const DrawLive instance = {
        x,
        y,
        (world->image_xscale[row] < 0) ? -1 : 1,
        (world->image_yscale[row] < 0) ? -1 : 1,
        light,
        role,
        scene->live[sprite],
        same ? draw_pose(scene, before, world->image_index_previous[row]) : after,
        after,
        blends ? draw_pose(scene, start, world->blend_index[row]) : after,
        blends ? ((((REDDO2D_BLEND_TICKS - left) * SCENE_WHOLE) + draw->alpha) / REDDO2D_BLEND_TICKS) : SCENE_WHOLE,
        ((held != REDDO2D_NONE) && (world->ragdoll_live[held] == scene->live[sprite])) ? &world->ragdolls[held] : NULL,
    };
    const Reddo2dLive *const live = instance.live;
    const unsigned char *const order = &live->order[(size_t)instance.after.from * live->slots];
    for (unsigned int place = 0u; place < live->slots; place += 1u)
    {
        const Reddo2dLiveJoint *const joint = &live->joints[((size_t)instance.after.from * live->slots) + order[place]];
        if (joint->count != 0u)
        {
            draw_joint(draw, &instance, order[place], joint);
        }
    }
}

// each instance that is in the world, draws, and has a sprite, at its frame, in the order of the draw
static void draw_instances(SceneDraw *draw)
{
    const Reddo2dWorld *const world = draw->world;
    const Reddo2dScene *const scene = draw->scene;
    draw_ordered(draw);
    for (unsigned int at = 0u; at < world->count; at += 1u)
    {
        // the low word of a key is its row
        const unsigned int row = (unsigned int)(scene->order[at] & 0xffffffffu);
        const unsigned int sprite = world->sprite[row];
        const unsigned int shown = REDDO2D_ALIVE | REDDO2D_VISIBLE;
        if (((world->flags[row] & shown) != shown) || (sprite == REDDO2D_NONE))
        {
            continue;
        }
        const Reddo2dObject *const object = &world->game->objects[world->object[row]];
        const embed_i32 blend = object->value[REDDO2D_OBJECT_IMAGE_BLEND];
        const DrawRole role = draw_role(object);
        const embed_i32 x = scene_between(world->xprevious[row], world->x[row], draw->alpha) - draw->view_x;
        const embed_i32 y = scene_between(world->yprevious[row], world->y[row], draw->alpha) - draw->view_y;
        if (scene->live[sprite] != NULL)
        {
            draw_live(draw, row, sprite, x, y, draw_tinted(world->image_alpha[row], blend), role);
            continue;
        }
        // a sprite has far fewer than 32768 frames
        const embed_i32 last = (embed_i32)scene->sprites[sprite].frames - 1;
        const embed_i32 index = draw_inside(world->image_index[row] >> REDDO2D_FIXED_SHIFT, 0, last);
        const Reddo2dSceneFrame *const frame = &scene->drawn_frames[scene->first[sprite] + (unsigned int)index];
        const int across = world->image_xscale[row] < 0;
        const int down = world->image_yscale[row] < 0;
        // the size of a frame lies inside its page
        const embed_i32 left = across ? -(frame->left + (embed_i32)frame->width) : frame->left;
        const embed_i32 top = down ? -(frame->top + (embed_i32)frame->height) : frame->top;
        const embed_u32 flip = (across ? COMPOSITOR_FLIP_ACROSS : 0u) | (down ? COMPOSITOR_FLIP_DOWN : 0u);
        draw_region(draw, REDDO2D_LAYER_INSTANCES, x, y, left, top, frame, draw_tinted(world->image_alpha[row], blend),
                    flip, role);
    }
}

unsigned int reddo2d_scene_drawn(const Reddo2dSceneCfg *args)
{
    const Reddo2dWorld *const world = args->world_read;
    const embed_i32 alpha = draw_inside(args->alpha, 0, SCENE_WHOLE);
    SceneDraw draw = {args->scene, world, args->compositor, args->surface,
                      scene_between(world->view_xprevious, world->view_x, alpha),
                      scene_between(world->view_yprevious, world->view_y, alpha), alpha,
                      // the scale of a window is a small whole number
                      (args->scene->drawn_scale == 0u) ? 1 : (embed_i32)args->scene->drawn_scale, 0u, 0u};
    const SceneView view = {draw.scene,  draw.world,  draw.compositor, draw.surface,
                            draw.view_x, draw.view_y, draw.alpha,      draw.scale};
    draw.refused += scene_lamps_set(&view, &draw.lit);
    for (embed_u32 layer = REDDO2D_LAYER_FAR; layer <= REDDO2D_LAYER_FRONT; layer += 1u)
    {
        EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = args->compositor,
                   .surface = args->surface, .layer = layer);
    }
    const unsigned int room = world->room;
    const Reddo2dMap *const map = ((room != REDDO2D_NONE) && (world->maps != NULL)) ? world->maps[room] : NULL;
    for (unsigned int at = 0u; (map != NULL) && (at < map->layers_count); at += 1u)
    {
        const unsigned int kind = map->layers[at].kind;
        if ((map->layers[at].visible != 0u) && (kind == REDDO2D_MAP_TILE_LAYER))
        {
            draw_tiles(&draw, map, room, at);
        }
        if ((map->layers[at].visible != 0u) && (kind == REDDO2D_MAP_IMAGE_LAYER))
        {
            draw_picture(&draw, map, room, at);
        }
    }
    draw_instances(&draw);
    for (embed_u32 layer = REDDO2D_LAYER_FAR; layer <= REDDO2D_LAYER_FRONT; layer += 1u)
    {
        (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = args->compositor,
                         .surface = args->surface, .layer = layer);
    }
    return draw.refused;
}
