// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_draw.c: the draw of a world through the compositor. A layer of tiles records the tiles in the view alone, line
// after line of the grid of its map (map_grid.h). The parallax of the layer moves it by a share of the view. The
// `tilemap` of the layer gives the order of the walk, the anchor, the light, the bounds and the rate of its tiles.
//
// The instances draw in the order of their depth, the deepest first, and in the order of their rows inside one depth.
// The draw sorts them only where that order changes.
//
// Each place of the view goes to the pixels of the window times the drawn scale of the scene. Each frame is a drawn
// frame at that scale. An instance with a turn, or with a scale other than 1 and -1, draws its frame through its
// matrix. So does an instance whose page keeps its own size in a larger window. A sprite of live limbs draws a capsule
// for each stroke instead, at the joints of its pose (scene_live.c). The texts of the GUI draw over the window apart
// from the view (scene_gui.c).
//
// The lamps of the game come first (scene_light.c). A region on a layer that a lamp lights reads the normal map and
// the mask of its image, where the play read them
#include "map_grid.h"
#include "memoria_operor/memoria_operor.h"
#include "scene_internal.h"

// the reach of a place of the window in pixels, past which a command draws nothing that a window shows
#define DRAW_REACH 30000

// The compositor takes a capsule whose box has sides of 32767 pixels at most. This reach in 16.16 is half of such a
// side, without the half pixel at the edge. The bound of the line of a capsule is this reach less its radius
#define DRAW_CAPSULE_REACH ((16383LL * SCENE_WHOLE) - (SCENE_WHOLE / 2))

// the most of a place of a capsule in 16.16, past which the compositor refuses it
#define DRAW_CAPSULE_MOST (32767LL * SCENE_WHOLE)

// A draw. It holds the scene, the world, the surface of the compositor and the view in 16.16. Then it holds the
// share of the way between the two steps and the scale of the drawn frames. Then it holds the count of the commands
// that the compositor refused. Then come the bits of the layers that a lamp lights. Last are the size of the view and
// the place of the view of the world, in 16.16, and what an editor hides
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
    embed_i32 width;
    embed_i32 height;
    embed_i32 own_x;
    embed_i32 own_y;
    const Reddo2dSceneHidden *hidden;
} SceneDraw;

// The commands that the layer `layer` of the draw holds so far. A command outside the surface goes on no layer, and
// thus the count grows where a thing shows
static embed_u32 draw_recorded(const SceneDraw *draw, embed_u32 layer)
{
    return draw->compositor->surface[draw->surface].layer[layer].recorded_count;
}

// The sprite `sprite` marked as shown, with its atlas. The frames at the scale 1 name the page of a file, whose image
// holds the place of its atlas
static void draw_marked(Reddo2dScene *scene, unsigned int sprite)
{
    const Reddo2dSceneFrame *const frame = &scene->frames[scene->first[sprite]];
    const unsigned int file = scene->images[frame->image].file;
    scene->sprites_shown[sprite / 32u] |= 1u << (sprite % 32u);
    scene->atlases_shown[file / 32u] |= 1u << (file % 32u);
}

// How many of `count` places lie at `last` or before it. The places start at 0, each `pitch` after the one before it,
// with `pitch` above 0
static embed_i32 draw_places(embed_i64 last, embed_i32 pitch, embed_i32 count)
{
    const embed_i64 places = (last < 0) ? 0 : ((last / pitch) + 1);
    // a count holds in 32 bits, and the answer is no more than the count
    return (embed_i32)((places > count) ? count : places);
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

// the light of a layer: its tint at its opacity, with the alpha of the tint in that opacity
static embed_u32 draw_layer_light(const Reddo2dMapLayer *layer)
{
    // an opacity of 65536 at most times an alpha of 255, over 255, holds in 32 bits
    const embed_i32 opacity = (embed_i32)(((embed_i64)layer->opacity * (layer->tint >> 24u)) / 255);
    // the bits of a color go as they are
    return draw_tinted(opacity, (embed_i32)(layer->tint & 0x00ffffffu));
}

// The place `place` of the view in 16.16 as a place of the window: times the scale, then moved by `pixels` pixels of
// the window. It stays inside DRAW_REACH pixels, as a place past it draws nothing that a window shows
static embed_i32 draw_scaled(const SceneDraw *draw, embed_i64 place, embed_i32 pixels)
{
    const embed_i64 scaled = (place * draw->scale) + ((embed_i64)pixels * SCENE_WHOLE);
    const embed_i64 reach = (embed_i64)DRAW_REACH * SCENE_WHOLE;
    const embed_i64 kept = (scaled < -reach) ? -reach : ((scaled > reach) ? reach : scaled);
    // a place inside DRAW_REACH pixels holds in 16.16
    return (embed_i32)kept;
}

// The role of a region or a capsule in the shadows, a code of COMPOSITOR_SHADOW_*. Then the alpha cutoff of its
// stencil as a byte, and the bits of the layers that it shadows as the renderer of a caster. Last come the bits of its
// rendering layers, and 1 where it is unlit
typedef struct
{
    embed_u32 shadow;
    embed_u32 cutoff;
    embed_u32 caster_layers;
    embed_u32 rendering;
    int unlit;
} DrawRole;

// The role in the shadows of a region or a capsule of an instance of `object`. The renderer of a caster whose casting
// option has self shadows takes COMPOSITOR_SHADOW_SELF. The renderer of another caster takes
// COMPOSITOR_SHADOW_UNSHADOWED, and any other renderer takes the shadow. The renderer of a caster takes the alpha
// cutoff and the caster layers of its object. A pixel at or above the cutoff marks the stencil, as Unity's test keeps
// it, and so the cutoff in a byte rounds up. The region takes the rendering layers and the material of its object
static DrawRole draw_role(const Reddo2dObject *object)
{
    const embed_i32 *const value = object->value;
    // a code of a table is a small whole number, 0 or more
    const embed_u32 caster = (embed_u32)(value[REDDO2D_OBJECT_SHADOW_CASTER] >> REDDO2D_FIXED_SHIFT);
    const embed_u32 casting = (embed_u32)(value[REDDO2D_OBJECT_CASTING_OPTION] >> REDDO2D_FIXED_SHIFT);
    const int self = (casting == REDDO2D_CASTING_SELF) || (casting == REDDO2D_CASTING_CAST_AND_SELF);
    const embed_u32 renderer = self ? COMPOSITOR_SHADOW_SELF : COMPOSITOR_SHADOW_UNSHADOWED;
    const embed_u32 material = (embed_u32)(value[REDDO2D_OBJECT_MATERIAL] >> REDDO2D_FIXED_SHIFT);
    return (DrawRole){(caster == REDDO2D_CASTER_NONE) ? COMPOSITOR_SHADOW_TAKES : renderer, scene_cutoff(object),
                      object->caster_layers, object->rendering, material == REDDO2D_MATERIAL_UNLIT};
}

// The handle of the companion `kind` that the scene names for the image `image`. It is REDDO2D_NONE where the scene
// names none, or where the compositor has no pixels for it
static unsigned int draw_companion(const SceneDraw *draw, unsigned int kind, unsigned int image)
{
    const unsigned int companion = draw->scene->companion[kind][image];
    const int there = (companion != REDDO2D_NONE) && (draw->compositor->image[companion].pixels != EMBED_NULL);
    return there ? companion : REDDO2D_NONE;
}

// The rectangle of the image of `frame` from its source, at the place x, y of the view in 16.16 moved by `left`, `top`
// pixels of the window. On a layer that a lamp lights, the region reads the normal map and the mask that the scene
// names for its image. It reads each where the compositor holds its pixels. An unlit region reads neither. The region
// has the role `role` in the shadows
static void draw_region(SceneDraw *draw, embed_u32 layer, embed_i64 x, embed_i64 y, embed_i32 left, embed_i32 top,
                        const Reddo2dSceneFrame *frame, embed_u32 light, embed_u32 flip, DrawRole role)
{
    const int lit = (((draw->lit >> layer) & 1u) != 0u) && !role.unlit;
    const embed_u32 normals = lit ? draw_companion(draw, REDDO2D_COMPANION_NORMALS, frame->image) : REDDO2D_NONE;
    const embed_u32 mask = lit ? draw_companion(draw, REDDO2D_COMPANION_MASK, frame->image) : REDDO2D_NONE;
    const int recorded = EMBED_CALL(
        compositor_compositor_record.region, CompositorRegionCfg, .compositor = draw->compositor,
        .surface = draw->surface, .layer = layer, .x = draw_scaled(draw, x, left), .y = draw_scaled(draw, y, top),
        .image = frame->image, .source_x = frame->source_x, .source_y = frame->source_y, .width = frame->width,
        .height = frame->height, .light = light, .dark = 0u, .mode = COMPOSITOR_NORMAL, .flip = flip,
        .lit = normals != REDDO2D_NONE, .normals = (normals != REDDO2D_NONE) ? normals : 0u,
        .masked = mask != REDDO2D_NONE, .mask = (mask != REDDO2D_NONE) ? mask : 0u, .shadow = role.shadow,
        .cutoff = role.cutoff, .caster_layers = role.caster_layers, .rendering = role.rendering, .unlit = role.unlit);
    draw->refused += recorded ? 0u : 1u;
}

// A part of a frame as a sprite draws it. It holds the place of its top left from the origin of the instance, and the
// pixels of the instance that one texel covers. Then it holds the texels that it covers, and its rectangle on the page
typedef struct
{
    double left;
    double top;
    double step_x;
    double step_y;
    double reach_x;
    double reach_y;
    embed_u32 source_x;
    embed_u32 source_y;
    embed_u32 width;
    embed_u32 height;
} DrawPart;

// The part `part` of `frame` through the matrix `matrix`, at the place x, y of the view in 16.16. The frame is in the
// pixels of the window, and thus the scale of the window goes on the place alone. The sprite reads the normal map and
// the mask as a region does, and the filter of its page. A part with no pixels draws nothing
static void draw_part(SceneDraw *draw, embed_i32 x, embed_i32 y, const float matrix[4], const Reddo2dSceneFrame *frame,
                      const DrawPart *part, embed_u32 light, DrawRole role)
{
    if ((part->width == 0u) || (part->height == 0u))
    {
        return;
    }
    const int lit = (((draw->lit >> REDDO2D_LAYER_INSTANCES) & 1u) != 0u) && !role.unlit;
    const embed_u32 normals = lit ? draw_companion(draw, REDDO2D_COMPANION_NORMALS, frame->image) : REDDO2D_NONE;
    const embed_u32 mask = lit ? draw_companion(draw, REDDO2D_COMPANION_MASK, frame->image) : REDDO2D_NONE;
    // the ways of a pixel of the instance, as the compositor takes them
    const double way[4] = {(double)matrix[0], (double)matrix[1], (double)matrix[2], (double)matrix[3]};
    const double place_x = ((double)x * draw->scale) / SCENE_WHOLE;
    const double place_y = ((double)y * draw->scale) / SCENE_WHOLE;
    const int recorded = EMBED_CALL(
        compositor_compositor_record.sprite, CompositorSpriteCfg, .compositor = draw->compositor,
        .surface = draw->surface, .layer = REDDO2D_LAYER_INSTANCES,
        .x = place_x + (way[0] * part->left) + (way[1] * part->top),
        .y = place_y + (way[2] * part->left) + (way[3] * part->top),
        .matrix = {way[0] * part->step_x, way[1] * part->step_y, way[2] * part->step_x, way[3] * part->step_y},
        .reach_x = part->reach_x, .reach_y = part->reach_y, .image = frame->image, .source_x = part->source_x,
        .source_y = part->source_y, .width = part->width, .height = part->height,
        .filter = draw->scene->image_filter[frame->image], .light = light, .dark = 0u, .mode = COMPOSITOR_NORMAL,
        .lit = normals != REDDO2D_NONE, .normals = (normals != REDDO2D_NONE) ? normals : 0u,
        .masked = mask != REDDO2D_NONE, .mask = (mask != REDDO2D_NONE) ? mask : 0u, .shadow = role.shadow,
        .cutoff = role.cutoff, .caster_layers = role.caster_layers, .rendering = role.rendering, .unlit = role.unlit);
    draw->refused += recorded ? 0u : 1u;
}

// the place `place` of the room in 16.16, at its nearest whole pixel where `game` snaps its sprites, else as it is
static embed_i64 draw_snapped(const Reddo2dGame *game, embed_i64 place)
{
    if (game->grid_snapping != REDDO2D_SNAPPING_PIXEL)
    {
        return place;
    }
    // a place is a sum of a few terms of 32 bits, and thus the product fits 64
    return ((place + (SCENE_WHOLE / 2)) >> REDDO2D_FIXED_SHIFT) * SCENE_WHOLE;
}

// the side in 16.16 of the view of the world between `before` a step and `after` it, up to a whole pixel
static embed_i32 draw_side(embed_i32 before, embed_i32 after, embed_i32 alpha)
{
    // a side is 4096 pixels at most, and thus the sum holds in 32 bits
    const embed_i32 side = scene_between(before, after, alpha) + (SCENE_WHOLE - 1);
    return (side >> REDDO2D_FIXED_SHIFT) * SCENE_WHOLE;
}

// The top left in 16.16 of the layer `at` of `map` in the view of the draw. The view of the world moves it by the share
// that its parallax gives. Its speed moves it by a place between the two steps. Its place in the room then snaps where
// the game snaps. A view of an editor sees it from its own place. An offset has no bound but its 32 bits, and thus the
// sums take 64
static void draw_origin(const SceneDraw *draw, const Reddo2dMap *map, unsigned int at, embed_i64 *x, embed_i64 *y)
{
    const Reddo2dMapLayer *const layer = &map->layers[at];
    const Reddo2dWorld *const world = draw->world;
    const embed_i32 moved_x = scene_between(world->layer_xprevious[at], world->layer_x[at], draw->alpha);
    const embed_i32 moved_y = scene_between(world->layer_yprevious[at], world->layer_y[at], draw->alpha);
    // each term has 32 bits, and thus their sum fits 64
    const embed_i64 place_x = (embed_i64)layer->offset_x + moved_x + draw->own_x;
    const embed_i64 place_y = (embed_i64)layer->offset_y + moved_y + draw->own_y;
    const embed_i64 share_x = ((embed_i64)draw->own_x * layer->parallax_x) / SCENE_WHOLE;
    const embed_i64 share_y = ((embed_i64)draw->own_y * layer->parallax_y) / SCENE_WHOLE;
    *x = draw_snapped(world->game, place_x - share_x) - draw->view_x;
    *y = draw_snapped(world->game, place_y - share_y) - draw->view_y;
}

// The tile that the animation `animation` of `tileset` shows at the time `time` in milliseconds. A frame shows from its
// start to before its end, and a frame with a duration of 0 stays
static unsigned int draw_frame_tile(const Reddo2dMapTileset *tileset, const Reddo2dMapAnimation *animation,
                                    unsigned long long time)
{
    unsigned long long left = (animation->total != 0u) ? (time % animation->total) : time;
    unsigned int at = 0u;
    while (((at + 1u) < animation->count) && (tileset->frames[animation->first + at].duration != 0u) &&
           (left >= tileset->frames[animation->first + at].duration))
    {
        left -= tileset->frames[animation->first + at].duration;
        at += 1u;
    }
    return tileset->frames[animation->first + at].tile;
}

// The draw of a layer of tiles, from its `tilemap` or the defaults. It holds the layer of the compositor and the light
// of the tint. It holds the role of its tiles in the shadows, and the time of its animations in milliseconds. Then come
// the move of each tile from the bottom left of its cell and the reach past a cell on each side, in 16.16. Last, `up`
// is 1 where the walk takes the lower lines first, and `back` is 1 where it takes the right cells of a line first
typedef struct
{
    embed_u32 layer;
    embed_u32 light;
    DrawRole role;
    unsigned long long time;
    embed_i64 move_x;
    embed_i64 move_y;
    embed_i64 reach[REDDO2D_REACH_SIDES];
    int up;
    int back;
} DrawTilemap;

// the anchor of a tile in the middle of its cell, in 16.16
#define DRAW_ANCHOR_MIDDLE (SCENE_WHOLE / 2)

// The sort order of a layer of `map` with no order of its own. An orthogonal map has it at its order in the file, and
// each other map draws from the top left, as Tiled does
static unsigned int draw_file_order(const Reddo2dMap *map)
{
    static const unsigned char orders[4] = {[REDDO2D_MAP_RIGHT_DOWN] = REDDO2D_SORT_TOP_LEFT,
                                            [REDDO2D_MAP_RIGHT_UP] = REDDO2D_SORT_BOTTOM_LEFT,
                                            [REDDO2D_MAP_LEFT_DOWN] = REDDO2D_SORT_TOP_RIGHT,
                                            [REDDO2D_MAP_LEFT_UP] = REDDO2D_SORT_BOTTOM_RIGHT};
    return (map->orientation == REDDO2D_MAP_ORTHOGONAL) ? orders[map->render_order] : REDDO2D_SORT_TOP_LEFT;
}

// The move of the tiles of a `tilemap` with the values `value`, on the grid `form` of `map`. It is the way of their
// anchor from the middle of a cell, and an anchor above the middle moves them up.
//
// Both axes of an isometric or a staggered cell go up. The first one goes to the right, and the second one to the left.
// The axes of a hexagonal cell go by the steps of a column and of a row
static void draw_anchored(DrawTilemap *tiles, const Reddo2dMap *map, const Reddo2dGridForm *form,
                          const embed_i32 *value)
{
    // a difference of two values of 33 bits times a side of 2^28 at most fits 64 bits
    const embed_i64 over_x = (embed_i64)value[REDDO2D_TILEMAP_TILE_ANCHOR_X] - DRAW_ANCHOR_MIDDLE;
    const embed_i64 over_y = (embed_i64)value[REDDO2D_TILEMAP_TILE_ANCHOR_Y] - DRAW_ANCHOR_MIDDLE;
    if ((map->orientation == REDDO2D_MAP_ISOMETRIC) || (map->orientation == REDDO2D_MAP_STAGGERED))
    {
        tiles->move_x = ((over_x - over_y) * form->cut_x) / SCENE_WHOLE;
        tiles->move_y = -((over_x + over_y) * form->cut_y) / SCENE_WHOLE;
        return;
    }
    // a line of a stagger on x has each second column, and two lines make a row
    const int across = (map->orientation == REDDO2D_MAP_HEXAGONAL) && (map->stagger_x != 0u);
    const embed_i32 column = across ? (form->cell_pitch / 2) : form->cell_pitch;
    const embed_i32 row = across ? form->cell_height : form->line_pitch;
    tiles->move_x = (over_x * column) / SCENE_WHOLE;
    tiles->move_y = -(over_y * row) / SCENE_WHOLE;
}

// The reach of the tiles of a `tilemap` with the values `value`, from the reach of its map in `tiles`. The bounds that
// the scene finds go with the move of the anchor. Manual bounds are the pixels of the two keys
static void draw_bounded(DrawTilemap *tiles, const embed_i32 *value)
{
    const int manual =
        value[REDDO2D_TILEMAP_DETECT_CHUNK_CULLING_BOUNDS] == REDDO2D_FIXED(REDDO2D_CHUNK_CULLING_MANUAL);
    const embed_i64 across = value[REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_X];
    const embed_i64 down = value[REDDO2D_TILEMAP_CHUNK_CULLING_BOUNDS_Y];
    const embed_i64 bounds[REDDO2D_REACH_SIDES] = {[REDDO2D_REACH_LEFT] = across,
                                                   [REDDO2D_REACH_RIGHT] = across,
                                                   [REDDO2D_REACH_UP] = down,
                                                   [REDDO2D_REACH_DOWN] = down};
    const embed_i64 moved[REDDO2D_REACH_SIDES] = {
        [REDDO2D_REACH_LEFT] = tiles->reach[REDDO2D_REACH_LEFT] - tiles->move_x,
        [REDDO2D_REACH_RIGHT] = tiles->reach[REDDO2D_REACH_RIGHT] + tiles->move_x,
        [REDDO2D_REACH_UP] = tiles->reach[REDDO2D_REACH_UP] - tiles->move_y,
        [REDDO2D_REACH_DOWN] = tiles->reach[REDDO2D_REACH_DOWN] + tiles->move_y};
    for (unsigned int side = 0u; side < REDDO2D_REACH_SIDES; side += 1u)
    {
        const embed_i64 automatic = (moved[side] > 0) ? moved[side] : 0;
        tiles->reach[side] = manual ? bounds[side] : automatic;
    }
}

// The draw of the layer `at` of `map`, whose grid is `form`. A layer with no `tilemap` takes the reach of its map, the
// order of its file and no move, and it reads no key
static DrawTilemap draw_tilemap(const SceneDraw *draw, const Reddo2dMap *map, const Reddo2dGridForm *form,
                                unsigned int file, unsigned int at)
{
    const Reddo2dScene *const scene = draw->scene;
    const Reddo2dGame *const game = draw->world->game;
    const unsigned int place = scene->layer_tilemap[file][at];
    const Reddo2dTilemap *const tilemap = (place != REDDO2D_NONE) ? &game->tilemaps[place] : EMBED_NULL;
    unsigned int order = draw_file_order(map);
    DrawTilemap tiles = {
        .layer = scene->layer_place[file][at],
        .light = draw_layer_light(&map->layers[at]),
        .role = {COMPOSITOR_SHADOW_TAKES, SCENE_CASTER_CUTOFF, REDDO2D_LAYERS_ALL, REDDO2D_RENDERING_DEFAULT, 0},
        .time = (draw->world->step * 1000ULL) / game->speed};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = tiles.reach, .src = scene->reach[file],
               .bytes = EMBED_SIZEOF(tiles.reach));
    if (tilemap != EMBED_NULL)
    {
        const embed_i32 *const value = tilemap->value;
        const int ordered = ((tilemap->given >> REDDO2D_TILEMAP_SORT_ORDER) & 1u) != 0u;
        // a code of a table is a small whole number, 0 or more
        order = ordered ? (unsigned int)(value[REDDO2D_TILEMAP_SORT_ORDER] >> REDDO2D_FIXED_SHIFT) : order;
        tiles.role.rendering = tilemap->rendering;
        tiles.role.unlit = value[REDDO2D_TILEMAP_MATERIAL] == REDDO2D_FIXED(REDDO2D_MATERIAL_UNLIT);
        // The rate is 0 or more. The product of the whole time and a rate of 31 bits can pass 64 bits. Thus the high
        // part and the low part of the time multiply apart
        const unsigned long long rate = (unsigned long long)value[REDDO2D_TILEMAP_ANIMATION_FRAME_RATE];
        tiles.time = ((tiles.time >> 16u) * rate) + (((tiles.time & 0xffffULL) * rate) >> 16u);
        draw_anchored(&tiles, map, form, value);
        draw_bounded(&tiles, value);
    }
    tiles.up = (order == REDDO2D_SORT_BOTTOM_LEFT) || (order == REDDO2D_SORT_BOTTOM_RIGHT);
    tiles.back = (order == REDDO2D_SORT_BOTTOM_RIGHT) || (order == REDDO2D_SORT_TOP_RIGHT);
    return tiles;
}

// The tile of the gid `raw` of `map`, with its flips, as the draw `tiles` of its layer gives it. Its bottom left is at
// `x`, `bottom` in 16.16, and the offset of its tileset moves it from there. A tile taller than the cell grows up from
// the bottom of the cell, as Tiled draws it. A tile that turns across its diagonal is as high as it was wide, and its
// bottom stays at that place.
//
// A tile with the flag `shadow` is the renderer of a caster with no self shadows, at the cutoff of Unity, on each
// layer. A gid that no tileset of the map takes has no picture, and it draws nothing. An animated tile draws the tile
// of its frame at the time of its layer, with the flips and the flags of the gid
static void draw_tile(SceneDraw *draw, const Reddo2dMap *map, unsigned int file, embed_u32 raw, embed_i64 x,
                      embed_i64 bottom, const DrawTilemap *tiles)
{
    const unsigned int gid = raw & REDDO2D_MAP_GID;
    const unsigned int at = EMBED_CALL(reddo2d_map.tileset, Reddo2dMapCfg, .map_read = map, .gid = gid);
    if (at == REDDO2D_NONE)
    {
        return;
    }
    const embed_u32 bits = map->gid_bits[(gid < map->gid_end) ? gid : 0u];
    DrawRole role = tiles->role;
    role.shadow =
        ((bits & draw->scene->shadow_bit[file]) != 0u) ? COMPOSITOR_SHADOW_UNSHADOWED : COMPOSITOR_SHADOW_TAKES;
    const Reddo2dMapTileset *const tileset = &map->tilesets[at];
    // the finish gives each gid of a tileset its place in the table
    const embed_u32 animated = map->gid_animation[gid];
    const unsigned int local = (animated != 0u)
                                   ? draw_frame_tile(tileset, &tileset->animations[animated - 1u], tiles->time)
                                   : (gid - tileset->first_gid);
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
    const int diagonal = (raw & REDDO2D_MAP_FLIP_DIAGONAL) != 0u;
    const embed_u32 flip = (((raw & REDDO2D_MAP_FLIP_ACROSS) != 0u) ? COMPOSITOR_FLIP_ACROSS : 0u) |
                           (((raw & REDDO2D_MAP_FLIP_DOWN) != 0u) ? COMPOSITOR_FLIP_DOWN : 0u) |
                           (diagonal ? COMPOSITOR_FLIP_DIAGONAL : 0u);
    // the tiles of a tileset are inside 32767 pixels
    const embed_i32 high = (embed_i32)(diagonal ? tileset->tile_width : tileset->tile_height);
    draw_region(draw, tiles->layer, x + tileset->offset_x, (bottom + tileset->offset_y) - REDDO2D_FIXED(high), 0, 0,
                &frame, tiles->light, flip, role);
}

// The tiles of the layer `at` of `map` that the view shows, line after line of its grid, in the order of the layer. A
// cell outside the view counts where the reach of the layer can bring its tile into the view. The scene counts the
// layer where one of its tiles shows
static void draw_tiles(SceneDraw *draw, const Reddo2dMap *map, unsigned int file, unsigned int at)
{
    const Reddo2dMapLayer *const layer = &map->layers[at];
    Reddo2dGridForm form;
    EMBED_CALL(reddo2d_grid.formed, Reddo2dGridCfg, .map_read = map, .form_out = &form);
    const DrawTilemap tiles = draw_tilemap(draw, map, &form, file, at);
    const embed_u32 before = draw_recorded(draw, tiles.layer);
    const embed_i64 *const reach = tiles.reach;
    embed_i64 origin_x = 0;
    embed_i64 origin_y = 0;
    draw_origin(draw, map, at, &origin_x, &origin_y);
    // The last place of a line whose tiles all end above the view, and of one whose tiles start inside it. A map has
    // 2^20 cells at most, and thus an int holds the count of its lines
    const embed_i64 above = -origin_y - form.cell_height - reach[REDDO2D_REACH_DOWN];
    const embed_i64 below = ((embed_i64)draw->height - 1 - origin_y) + reach[REDDO2D_REACH_UP];
    const embed_i32 first = draw_places(above, form.line_pitch, (embed_i32)form.lines);
    const embed_i32 last = draw_places(below, form.line_pitch, (embed_i32)form.lines);
    for (embed_i32 turn = 0; turn < (last - first); turn += 1)
    {
        const embed_i32 line = tiles.up ? (last - 1 - turn) : (first + turn);
        Reddo2dGridLine row;
        // a line of the grid, as the count of the lines is the most of `last`
        EMBED_CALL(reddo2d_grid.line, Reddo2dGridCfg, .map_read = map, .form_read = &form, .line = (unsigned int)line,
                   .line_out = &row);
        const embed_i64 left = origin_x + row.x;
        const embed_i64 bottom = origin_y + row.y + form.cell_height + tiles.move_y;
        const embed_i64 before = -left - form.cell_width - reach[REDDO2D_REACH_RIGHT];
        const embed_i64 inside = ((embed_i64)draw->width - 1 - left) + reach[REDDO2D_REACH_LEFT];
        // a line has 65535 cells at most, which an int holds
        const embed_i32 from = draw_places(before, form.cell_pitch, (embed_i32)row.count);
        const embed_i32 to = draw_places(inside, form.cell_pitch, (embed_i32)row.count);
        const embed_i64 start = left + tiles.move_x;
        for (embed_i32 way = 0; way < (to - from); way += 1)
        {
            const embed_i32 cell = tiles.back ? (to - 1 - way) : (from + way);
            // a place inside the gids of the layer, which the grid gives
            const embed_u32 raw = map->gids[layer->first + (unsigned int)((embed_i32)row.first + (cell * row.step))];
            if ((raw & REDDO2D_MAP_GID) != 0u)
            {
                draw_tile(draw, map, file, raw, start + ((embed_i64)cell * form.cell_pitch), bottom, &tiles);
            }
        }
    }
    draw->scene->tilemaps_shown += (draw_recorded(draw, tiles.layer) > before) ? 1u : 0u;
}

// the image of the image layer `at` of `map`, whole, at the origin of the layer
static void draw_picture(SceneDraw *draw, const Reddo2dMap *map, unsigned int file, unsigned int at)
{
    const Reddo2dMapLayer *const layer = &map->layers[at];
    const unsigned int image = draw->scene->layer_image[file][at];
    const CompositorImage *const held = &draw->compositor->image[image];
    const Reddo2dSceneFrame frame = {image, 0u, 0u, held->width, held->height, 0, 0};
    embed_i64 origin_x = 0;
    embed_i64 origin_y = 0;
    draw_origin(draw, map, at, &origin_x, &origin_y);
    draw_region(draw, draw->scene->layer_place[file][at], origin_x, origin_y, 0, 0, &frame, draw_layer_light(layer), 0u,
                (DrawRole){COMPOSITOR_SHADOW_TAKES, 0u, 0u, REDDO2D_RENDERING_DEFAULT, 0});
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
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = order, .bytes = EMBED_SIZEOF(embed_u64),
                         .scratch = draw->scene->order_spare, .count = world->count, .order = draw_key_order);
    }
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

// The draw of the capsules of a live instance. It holds the draw, the light of the tint of the instance, and its role
// in the shadows
typedef struct
{
    SceneDraw *draw;
    embed_u32 light;
    DrawRole role;
} DrawLive;

// `value` kept inside DRAW_CAPSULE_MOST
static embed_i32 draw_capsule_kept(embed_i64 value)
{
    const embed_i64 raised = (value < -DRAW_CAPSULE_MOST) ? -DRAW_CAPSULE_MOST : value;
    // a value inside 32767 pixels holds in 16.16
    return (embed_i32)((raised > DRAW_CAPSULE_MOST) ? DRAW_CAPSULE_MOST : raised);
}

// The capsule `capsule` of a live instance recorded, in the color of the capsule times the light of its joint and of
// the instance. The radius takes the scale of the window. A line that goes far past the window gives its part near the
// window, and a line with no such part gives nothing
static void draw_capsule(void *context, const SceneCapsule *capsule)
{
    const DrawLive *const live = context;
    SceneDraw *const draw = live->draw;
    const CompositorSurface *const surface = &draw->compositor->surface[draw->surface];
    const embed_i64 side = (surface->width > surface->height) ? surface->width : surface->height;
    // a place has 32 bits and a scale is a small count. Thus each product fits 64 bits
    const embed_i64 radius = (embed_i64)capsule->radius * draw->scale;
    const embed_i64 bound = DRAW_CAPSULE_REACH - radius;
    embed_i64 end[4] = {(embed_i64)capsule->x0 * draw->scale, (embed_i64)capsule->y0 * draw->scale,
                        (embed_i64)capsule->x1 * draw->scale, (embed_i64)capsule->y1 * draw->scale};
    // A part of the line past the radius and a pixel from the window shows nothing. Where the bound is nearer than
    // that, the line goes whole to the compositor, which refuses one too long
    const int cuts = bound >= (((side + 1) * SCENE_WHOLE) + radius);
    if (cuts && !scene_line_cut(end, bound))
    {
        return;
    }
    const embed_u32 light = draw_product(capsule->light, live->light);
    const int recorded =
        EMBED_CALL(compositor_compositor_record.capsule, CompositorCapsuleCfg, .compositor = draw->compositor,
                   .surface = draw->surface, .layer = REDDO2D_LAYER_INSTANCES, .x0 = draw_capsule_kept(end[0]),
                   .y0 = draw_capsule_kept(end[1]), .x1 = draw_capsule_kept(end[2]), .y1 = draw_capsule_kept(end[3]),
                   .radius = draw_capsule_kept(radius), .color = draw_product(capsule->color, light),
                   .shadow = live->role.shadow, .cutoff = live->role.cutoff, .caster_layers = live->role.caster_layers,
                   .rendering = live->role.rendering, .unlit = live->role.unlit);
    draw->refused += recorded ? 0u : 1u;
}

// The live limbs of the instance at `row` with the sprite `sprite`, at `x`, `y` of the view, in the draw order of its
// pose (scene_live.c)
static void draw_live(SceneDraw *draw, unsigned int row, unsigned int sprite, embed_i32 x, embed_i32 y, embed_u32 light,
                      DrawRole role)
{
    const SceneView view = {draw->scene,  draw->world, draw->compositor, draw->surface, draw->view_x,
                            draw->view_y, draw->alpha, draw->scale,      EMBED_NULL,    EMBED_NULL};
    const SceneLive instance = scene_live_made(&view, row, sprite, x, y);
    DrawLive live = {draw, light, role};
    scene_live_walked(&view, &instance, draw_capsule, &live);
}

// The instance at the row `row` with the sprite `sprite`, at its frame and its place between the two steps. That place
// snaps where the game snaps
static void draw_instance(SceneDraw *draw, unsigned int row, unsigned int sprite)
{
    const Reddo2dWorld *const world = draw->world;
    const Reddo2dScene *const scene = draw->scene;
    const Reddo2dObject *const object = &world->game->objects[world->object[row]];
    const embed_i32 blend = object->value[REDDO2D_OBJECT_IMAGE_BLEND];
    const DrawRole role = draw_role(object);
    const embed_i64 place_x = scene_between(world->xprevious[row], world->x[row], draw->alpha);
    const embed_i64 place_y = scene_between(world->yprevious[row], world->y[row], draw->alpha);
    const embed_i32 x = scene_seen(draw_snapped(world->game, place_x), draw->view_x);
    const embed_i32 y = scene_seen(draw_snapped(world->game, place_y), draw->view_y);
    if (scene->live[sprite] != EMBED_NULL)
    {
        draw_live(draw, row, sprite, x, y, draw_tinted(world->image_alpha[row], blend), role);
        return;
    }
    // a sprite has far fewer than 32768 frames
    const embed_i32 last = (embed_i32)scene->sprites[sprite].frames - 1;
    const embed_i32 index = draw_inside(world->image_index[row] >> REDDO2D_FIXED_SHIFT, 0, last);
    const Reddo2dSceneFrame *const frame = &scene->drawn_frames[scene->first[sprite] + (unsigned int)index];
    const embed_u32 light = draw_tinted(world->image_alpha[row], blend);
    const unsigned int step = scene->image_step[frame->image];
    if ((step != 1u) || !scene_plain(world, row))
    {
        float matrix[4];
        scene_matrix(world, row, matrix);
        const DrawPart whole = {
            frame->left,     frame->top,      step,         step,         frame->width, frame->height,
            frame->source_x, frame->source_y, frame->width, frame->height};
        draw_part(draw, x, y, matrix, frame, &whole, light, role);
        return;
    }
    const int across = world->image_xscale[row] < 0;
    const int down = world->image_yscale[row] < 0;
    // the size of a frame lies inside its page
    const embed_i32 left = across ? -(frame->left + (embed_i32)frame->width) : frame->left;
    const embed_i32 top = down ? -(frame->top + (embed_i32)frame->height) : frame->top;
    const embed_u32 flip = (across ? COMPOSITOR_FLIP_ACROSS : 0u) | (down ? COMPOSITOR_FLIP_DOWN : 0u);
    draw_region(draw, REDDO2D_LAYER_INSTANCES, x, y, left, top, frame, light, flip, role);
}

// Each active instance that draws and has a sprite, in the order of the draw. The sprite of an instance that shows
// takes its bit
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
        const embed_u32 flags = world->flags[row];
        if (!REDDO2D_ACTIVE(flags) || ((flags & REDDO2D_VISIBLE) == 0u) || (sprite == REDDO2D_NONE) ||
            scene_instance_hidden(draw->hidden, world, row, REDDO2D_HIDES_SPRITE))
        {
            continue;
        }
        const embed_u32 before = draw_recorded(draw, REDDO2D_LAYER_INSTANCES);
        draw_instance(draw, row, sprite);
        if (draw_recorded(draw, REDDO2D_LAYER_INSTANCES) > before)
        {
            draw_marked(draw->scene, sprite);
        }
    }
}

unsigned int reddo2d_scene_drawn(const Reddo2dSceneCfg *args)
{
    const Reddo2dWorld *const world = args->world_read;
    const embed_i32 alpha = draw_inside(args->alpha, 0, SCENE_WHOLE);
    const embed_i64 own_x = scene_between(world->view_xprevious, world->view_x, alpha);
    const embed_i64 own_y = scene_between(world->view_yprevious, world->view_y, alpha);
    // The view of the world snaps as its sprites do. It lies inside 32767 pixels, and thus the snap holds in 32 bits.
    // The view of an editor stays at its place
    const Reddo2dSceneView own = {(embed_i32)draw_snapped(world->game, own_x),
                                  (embed_i32)draw_snapped(world->game, own_y),
                                  draw_side(world->view_wprevious, world->view_width, alpha),
                                  draw_side(world->view_hprevious, world->view_height, alpha), EMBED_NULL};
    // a margin is inside a window, far below 32768 pixels
    const embed_i32 margin_x = REDDO2D_FIXED((embed_i32)args->margin_x);
    const embed_i32 margin_y = REDDO2D_FIXED((embed_i32)args->margin_y);
    const Reddo2dSceneView open = {own.x - margin_x, own.y - margin_y, own.width + (2 * margin_x),
                                   own.height + (2 * margin_y), EMBED_NULL};
    const Reddo2dSceneView *const seen = (args->seen != EMBED_NULL) ? args->seen : &open;
    SceneDraw draw = {args->scene, world, args->compositor, args->surface, seen->x, seen->y, alpha,
                      // the scale of a window is a small whole number
                      (args->scene->drawn_scale == 0u) ? 1 : (embed_i32)args->scene->drawn_scale, 0u, 0u, seen->width,
                      seen->height, own.x, own.y, seen->hidden};
    const SceneView view = {draw.scene,  draw.world, draw.compositor, draw.surface, draw.view_x,
                            draw.view_y, draw.alpha, draw.scale,      args->owner,  draw.hidden};
    draw.refused += scene_lamps_set(&view, &draw.lit);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->scene->sprites_shown, .val = 0,
               .bytes = EMBED_SIZEOF(args->scene->sprites_shown));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->scene->atlases_shown, .val = 0,
               .bytes = EMBED_SIZEOF(args->scene->atlases_shown));
    args->scene->tilemaps_shown = 0u;
    for (embed_u32 layer = REDDO2D_LAYER_FAR; layer <= REDDO2D_LAYER_FRONT; layer += 1u)
    {
        EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = args->compositor,
                   .surface = args->surface, .layer = layer);
    }
    const unsigned int room = world->room;
    const Reddo2dMap *const map =
        ((room != REDDO2D_NONE) && (world->maps != EMBED_NULL)) ? world->maps[room] : EMBED_NULL;
    const unsigned char *const layers = scene_layers_hidden(draw.hidden, room);
    for (unsigned int at = 0u; (map != EMBED_NULL) && (at < map->layers_count); at += 1u)
    {
        const unsigned int kind = map->layers[at].kind;
        const int shows = (map->layers[at].visible != 0u) && ((layers == EMBED_NULL) || (layers[at] == 0u));
        if (shows && (kind == REDDO2D_MAP_TILE_LAYER))
        {
            draw_tiles(&draw, map, room, at);
        }
        if (shows && (kind == REDDO2D_MAP_IMAGE_LAYER))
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
