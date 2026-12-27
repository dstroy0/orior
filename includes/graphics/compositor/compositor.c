// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor.c: the block of the compositor, its surfaces and layers, the commands that they record and the tiles that
// they mark. Also the compose that makes the dirty tiles, bottom layer to top. The blend puts a pixel multiplied by its
// alpha over another. It takes four pixels in a vector of bytes where the target has one, else one at a time, with the
// same pixels both ways. A glyph run draws the coverage of each glyph out of the atlas, lifted through the contrast
// band of its ground. A region goes to its draw in compositor_blend.c, and a sprite to its own in compositor_sprite.c
#include "atlas_internal.h"
#include "compositor_internal.h"

#include "../../base/job_ring/job_workers.h"

// the alignment of the parts of a block, in bytes: a cache line
#define COMPOSITOR_ALIGN 64ULL
#define COMPOSITOR_ALIGNED(bytes_) ((((embed_u64)(bytes_)) + COMPOSITOR_ALIGN - 1ULL) & ~(COMPOSITOR_ALIGN - 1ULL))

typedef struct
{
    Compositor *compositor;
    CompositorSurface *surface;
    const CompositorSurface *surface_read;
    CompositorLayer *layer;
    CompositorLane *lane;
    const Raster *raster;
    const CompositorLimitsCfg *limits;
    const CompositorCommand *command;
    const CompositorCommand *other;
    CompositorCommand *range;
    embed_u64 *bits;
    const CompositorGlyph *glyphs;
    embed_u32 *target;
    embed_u32 stride;
    embed_u32 color;
    embed_u32 count;
    embed_u32 cell;
    embed_i32 left;
    embed_i32 top;
    embed_i32 right;
    embed_i32 bottom;
    CompositorRect rect;
} CompositorCtx;

// the cells of a surface's grid at the widest and tallest the limits allow, and the words of one set of its bits
EMBED_INLINE embed_u32 compositor_cells_max(const CompositorCtx *args)
{
    const embed_u32 columns = (args->limits->width_max + COMPOSITOR_TILE - 1u) >> COMPOSITOR_TILE_SHIFT;
    const embed_u32 rows = (args->limits->height_max + COMPOSITOR_TILE - 1u) >> COMPOSITOR_TILE_SHIFT;
    return columns * rows;
}

// the lanes of a compositor of `limits`: one for each worker, and one where no lamp lights the layers
EMBED_INLINE embed_u32 compositor_lanes(const CompositorLimitsCfg *limits)
{
    const embed_u32 asked = (limits->lit == 0u) ? 1u : limits->workers;
    const embed_u32 most = (asked < COMPOSITOR_LANES) ? asked : COMPOSITOR_LANES;
    return (most == 0u) ? 1u : most;
}

// the surfaces that a compositor of `limits` has room for
EMBED_INLINE embed_u32 compositor_surfaces(const CompositorLimitsCfg *limits)
{
    return ((limits->surfaces == 0u) || (limits->surfaces > COMPOSITOR_SURFACES)) ? COMPOSITOR_SURFACES
                                                                                  : limits->surfaces;
}

// the bytes of one surface's part of the block: its bits, its ring, its pool indices, its commands and its runs'
// glyphs, each part aligned
EMBED_INLINE embed_u64 compositor_surface_bytes(const CompositorCtx *args)
{
    const embed_u64 cells = EMBED_CALL(compositor_cells_max, CompositorCtx, .limits = args->limits);
    const embed_u64 words = (cells + 63ULL) >> 6u;
    return COMPOSITOR_ALIGNED(words * (COMPOSITOR_LAYERS + 1ULL) * EMBED_SIZEOF(embed_u64)) +
           COMPOSITOR_ALIGNED((embed_u64)args->limits->ring_max * EMBED_SIZEOF(CompositorRect)) +
           COMPOSITOR_ALIGNED(cells * COMPOSITOR_LAYERS * EMBED_SIZEOF(embed_u16)) +
           COMPOSITOR_ALIGNED((embed_u64)args->limits->commands_max * COMPOSITOR_LAYERS * 2ULL *
                              EMBED_SIZEOF(CompositorCommand)) +
           COMPOSITOR_ALIGNED((embed_u64)args->limits->items_max * COMPOSITOR_LAYERS * 2ULL *
                              EMBED_SIZEOF(CompositorGlyph));
}

// The bytes of the work of a lit tile in one lane. It holds the pixels of the work and the normals of
// the work, four floats a pixel. It holds the light of each style for each set of rendering layers, three floats a
// pixel of the tile. It holds the three planes of the shadows over the work, three floats a pixel. Last it holds the
// texels of the light of each style that the tile reads, three floats a texel. It also holds what each lamp gives over
// a tile, with its digest
EMBED_INLINE embed_u64 compositor_lane_bytes(const CompositorLimitsCfg *limits)
{
    return COMPOSITOR_ALIGNED(COMPOSITOR_LAMP_WORK_PIXELS * EMBED_SIZEOF(embed_u32)) +
           COMPOSITOR_ALIGNED(COMPOSITOR_LAMP_WORK_PIXELS * 4ULL * EMBED_SIZEOF(float)) +
           COMPOSITOR_ALIGNED((embed_u64)limits->lit * COMPOSITOR_STYLES * COMPOSITOR_TILE_PIXELS * 3ULL *
                              EMBED_SIZEOF(float)) +
           COMPOSITOR_ALIGNED(COMPOSITOR_LAMP_WORK_PIXELS * 3ULL * EMBED_SIZEOF(float)) +
           COMPOSITOR_ALIGNED(COMPOSITOR_STYLES * COMPOSITOR_LAMP_TEXELS_ALL * 3ULL * EMBED_SIZEOF(float)) +
           COMPOSITOR_ALIGNED((embed_u64)COMPOSITOR_KEPT_LAMPS * COMPOSITOR_LAMP_TEXELS_ALL *
                              EMBED_SIZEOF(CompositorReach)) +
           COMPOSITOR_ALIGNED(COMPOSITOR_KEPT_LAMPS * EMBED_SIZEOF(embed_u64));
}

// The bytes of the lanes, and of the light that the lamps keep. That light is the places of the lamps on each tile of
// each layer, the records of the light tiles and their floats. A compositor that is not lit has neither
EMBED_INLINE embed_u64 compositor_lamp_work_bytes(const CompositorCtx *args)
{
    if (args->limits->lit == 0u)
    {
        return 0ULL;
    }
    const embed_u64 places = (args->limits->light_tiles == 0u)
                                 ? 0ULL
                                 : ((embed_u64)EMBED_CALL(compositor_cells_max, CompositorCtx, .limits = args->limits) *
                                    compositor_surfaces(args->limits) * COMPOSITOR_LAYERS * COMPOSITOR_KEPT_LAMPS);
    return (compositor_lanes(args->limits) * compositor_lane_bytes(args->limits)) +
           COMPOSITOR_ALIGNED(places * EMBED_SIZEOF(CompositorLightPlace)) +
           COMPOSITOR_ALIGNED((embed_u64)args->limits->light_tiles * EMBED_SIZEOF(CompositorLightTile)) +
           COMPOSITOR_ALIGNED((embed_u64)args->limits->light_tiles * COMPOSITOR_KEPT_FLOATS * EMBED_SIZEOF(float));
}

// the bytes of the list of the tiles that a compose makes
EMBED_INLINE embed_u64 compositor_made_bytes(const CompositorLimitsCfg *limits)
{
    return COMPOSITOR_ALIGNED((embed_u64)EMBED_CALL(compositor_cells_max, CompositorCtx, .limits = limits) *
                              EMBED_SIZEOF(embed_u32));
}

embed_u64 compositor_bytes(const CompositorLimitsCfg *args)
{
    const embed_u64 atlas = compositor_atlas_bytes(args);
    if ((args->width_max == 0u) || (args->height_max == 0u) || (args->commands_max == 0u) || (args->ring_max == 0u) ||
        (args->tiles_max == 0u) || (args->tiles_max >= COMPOSITOR_NONE) || (args->lit > COMPOSITOR_LIGHT_SETS) ||
        (atlas == 0ULL))
    {
        return 0ULL;
    }
    return COMPOSITOR_ALIGN +
           COMPOSITOR_ALIGNED((embed_u64)args->tiles_max * COMPOSITOR_TILE_PIXELS * EMBED_SIZEOF(embed_u32)) +
           COMPOSITOR_ALIGNED((embed_u64)args->tiles_max * EMBED_SIZEOF(embed_u16)) + atlas +
           (compositor_surfaces(args) * EMBED_CALL(compositor_surface_bytes, CompositorCtx, .limits = args)) +
           compositor_made_bytes(args) + EMBED_CALL(compositor_lamp_work_bytes, CompositorCtx, .limits = args);
}

// The work of the lane `lane` laid at `place`, whose first byte is on a cache line. The answer is the first byte past
// it
static unsigned char *compositor_lane_laid(const CompositorLimitsCfg *limits, CompositorLane *lane,
                                           unsigned char *place)
{
    lane->lamp_pixels = (embed_u32 *)(void *)place;
    place += COMPOSITOR_ALIGNED(COMPOSITOR_LAMP_WORK_PIXELS * EMBED_SIZEOF(embed_u32));
    lane->lamp_normals = (float *)(void *)place;
    place += COMPOSITOR_ALIGNED(COMPOSITOR_LAMP_WORK_PIXELS * 4ULL * EMBED_SIZEOF(float));
    lane->lamp_field = (float *)(void *)place;
    place += COMPOSITOR_ALIGNED((embed_u64)limits->lit * COMPOSITOR_STYLES * COMPOSITOR_TILE_PIXELS * 3ULL *
                                EMBED_SIZEOF(float));
    lane->lamp_planes = (float *)(void *)place;
    place += COMPOSITOR_ALIGNED(COMPOSITOR_LAMP_WORK_PIXELS * 3ULL * EMBED_SIZEOF(float));
    lane->lamp_texels = (float *)(void *)place;
    place += COMPOSITOR_ALIGNED(COMPOSITOR_STYLES * COMPOSITOR_LAMP_TEXELS_ALL * 3ULL * EMBED_SIZEOF(float));
    lane->lamp_reach = (CompositorReach *)(void *)place;
    place += COMPOSITOR_ALIGNED((embed_u64)COMPOSITOR_KEPT_LAMPS * COMPOSITOR_LAMP_TEXELS_ALL *
                                EMBED_SIZEOF(CompositorReach));
    lane->reach_digest = (embed_u64 *)(void *)place;
    __builtin_memset(lane->reach_digest, 0, COMPOSITOR_KEPT_LAMPS * EMBED_SIZEOF(embed_u64));
    return place + COMPOSITOR_ALIGNED(COMPOSITOR_KEPT_LAMPS * EMBED_SIZEOF(embed_u64));
}

int compositor_init(const CompositorInitCfg *args)
{
    Compositor *const compositor = args->compositor;
    const embed_u64 needed = compositor_bytes(&args->limits);
    if ((needed == 0ULL) || (args->block == EMBED_NULL) || (args->bytes < needed))
    {
        return 0;
    }
    __builtin_memset(compositor, 0, EMBED_SIZEOF(*compositor));
    compositor->limits = args->limits;
    const CompositorLimitsCfg *const limits = &compositor->limits;
    // the block's first byte on a cache line: the block is the caller's, its address a plain number here
    unsigned char *place = (unsigned char *)(void *)(((embed_word)args->block + COMPOSITOR_ALIGN - 1ULL) &
                                                     ~(embed_word)(COMPOSITOR_ALIGN - 1ULL));
    compositor->pool = (embed_u32 *)(void *)place;
    place += COMPOSITOR_ALIGNED((embed_u64)limits->tiles_max * COMPOSITOR_TILE_PIXELS * EMBED_SIZEOF(embed_u32));
    compositor->free_tiles = (embed_u16 *)(void *)place;
    place += COMPOSITOR_ALIGNED((embed_u64)limits->tiles_max * EMBED_SIZEOF(embed_u16));
    for (embed_u32 at = 0u; at < limits->tiles_max; at += 1u)
    {
        // a tile's number is below COMPOSITOR_NONE, which the limits keep inside 16 bits
        compositor->free_tiles[at] = (embed_u16)(limits->tiles_max - 1u - at);
    }
    compositor->free_count = limits->tiles_max;
    place = compositor_atlas_place(compositor, place);
    const embed_u32 cells = EMBED_CALL(compositor_cells_max, CompositorCtx, .limits = limits);
    const embed_u32 words = (cells + 63u) >> 6u;
    const embed_u32 surfaces = compositor_surfaces(limits);
    for (embed_u32 at = 0u; at < surfaces; at += 1u)
    {
        CompositorSurface *const surface = &compositor->surface[at];
        embed_u64 *const bits = (embed_u64 *)(void *)place;
        place += COMPOSITOR_ALIGNED((embed_u64)words * (COMPOSITOR_LAYERS + 1ULL) * EMBED_SIZEOF(embed_u64));
        surface->dirty = bits;
        surface->ring = (CompositorRect *)(void *)place;
        place += COMPOSITOR_ALIGNED((embed_u64)limits->ring_max * EMBED_SIZEOF(CompositorRect));
        embed_u16 *const slots = (embed_u16 *)(void *)place;
        place += COMPOSITOR_ALIGNED((embed_u64)cells * COMPOSITOR_LAYERS * EMBED_SIZEOF(embed_u16));
        CompositorCommand *const commands = (CompositorCommand *)(void *)place;
        place += COMPOSITOR_ALIGNED((embed_u64)limits->commands_max * COMPOSITOR_LAYERS * 2ULL *
                                    EMBED_SIZEOF(CompositorCommand));
        CompositorGlyph *const glyphs = (CompositorGlyph *)(void *)place;
        place +=
            COMPOSITOR_ALIGNED((embed_u64)limits->items_max * COMPOSITOR_LAYERS * 2ULL * EMBED_SIZEOF(CompositorGlyph));
        for (embed_u32 layer = 0u; layer < COMPOSITOR_LAYERS; layer += 1u)
        {
            surface->layer[layer].dirty = bits + ((embed_u64)words * (layer + 1u));
            surface->layer[layer].slots = slots + ((embed_u64)cells * layer);
            surface->layer[layer].shown = commands + ((embed_u64)limits->commands_max * layer * 2u);
            surface->layer[layer].recorded = surface->layer[layer].shown + limits->commands_max;
            surface->layer[layer].glyphs_shown = glyphs + ((embed_u64)limits->items_max * layer * 2u);
            surface->layer[layer].glyphs_recorded = surface->layer[layer].glyphs_shown + limits->items_max;
        }
    }
    compositor->made_cell = (embed_u32 *)(void *)place;
    place += compositor_made_bytes(limits);
    compositor->lanes = compositor_lanes(limits);
    for (embed_u32 at = 0u; (at < compositor->lanes) && (limits->lit != 0u); at += 1u)
    {
        place = compositor_lane_laid(limits, &compositor->lane[at], place);
    }
    if ((limits->lit != 0u) && (limits->light_tiles != 0u))
    {
        const embed_u64 places = (embed_u64)cells * surfaces * COMPOSITOR_LAYERS * COMPOSITOR_KEPT_LAMPS;
        compositor->light_cells = cells;
        compositor->light_place = (CompositorLightPlace *)(void *)place;
        __builtin_memset(compositor->light_place, 0, places * EMBED_SIZEOF(CompositorLightPlace));
        place += COMPOSITOR_ALIGNED(places * EMBED_SIZEOF(CompositorLightPlace));
        compositor->light_tile = (CompositorLightTile *)(void *)place;
        __builtin_memset(compositor->light_tile, 0, (embed_u64)limits->light_tiles * EMBED_SIZEOF(CompositorLightTile));
        place += COMPOSITOR_ALIGNED((embed_u64)limits->light_tiles * EMBED_SIZEOF(CompositorLightTile));
        compositor->light_pool = (float *)(void *)place;
    }
    return 1;
}

// The bytes of one surface's part of a room of the lamps: its lamps, their boxes, its points and its edges
EMBED_INLINE embed_u64 compositor_room_surface_bytes(const CompositorRoomCfg *args)
{
    return COMPOSITOR_ALIGNED((embed_u64)args->lamps * EMBED_SIZEOF(CompositorLamp)) +
           COMPOSITOR_ALIGNED((embed_u64)args->lamps * EMBED_SIZEOF(CompositorRect)) +
           COMPOSITOR_ALIGNED((embed_u64)args->points * EMBED_SIZEOF(CompositorPoint)) +
           COMPOSITOR_ALIGNED((embed_u64)args->edges * EMBED_SIZEOF(CompositorEdge));
}

// the bytes of one lane's part of a room of the lamps: the lamps and the edges that reach a tile, and their terms
EMBED_INLINE embed_u64 compositor_room_lane_bytes(const CompositorRoomCfg *args)
{
    return COMPOSITOR_ALIGNED((embed_u64)args->lamps * EMBED_SIZEOF(embed_u32)) +
           (2ULL * COMPOSITOR_ALIGNED((embed_u64)args->edges * EMBED_SIZEOF(embed_u32))) +
           COMPOSITOR_ALIGNED((embed_u64)args->edges * EMBED_SIZEOF(CompositorWedge));
}

embed_u64 compositor_lamp_room_bytes(const CompositorRoomCfg *args)
{
    return COMPOSITOR_ALIGN + (compositor_surfaces(&args->compositor->limits) * compositor_room_surface_bytes(args)) +
           (args->compositor->lanes * compositor_room_lane_bytes(args));
}

int compositor_lamp_roomed(const CompositorRoomCfg *args)
{
    Compositor *const compositor = args->compositor;
    const embed_u32 surfaces = compositor_surfaces(&compositor->limits);
    const int empty = (args->block == EMBED_NULL) && (args->lamps == 0u) && (args->points == 0u) && (args->edges == 0u);
    int fits = empty || ((compositor->limits.lit != 0u) && (args->block != EMBED_NULL) &&
                         (args->bytes >= compositor_lamp_room_bytes(args)));
    for (embed_u32 at = 0u; at < surfaces; at += 1u)
    {
        const CompositorSurface *const surface = &compositor->surface[at];
        fits = fits && (surface->lamps <= args->lamps) && (surface->points <= args->points) &&
               (surface->edges <= args->edges);
    }
    if (!fits)
    {
        return 0;
    }
    // the block's first byte on a cache line: the block is the caller's, its address a plain number here
    unsigned char *place = empty ? EMBED_NULL
                                 : (unsigned char *)(void *)(((embed_word)args->block + COMPOSITOR_ALIGN - 1ULL) &
                                                             ~(embed_word)(COMPOSITOR_ALIGN - 1ULL));
    for (embed_u32 at = 0u; (at < surfaces) && !empty; at += 1u)
    {
        CompositorSurface *const surface = &compositor->surface[at];
        CompositorLamp *const lamp = (CompositorLamp *)(void *)place;
        place += COMPOSITOR_ALIGNED((embed_u64)args->lamps * EMBED_SIZEOF(CompositorLamp));
        CompositorRect *const lamp_box = (CompositorRect *)(void *)place;
        place += COMPOSITOR_ALIGNED((embed_u64)args->lamps * EMBED_SIZEOF(CompositorRect));
        CompositorPoint *const point = (CompositorPoint *)(void *)place;
        place += COMPOSITOR_ALIGNED((embed_u64)args->points * EMBED_SIZEOF(CompositorPoint));
        CompositorEdge *const edge = (CompositorEdge *)(void *)place;
        place += COMPOSITOR_ALIGNED((embed_u64)args->edges * EMBED_SIZEOF(CompositorEdge));
        // each count is in both rooms, and the old room holds that many of each
        if (surface->lamps != 0u)
        {
            __builtin_memcpy(lamp, surface->lamp, (embed_u64)surface->lamps * EMBED_SIZEOF(CompositorLamp));
            __builtin_memcpy(lamp_box, surface->lamp_box, (embed_u64)surface->lamps * EMBED_SIZEOF(CompositorRect));
        }
        if (surface->points != 0u)
        {
            __builtin_memcpy(point, surface->point, (embed_u64)surface->points * EMBED_SIZEOF(CompositorPoint));
        }
        if (surface->edges != 0u)
        {
            __builtin_memcpy(edge, surface->edge, (embed_u64)surface->edges * EMBED_SIZEOF(CompositorEdge));
        }
        surface->lamp = lamp;
        surface->lamp_box = lamp_box;
        surface->point = point;
        surface->edge = edge;
    }
    for (embed_u32 at = 0u; (at < surfaces) && empty; at += 1u)
    {
        compositor->surface[at].lamp = EMBED_NULL;
        compositor->surface[at].lamp_box = EMBED_NULL;
        compositor->surface[at].point = EMBED_NULL;
        compositor->surface[at].edge = EMBED_NULL;
    }
    for (embed_u32 at = 0u; at < compositor->lanes; at += 1u)
    {
        CompositorLane *const lane = &compositor->lane[at];
        lane->lamp_reaching = (embed_u32 *)(void *)place;
        place = empty ? EMBED_NULL : (place + COMPOSITOR_ALIGNED((embed_u64)args->lamps * EMBED_SIZEOF(embed_u32)));
        lane->edge_reaching = (embed_u32 *)(void *)place;
        place = empty ? EMBED_NULL : (place + COMPOSITOR_ALIGNED((embed_u64)args->edges * EMBED_SIZEOF(embed_u32)));
        lane->edge_block = (embed_u32 *)(void *)place;
        place = empty ? EMBED_NULL : (place + COMPOSITOR_ALIGNED((embed_u64)args->edges * EMBED_SIZEOF(embed_u32)));
        lane->edge_wedge = (CompositorWedge *)(void *)place;
        place =
            empty ? EMBED_NULL : (place + COMPOSITOR_ALIGNED((embed_u64)args->edges * EMBED_SIZEOF(CompositorWedge)));
    }
    compositor->room = args->block;
    compositor->lamps_room = args->lamps;
    compositor->points_room = args->points;
    compositor->edges_room = args->edges;
    return 1;
}

int compositor_image(const CompositorImageCfg *args)
{
    if (args->image >= COMPOSITOR_IMAGES)
    {
        return 0;
    }
    CompositorImage *const image = &args->compositor->image[args->image];
    args->compositor->image_stamp += 1u;
    image->pixels = args->pixels;
    image->width = (args->pixels != EMBED_NULL) ? args->width : 0u;
    image->height = (args->pixels != EMBED_NULL) ? args->height : 0u;
    return 1;
}

// the bit of the cell `cell` set in `bits`
EMBED_INLINE void compositor_bit_set(const CompositorCtx *args)
{
    args->bits[args->cell >> 6u] |= 1ULL << (args->cell & 63u);
}

// every tile of the command's range set in `bits`
EMBED_INLINE void compositor_command_mark(const CompositorCtx *args)
{
    const CompositorCommand *const command = args->command;
    for (embed_u32 row = command->tile_top; row <= command->tile_bottom; row += 1u)
    {
        for (embed_u32 column = command->tile_left; column <= command->tile_right; column += 1u)
        {
            EMBED_CALL(compositor_bit_set, CompositorCtx, .bits = args->bits,
                       .cell = (row * args->surface_read->columns) + column);
        }
    }
}

// the tiles that the pixels `left` to `right` across and `top` to `bottom` down cover, both ends in. The call cuts
// them to the surface and puts them in the command. The result is 1, or 0 where none of them is on the surface
EMBED_INLINE int compositor_range(const CompositorCtx *args)
{
    const CompositorSurface *const surface = args->surface_read;
    // a surface's sides are below the limits, far inside an int
    if ((args->right < 0) || (args->bottom < 0) || (args->left >= (embed_i32)surface->width) ||
        (args->top >= (embed_i32)surface->height) || (args->right < args->left) || (args->bottom < args->top))
    {
        return 0;
    }
    const embed_i32 left = (args->left < 0) ? 0 : args->left;
    const embed_i32 top = (args->top < 0) ? 0 : args->top;
    const embed_i32 right = (args->right >= (embed_i32)surface->width) ? ((embed_i32)surface->width - 1) : args->right;
    const embed_i32 bottom =
        (args->bottom >= (embed_i32)surface->height) ? ((embed_i32)surface->height - 1) : args->bottom;
    CompositorCommand *const command = args->range;
    // the code cut the pixels to the surface. They are not negative, and the number of a tile fits 16 bits
    command->tile_left = (embed_u16)((embed_u32)left >> COMPOSITOR_TILE_SHIFT);
    command->tile_top = (embed_u16)((embed_u32)top >> COMPOSITOR_TILE_SHIFT);
    command->tile_right = (embed_u16)((embed_u32)right >> COMPOSITOR_TILE_SHIFT);
    command->tile_bottom = (embed_u16)((embed_u32)bottom >> COMPOSITOR_TILE_SHIFT);
    return 1;
}

// Every tile of a changed command set in `bits`. On a lit surface whose light has a render scale below 1, a pixel
// blends the light of the texels about it. Thus the tiles within the reach of a texel of the command change too
EMBED_INLINE void compositor_changed_mark(const CompositorCtx *args)
{
    const CompositorSurface *const surface = args->surface_read;
    const CompositorCommand *const command = args->command;
    const int lit = surface->lamp_layers != 0u;
    const embed_i32 across = lit ? compositor_lamp_reach(surface->width, surface->light_scale) : 0;
    const embed_i32 down = lit ? compositor_lamp_reach(surface->height, surface->light_scale) : 0;
    if ((across == 0) && (down == 0))
    {
        EMBED_CALL(compositor_command_mark, CompositorCtx, .surface_read = surface, .bits = args->bits,
                   .command = command);
        return;
    }
    CompositorCommand range = {.type = 0u};
    if (EMBED_CALL(compositor_range, CompositorCtx, .surface_read = surface, .range = &range,
                   .left = COMPOSITOR_PIXEL(command->x) - across, .top = COMPOSITOR_PIXEL(command->y) - down,
                   .right = COMPOSITOR_PIXEL(command->x + command->width - 1) + across,
                   .bottom = COMPOSITOR_PIXEL(command->y + command->height - 1) + down))
    {
        EMBED_CALL(compositor_command_mark, CompositorCtx, .surface_read = surface, .bits = args->bits,
                   .command = &range);
    }
}

// the layer `layer` of `surface`, EMBED_NULL where either is past its table or the surface is not open
static CompositorLayer *compositor_layer(Compositor *compositor, embed_u32 surface, embed_u32 layer)
{
    if ((surface >= COMPOSITOR_SURFACES) || (layer >= COMPOSITOR_LAYERS) || !compositor->surface[surface].open)
    {
        return EMBED_NULL;
    }
    return &compositor->surface[surface].layer[layer];
}

int compositor_record(Compositor *compositor, embed_u32 surface_index, embed_u32 layer_index,
                      const CompositorCommand *command)
{
    CompositorLayer *const layer = compositor_layer(compositor, surface_index, layer_index);
    if ((layer == EMBED_NULL) || !layer->recording || (layer->recorded_count >= compositor->limits.commands_max))
    {
        return 0;
    }
    if ((command->width <= 0) || (command->height <= 0))
    {
        return 1;
    }
    CompositorCommand *const put = &layer->recorded[layer->recorded_count];
    *put = *command;
    const int on = EMBED_CALL(compositor_range, CompositorCtx, .surface_read = &compositor->surface[surface_index],
                              .range = put, .left = COMPOSITOR_PIXEL(command->x), .top = COMPOSITOR_PIXEL(command->y),
                              .right = COMPOSITOR_PIXEL(command->x + command->width - 1),
                              .bottom = COMPOSITOR_PIXEL(command->y + command->height - 1));
    layer->recorded_count += on ? 1u : 0u;
    return 1;
}

// the pool tile of the cell `cell` given back to the pool where the cell has one
EMBED_INLINE void compositor_slot_free(const CompositorCtx *args)
{
    embed_u16 *const slot = &args->layer->slots[args->cell];
    if (*slot != COMPOSITOR_NONE)
    {
        args->compositor->free_tiles[args->compositor->free_count] = *slot;
        args->compositor->free_count += 1u;
        *slot = COMPOSITOR_NONE;
    }
}

int compositor_surface_open(const CompositorSurfaceCfg *args)
{
    Compositor *const compositor = args->compositor;
    if ((args->surface >= compositor_surfaces(&compositor->limits)) || (args->width == 0u) || (args->height == 0u) ||
        (args->width > compositor->limits.width_max) || (args->height > compositor->limits.height_max))
    {
        return 0;
    }
    compositor_surface_shut(args);
    CompositorSurface *const surface = &compositor->surface[args->surface];
    surface->open = 1;
    surface->width = args->width;
    surface->height = args->height;
    surface->columns = (args->width + COMPOSITOR_TILE - 1u) >> COMPOSITOR_TILE_SHIFT;
    surface->rows = (args->height + COMPOSITOR_TILE - 1u) >> COMPOSITOR_TILE_SHIFT;
    surface->clear = args->clear;
    surface->retained = args->retained;
    surface->ring_count = 0u;
    // a surface opens with no light and a white light from no place, and a lit region shows as it is
    surface->lights = 0u;
    surface->ambient = 0x00ffffffu;
    // a surface opens with no lamp and no caster, and with the blend styles of a new 2D renderer of Unity
    surface->lamps = 0u;
    surface->points = 0u;
    surface->edges = 0u;
    surface->lamp_layers = 0u;
    surface->hdr_scale = 0.0f;
    surface->light_scale = 1.0f;
    compositor_lamp_styles(surface->style, EMBED_NULL);
    surface->words = ((surface->columns * surface->rows) + 63u) >> 6u;
    const embed_u32 cells = surface->columns * surface->rows;
    // a block can come with old bytes, and a bit past the grid is a tile outside the raster
    __builtin_memset(surface->dirty, 0, (embed_u64)surface->words * EMBED_SIZEOF(embed_u64));
    for (embed_u32 cell = 0u; cell < cells; cell += 1u)
    {
        EMBED_CALL(compositor_bit_set, CompositorCtx, .bits = surface->dirty, .cell = cell);
    }
    for (embed_u32 at = 0u; at < COMPOSITOR_LAYERS; at += 1u)
    {
        CompositorLayer *const layer = &surface->layer[at];
        layer->shown_count = 0u;
        layer->recorded_count = 0u;
        layer->glyphs_shown_count = 0u;
        layer->glyphs_recorded_count = 0u;
        layer->recording = 0;
        __builtin_memset(layer->dirty, 0, (embed_u64)surface->words * EMBED_SIZEOF(embed_u64));
        for (embed_u32 cell = 0u; cell < cells; cell += 1u)
        {
            layer->slots[cell] = COMPOSITOR_NONE;
        }
    }
    return 1;
}

void compositor_surface_shut(const CompositorSurfaceCfg *args)
{
    if (args->surface >= COMPOSITOR_SURFACES)
    {
        return;
    }
    CompositorSurface *const surface = &args->compositor->surface[args->surface];
    if (!surface->open)
    {
        return;
    }
    for (embed_u32 at = 0u; at < COMPOSITOR_LAYERS; at += 1u)
    {
        for (embed_u32 cell = 0u; cell < (surface->columns * surface->rows); cell += 1u)
        {
            EMBED_CALL(compositor_slot_free, CompositorCtx, .compositor = args->compositor,
                       .layer = &surface->layer[at], .cell = cell);
        }
    }
    surface->open = 0;
}

void compositor_record_begin(const CompositorLayerCfg *args)
{
    CompositorLayer *const layer = compositor_layer(args->compositor, args->surface, args->layer);
    if (layer != EMBED_NULL)
    {
        layer->recording = 1;
        layer->recorded_count = 0u;
        layer->glyphs_recorded_count = 0u;
    }
}

// whether two commands draw the same: every field the same, the tiles they cover with them
EMBED_INLINE int compositor_same(const CompositorCtx *args)
{
    const CompositorCommand *const one = args->command;
    const CompositorCommand *const other = args->other;
    return (one->type == other->type) && (one->color == other->color) && (one->x == other->x) && (one->y == other->y) &&
           (one->width == other->width) && (one->height == other->height) && (one->image == other->image) &&
           (one->count == other->count) && (one->digest == other->digest) && (one->tile_left == other->tile_left) &&
           (one->tile_top == other->tile_top) && (one->tile_right == other->tile_right) &&
           (one->tile_bottom == other->tile_bottom) && (one->dark == other->dark) &&
           (one->source_x == other->source_x) && (one->source_y == other->source_y) && (one->mode == other->mode) &&
           (one->flip == other->flip) && (one->normals == other->normals) && (one->mask == other->mask) &&
           (one->rendering == other->rendering) && (one->shadow == other->shadow) && (one->unlit == other->unlit) &&
           (one->cutoff == other->cutoff) && (one->caster_layers == other->caster_layers) &&
           (one->inverse[0] == other->inverse[0]) && (one->inverse[1] == other->inverse[1]) &&
           (one->inverse[2] == other->inverse[2]) && (one->inverse[3] == other->inverse[3]) &&
           (one->from_x == other->from_x) && (one->from_y == other->from_y) && (one->reach_x == other->reach_x) &&
           (one->reach_y == other->reach_y) && (one->source_width == other->source_width) &&
           (one->source_height == other->source_height);
}

// How many bits of `bits` are 1, `words` words of them. Each word adds its pairs, nibbles and bytes in place. A program
// with no C library has no libgcc, and __builtin_popcountll calls libgcc where the processor has no popcnt instruction
static embed_u32 compositor_bits_count(const embed_u64 *bits, embed_u32 words)
{
    embed_u32 count = 0u;
    for (embed_u32 at = 0u; at < words; at += 1u)
    {
        const embed_u64 pairs = bits[at] - ((bits[at] >> 1u) & 0x5555555555555555ULL);
        const embed_u64 nibbles = (pairs & 0x3333333333333333ULL) + ((pairs >> 2u) & 0x3333333333333333ULL);
        const embed_u64 bytes = (nibbles + (nibbles >> 4u)) & 0x0F0F0F0F0F0F0F0FULL;
        // a count of a word's bits is at most 64
        count += (embed_u32)((bytes * 0x0101010101010101ULL) >> 56u);
    }
    return count;
}

embed_u32 compositor_record_end(const CompositorLayerCfg *args)
{
    CompositorLayer *const layer = compositor_layer(args->compositor, args->surface, args->layer);
    if ((layer == EMBED_NULL) || !layer->recording)
    {
        return 0u;
    }
    const CompositorSurface *const surface = &args->compositor->surface[args->surface];
    const embed_u32 before = compositor_bits_count(layer->dirty, surface->words);
    // The commands that the two lists share at their starts and at their ends draw the same, and mark nothing. A
    // command put in or taken out then marks only itself, and not each command after it. A dirty tile draws each of its
    // commands again in their order. Thus a shared command never needs a mark of its own
    const embed_u32 recorded_count = layer->recorded_count;
    const embed_u32 shown_count = layer->shown_count;
    embed_u32 head = 0u;
    while ((head < recorded_count) && (head < shown_count) &&
           EMBED_CALL(compositor_same, CompositorCtx, .command = &layer->recorded[head], .other = &layer->shown[head]))
    {
        head += 1u;
    }
    embed_u32 tail = 0u;
    while (((head + tail) < recorded_count) && ((head + tail) < shown_count) &&
           EMBED_CALL(compositor_same, CompositorCtx, .command = &layer->recorded[recorded_count - 1u - tail],
                      .other = &layer->shown[shown_count - 1u - tail]))
    {
        tail += 1u;
    }
    const embed_u32 recorded_middle = recorded_count - head - tail;
    const embed_u32 shown_middle = shown_count - head - tail;
    // middles of one length pair by place, as a command changed where it was; else each command of each middle marks
    const int paired = (recorded_middle == shown_middle);
    const embed_u32 most = (recorded_middle > shown_middle) ? recorded_middle : shown_middle;
    for (embed_u32 at = 0u; at < most; at += 1u)
    {
        const CompositorCommand *const recorded = (at < recorded_middle) ? &layer->recorded[head + at] : EMBED_NULL;
        const CompositorCommand *const shown = (at < shown_middle) ? &layer->shown[head + at] : EMBED_NULL;
        if (paired && EMBED_CALL(compositor_same, CompositorCtx, .command = recorded, .other = shown))
        {
            continue;
        }
        if (recorded != EMBED_NULL)
        {
            EMBED_CALL(compositor_changed_mark, CompositorCtx, .surface_read = surface, .bits = layer->dirty,
                       .command = recorded);
        }
        if (shown != EMBED_NULL)
        {
            EMBED_CALL(compositor_changed_mark, CompositorCtx, .surface_read = surface, .bits = layer->dirty,
                       .command = shown);
        }
    }
    CompositorCommand *const swapped = layer->shown;
    layer->shown = layer->recorded;
    layer->recorded = swapped;
    layer->shown_count = layer->recorded_count;
    layer->recorded_count = 0u;
    CompositorGlyph *const glyphs_swapped = layer->glyphs_shown;
    layer->glyphs_shown = layer->glyphs_recorded;
    layer->glyphs_recorded = glyphs_swapped;
    layer->glyphs_shown_count = layer->glyphs_recorded_count;
    layer->glyphs_recorded_count = 0u;
    layer->recording = 0;
    return compositor_bits_count(layer->dirty, surface->words) - before;
}

int compositor_fill(const CompositorFillCfg *args)
{
    const CompositorCommand command = {.type = COMPOSITOR_FILL,
                                       .color = args->color,
                                       .x = args->x,
                                       .y = args->y,
                                       .width = args->width,
                                       .height = args->height};
    return compositor_record(args->compositor, args->surface, args->layer, &command);
}

int compositor_put(const CompositorPutCfg *args)
{
    if ((args->image >= COMPOSITOR_IMAGES) || (args->compositor->image[args->image].pixels == EMBED_NULL))
    {
        return 0;
    }
    const CompositorImage *const image = &args->compositor->image[args->image];
    const CompositorCommand command = {.type = COMPOSITOR_IMAGE,
                                       .x = COMPOSITOR_FIXED(COMPOSITOR_PIXEL(args->x)),
                                       .y = COMPOSITOR_FIXED(COMPOSITOR_PIXEL(args->y)),
                                       .width = COMPOSITOR_FIXED(image->width),
                                       .height = COMPOSITOR_FIXED(image->height),
                                       .image = args->image};
    return compositor_record(args->compositor, args->surface, args->layer, &command);
}

int compositor_region(const CompositorRegionCfg *args)
{
    if ((args->image >= COMPOSITOR_IMAGES) || (args->compositor->image[args->image].pixels == EMBED_NULL) ||
        (args->mode >= COMPOSITOR_MODES) || (args->flip > COMPOSITOR_FLIPS) || (args->source_x > 0xffffu) ||
        (args->source_y > 0xffffu) || (args->width > 0xffffu) || (args->height > 0xffffu) ||
        !compositor_shadow_valid(args->shadow, args->cutoff, args->caster_layers))
    {
        return 0;
    }
    const CompositorImage *const image = &args->compositor->image[args->image];
    if (((args->source_x + args->width) > image->width) || ((args->source_y + args->height) > image->height))
    {
        return 0;
    }
    // a lit region reads its normals from an image of the layout of its own, and a masked region its mask
    if (args->lit &&
        ((args->normals >= COMPOSITOR_IMAGES) || (args->compositor->image[args->normals].pixels == EMBED_NULL) ||
         (args->compositor->image[args->normals].width != image->width) ||
         (args->compositor->image[args->normals].height != image->height)))
    {
        return 0;
    }
    if (args->masked &&
        ((args->mask >= COMPOSITOR_IMAGES) || (args->compositor->image[args->mask].pixels == EMBED_NULL) ||
         (args->compositor->image[args->mask].width != image->width) ||
         (args->compositor->image[args->mask].height != image->height)))
    {
        return 0;
    }
    // the rows of a region that turns across its diagonal are the columns of its rectangle
    const int diagonal = (args->flip & COMPOSITOR_FLIP_DIAGONAL) != 0u;
    const embed_u32 width = diagonal ? args->height : args->width;
    const embed_u32 height = diagonal ? args->width : args->height;
    // The sides are 65535 at most, and their 16.16 fits an int. The places fit 16 bits, and the mode and the flip fit a
    // byte. A handle of the normals plus 1 fits 16 bits. The shadow role, the cutoff and the caster layers each fit a
    // byte
    const CompositorCommand command = {.type = COMPOSITOR_REGION,
                                       .color = args->light,
                                       .x = COMPOSITOR_FIXED(COMPOSITOR_PIXEL(args->x)),
                                       .y = COMPOSITOR_FIXED(COMPOSITOR_PIXEL(args->y)),
                                       .width = (embed_i32)(width << COMPOSITOR_FIXED_SHIFT),
                                       .height = (embed_i32)(height << COMPOSITOR_FIXED_SHIFT),
                                       .image = args->image,
                                       .dark = args->dark & 0x00ffffffu,
                                       .source_x = (embed_u16)args->source_x,
                                       .source_y = (embed_u16)args->source_y,
                                       .mode = (embed_u8)args->mode,
                                       .flip = (embed_u8)args->flip,
                                       .normals = args->lit ? (embed_u16)(args->normals + 1u) : 0u,
                                       .mask = args->masked ? (args->mask + 1u) : 0u,
                                       .shadow = (embed_u8)args->shadow,
                                       .cutoff = (embed_u8)args->cutoff,
                                       .caster_layers = (embed_u8)args->caster_layers,
                                       .rendering = args->rendering,
                                       .unlit = (embed_u8)(args->unlit != 0)};
    return compositor_record(args->compositor, args->surface, args->layer, &command);
}

// the reach of a place of a capsule in pixels, inside which its box and its sums fit 32 bits in 16.16
#define COMPOSITOR_CAPSULE_REACH 32767LL

int compositor_capsule(const CompositorCapsuleCfg *args)
{
    // the box reaches the radius and half a pixel past each end, where the share of a pixel comes to 0
    const embed_i64 out = (embed_i64)args->radius + 32768LL;
    const embed_i64 left = ((args->x0 < args->x1) ? args->x0 : args->x1) - out;
    const embed_i64 right = ((args->x0 < args->x1) ? args->x1 : args->x0) + out;
    const embed_i64 top = ((args->y0 < args->y1) ? args->y0 : args->y1) - out;
    const embed_i64 bottom = ((args->y0 < args->y1) ? args->y1 : args->y0) + out;
    const embed_i64 reach = COMPOSITOR_CAPSULE_REACH << COMPOSITOR_FIXED_SHIFT;
    // two places inside the reach can be two times the reach apart
    const int sides = ((right - left) <= reach) && ((bottom - top) <= reach);
    if ((args->radius < 0) || !sides || (left < -reach) || (top < -reach) || (right > reach) || (bottom > reach) ||
        !compositor_shadow_valid(args->shadow, args->cutoff, args->caster_layers))
    {
        return 0;
    }
    // the top end is at the right where the line goes down to the left
    const int turned = (args->y0 < args->y1) ? (args->x0 > args->x1) : (args->x1 > args->x0);
    // Each place and each side of the box stays inside the reach, and its 16.16 fits an int. The shadow role, the
    // cutoff and the caster layers each fit a byte
    const CompositorCommand command = {.type = COMPOSITOR_CAPSULE,
                                       .color = args->color,
                                       .x = (embed_i32)left,
                                       .y = (embed_i32)top,
                                       .width = (embed_i32)(right - left),
                                       .height = (embed_i32)(bottom - top),
                                       .count = (embed_u32)args->radius,
                                       .flip = turned ? (embed_u8)COMPOSITOR_FLIP_ACROSS : 0u,
                                       .shadow = (embed_u8)args->shadow,
                                       .cutoff = (embed_u8)args->cutoff,
                                       .caster_layers = (embed_u8)args->caster_layers,
                                       .rendering = args->rendering,
                                       .unlit = (embed_u8)(args->unlit != 0)};
    return compositor_record(args->compositor, args->surface, args->layer, &command);
}

int compositor_lights(const CompositorLightsCfg *args)
{
    if ((args->surface >= COMPOSITOR_SURFACES) || !args->compositor->surface[args->surface].open ||
        (args->count > COMPOSITOR_LIGHTS))
    {
        return 0;
    }
    CompositorSurface *const surface = &args->compositor->surface[args->surface];
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        surface->light[at] = args->lights[at];
    }
    surface->lights = args->count;
    surface->ambient = args->ambient & 0x00ffffffu;
    // each lit region that a layer shows draws again with the new lights
    for (embed_u32 at = 0u; at < COMPOSITOR_LAYERS; at += 1u)
    {
        CompositorLayer *const layer = &surface->layer[at];
        for (embed_u32 command = 0u; command < layer->shown_count; command += 1u)
        {
            if (layer->shown[command].normals != 0u)
            {
                EMBED_CALL(compositor_command_mark, CompositorCtx, .surface_read = surface, .bits = layer->dirty,
                           .command = &layer->shown[command]);
            }
        }
    }
    return 1;
}

// the 32-bit FNV-1a digest of `count` glyphs, their pens and entries
static embed_u32 compositor_glyphs_digest(const CompositorGlyph *glyphs, embed_u32 count)
{
    embed_u32 digest = 2166136261u;
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        // the code takes the place of a pen as its bits, its sign with them
        const embed_u32 words[3] = {(embed_u32)glyphs[at].x, (embed_u32)glyphs[at].y, glyphs[at].entry};
        for (embed_u32 word = 0u; word < 3u; word += 1u)
        {
            for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
            {
                digest = (digest ^ ((words[word] >> shift) & 0xffu)) * 16777619u;
            }
        }
    }
    return digest;
}

int compositor_glyphs(const CompositorGlyphsCfg *args)
{
    Compositor *const compositor = args->compositor;
    CompositorLayer *const layer = compositor_layer(compositor, args->surface, args->layer);
    if ((layer == EMBED_NULL) || !layer->recording ||
        ((layer->glyphs_recorded_count + args->count) > compositor->limits.items_max))
    {
        return 0;
    }
    embed_i32 left = 0x7fffffff;
    embed_i32 top = 0x7fffffff;
    embed_i32 right = -0x7fffffff;
    embed_i32 bottom = -0x7fffffff;
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        const CompositorGlyph *const glyph = &args->glyphs[at];
        if ((glyph->entry >= compositor->limits.glyphs_max) || !compositor->entry[glyph->entry].baked)
        {
            return 0;
        }
        const CompositorGlyphEntry *const entry = &compositor->entry[glyph->entry];
        if ((entry->width == 0u) || (entry->height == 0u))
        {
            continue;
        }
        const embed_i32 x = COMPOSITOR_PIXEL(glyph->x) + entry->left;
        const embed_i32 y = COMPOSITOR_PIXEL(glyph->y) - entry->top;
        left = (x < left) ? x : left;
        top = (y < top) ? y : top;
        right = ((x + (embed_i32)entry->width) > right) ? (x + (embed_i32)entry->width) : right;
        bottom = ((y + (embed_i32)entry->height) > bottom) ? (y + (embed_i32)entry->height) : bottom;
    }
    if (right <= left)
    {
        return 1;
    }
    const embed_u32 first = layer->glyphs_recorded_count;
    __builtin_memcpy(layer->glyphs_recorded + first, args->glyphs,
                     (embed_u64)args->count * EMBED_SIZEOF(CompositorGlyph));
    layer->glyphs_recorded_count += args->count;
    const CompositorCommand command = {.type = COMPOSITOR_GLYPH_RUN,
                                       .color = args->color,
                                       .x = COMPOSITOR_FIXED(left),
                                       .y = COMPOSITOR_FIXED(top),
                                       .width = COMPOSITOR_FIXED(right - left),
                                       .height = COMPOSITOR_FIXED(bottom - top),
                                       .image = first,
                                       .count = args->count,
                                       .digest = compositor_glyphs_digest(args->glyphs, args->count)};
    if (!compositor_record(compositor, args->surface, args->layer, &command))
    {
        layer->glyphs_recorded_count = first;
        return 0;
    }
    return 1;
}

int compositor_replay(const CompositorReplayCfg *args)
{
    Compositor *const compositor = args->compositor;
    CompositorLayer *const layer = compositor_layer(compositor, args->surface, args->layer);
    if ((layer == EMBED_NULL) || !layer->recording ||
        ((layer->glyphs_recorded_count + args->glyph_count) > compositor->limits.items_max))
    {
        return 0;
    }
    // the runs' glyphs go after those the layer holds, and each run's first glyph moves on by as many
    const embed_u32 base = layer->glyphs_recorded_count;
    if (args->glyph_count != 0u)
    {
        __builtin_memcpy(layer->glyphs_recorded + base, args->glyphs,
                         (embed_u64)args->glyph_count * EMBED_SIZEOF(CompositorGlyph));
        layer->glyphs_recorded_count += args->glyph_count;
    }
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        CompositorCommand command = args->commands[at];
        command.image += (command.type == COMPOSITOR_GLYPH_RUN) ? base : 0u;
        if (!compositor_record(compositor, args->surface, args->layer, &command))
        {
            return 0;
        }
    }
    return 1;
}

// the rectangles of the surface's clip ring set in its bits, the ring empty after
EMBED_INLINE void compositor_ring_fold(const CompositorCtx *args)
{
    CompositorSurface *const surface = args->surface;
    for (embed_u32 at = 0u; at < surface->ring_count; at += 1u)
    {
        const CompositorRect rect = surface->ring[at];
        CompositorCommand range = {.type = 0u};
        if (EMBED_CALL(compositor_range, CompositorCtx, .surface_read = surface, .range = &range, .left = rect.x,
                       .top = rect.y, .right = rect.x + rect.width - 1, .bottom = rect.y + rect.height - 1))
        {
            EMBED_CALL(compositor_command_mark, CompositorCtx, .surface_read = surface, .bits = surface->dirty,
                       .command = &range);
        }
    }
    surface->ring_count = 0u;
}

void compositor_damage(const CompositorDamageCfg *args)
{
    if ((args->surface >= COMPOSITOR_SURFACES) || !args->compositor->surface[args->surface].open ||
        (args->rect.width <= 0) || (args->rect.height <= 0))
    {
        return;
    }
    CompositorSurface *const surface = &args->compositor->surface[args->surface];
    if (surface->ring_count >= args->compositor->limits.ring_max)
    {
        EMBED_CALL(compositor_ring_fold, CompositorCtx, .surface = surface);
    }
    surface->ring[surface->ring_count] = args->rect;
    surface->ring_count += 1u;
}

#if COMPOSITOR_VECTOR
// four pixels of `source` put over four of `target` in one vector, as compositor_over_one puts one
EMBED_INLINE CompositorBytes compositor_over_four(CompositorBytes target, CompositorBytes source)
{
    const CompositorBytes alpha =
        __builtin_shufflevector(source, source, 3, 3, 3, 3, 7, 7, 7, 7, 11, 11, 11, 11, 15, 15, 15, 15);
    const CompositorBytes retain = (CompositorBytes)(255u - alpha);
    CompositorWide product =
        (__builtin_convertvector(target, CompositorWide) * __builtin_convertvector(retain, CompositorWide)) + 128u;
    product = (product + (product >> 8u)) >> 8u;
    CompositorWide sum = product + __builtin_convertvector(source, CompositorWide);
    // a lane past 255 comes down to 255. The compare is all ones in such a lane
    sum = sum - ((CompositorWide)(sum > 255u) & (sum - 255u));
    return __builtin_convertvector(sum, CompositorBytes);
}
#endif

void compositor_over_scalar(const CompositorOverCfg *args)
{
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        args->target[at] = compositor_over_one(args->target[at], args->source[at]);
    }
}

void compositor_over(const CompositorOverCfg *args)
{
    embed_u32 at = 0u;
#if COMPOSITOR_VECTOR
    for (; (at + 4u) <= args->count; at += 4u)
    {
        CompositorBytes target;
        CompositorBytes source;
        __builtin_memcpy(&target, args->target + at, EMBED_SIZEOF(target));
        __builtin_memcpy(&source, args->source + at, EMBED_SIZEOF(source));
        const CompositorBytes made = compositor_over_four(target, source);
        __builtin_memcpy(args->target + at, &made, EMBED_SIZEOF(made));
    }
#endif
    for (; at < args->count; at += 1u)
    {
        args->target[at] = compositor_over_one(args->target[at], args->source[at]);
    }
}

// `count` pixels of `target` with `color` put over each: a store where the color is opaque, nothing where it is clear
EMBED_INLINE void compositor_over_color(const CompositorCtx *args)
{
    const embed_u32 alpha = args->color >> 24u;
    if (alpha == 0u)
    {
        return;
    }
    if (alpha == 255u)
    {
        for (embed_u32 at = 0u; at < args->count; at += 1u)
        {
            args->target[at] = args->color;
        }
        return;
    }
    embed_u32 at = 0u;
#if COMPOSITOR_VECTOR
    const CompositorWords words = {args->color, args->color, args->color, args->color};
    const CompositorBytes source = (CompositorBytes)words;
    for (; (at + 4u) <= args->count; at += 4u)
    {
        CompositorBytes target;
        __builtin_memcpy(&target, args->target + at, EMBED_SIZEOF(target));
        const CompositorBytes made = compositor_over_four(target, source);
        __builtin_memcpy(args->target + at, &made, EMBED_SIZEOF(made));
    }
#endif
    for (; at < args->count; at += 1u)
    {
        args->target[at] = compositor_over_one(args->target[at], args->color);
    }
}

// the share of 256 of the pixel `pixel` that the span `from` to `to` in 16.16 covers
EMBED_INLINE embed_u32 compositor_share(embed_i32 pixel, embed_i32 from, embed_i32 to)
{
    const embed_i32 start = COMPOSITOR_FIXED(pixel);
    const embed_i32 low = (from > start) ? from : start;
    const embed_i32 high = (to < (start + 65536)) ? to : (start + 65536);
    // a share inside one pixel is 0 to 65536, and 256 after the shift
    return (high > low) ? ((embed_u32)(high - low) >> 8u) : 0u;
}

// The fill `command`, drawn into the target. The pixels `left` to `right` across and `top` to `bottom` down are the
// part that it draws, both ends in. The top left of the target is the pixel at the x and y of `rect`, `stride` pixels a
// row. Each pixel takes the color scaled by the share of it that the rectangle covers across, times the share down
EMBED_INLINE void compositor_fill_draw(const CompositorCtx *args)
{
    const CompositorCommand *const command = args->command;
    const embed_i32 from_x = command->x;
    const embed_i32 to_x = command->x + command->width;
    const embed_i32 from_y = command->y;
    const embed_i32 to_y = command->y + command->height;
    // the full columns: those the rectangle covers whole across
    const embed_i32 full_left = COMPOSITOR_PIXEL(from_x + 65535);
    const embed_i32 full_right = COMPOSITOR_PIXEL(to_x) - 1;
    for (embed_i32 row = args->top; row <= args->bottom; row += 1)
    {
        const embed_u32 down = compositor_share(row, from_y, to_y);
        if (down == 0u)
        {
            continue;
        }
        // the row lies inside the target: its place is not negative
        embed_u32 *const line = args->target + ((embed_u64)(embed_u32)(row - args->rect.y) * args->stride);
        const embed_i32 inner_left = (full_left > args->left) ? full_left : args->left;
        const embed_i32 inner_right = (full_right < args->right) ? full_right : args->right;
        for (embed_i32 column = args->left; column <= args->right; column += 1)
        {
            if ((column >= inner_left) && (column <= inner_right))
            {
                EMBED_CALL(compositor_over_color, CompositorCtx, .target = line + (embed_u32)(column - args->rect.x),
                           .color = compositor_covered(command->color, down),
                           .count = (embed_u32)(inner_right - column + 1));
                column = inner_right;
                continue;
            }
            const embed_u32 across = compositor_share(column, from_x, to_x);
            const embed_u32 cover = (across * down) >> 8u;
            if (cover != 0u)
            {
                line[column - args->rect.x] =
                    compositor_over_one(line[column - args->rect.x], compositor_covered(command->color, cover));
            }
        }
    }
}

// The image that `command` names, drawn into the target as compositor_fill_draw draws a fill. Each row of the part that
// it draws goes over the row of the target in one blend
EMBED_INLINE void compositor_image_draw(const CompositorCtx *args)
{
    const CompositorCommand *const command = args->command;
    const CompositorImage *const image = &args->compositor->image[command->image];
    if (image->pixels == EMBED_NULL)
    {
        return;
    }
    const embed_i32 image_x = COMPOSITOR_PIXEL(command->x);
    const embed_i32 image_y = COMPOSITOR_PIXEL(command->y);
    for (embed_i32 row = args->top; row <= args->bottom; row += 1)
    {
        // the rows and columns drawn lie inside both the image and the target: no place here is negative
        embed_u32 *const line = args->target + ((embed_u64)(embed_u32)(row - args->rect.y) * args->stride);
        const embed_u32 *const source =
            image->pixels + ((embed_u64)(embed_u32)(row - image_y) * image->width) + (embed_u32)(args->left - image_x);
        compositor_over(&(CompositorOverCfg){.target = line + (embed_u32)(args->left - args->rect.x),
                                             .source = source,
                                             .count = (embed_u32)(args->right - args->left + 1)});
    }
}

// The brightness of a color, 0 to 255: its red, green and blue weighted as the eye weighs them, a sum of 256 parts
EMBED_INLINE embed_u32 compositor_brightness(embed_u32 color)
{
    return ((((color >> 16u) & 0xffu) * 54u) + (((color >> 8u) & 0xffu) * 183u) + ((color & 0xffu) * 19u)) >> 8u;
}

// The run `command` of the glyphs `glyphs` drawn into the target as compositor_fill_draw draws a fill, its part `left`
// to `right` and `top` to `bottom`. The code first reads the brightness of the ground under that part, a pixel in four
// each way. The
// nearer it is to that of the text, the more the band lifts the coverage.
// The coverage of each glyph out of its page then takes the color of the text through the band. The code marks each
// page that it draws from with the stamp of the compose
EMBED_INLINE void compositor_run_draw(const CompositorCtx *args)
{
    Compositor *const compositor = args->compositor;
    const CompositorCommand *const command = args->command;
    embed_u32 ground = 0u;
    embed_u32 samples = 0u;
    for (embed_i32 row = args->top; row <= args->bottom; row += 4)
    {
        // the rows and columns read lie inside the target: no place here is negative
        const embed_u32 *const line = args->target + ((embed_u64)(embed_u32)(row - args->rect.y) * args->stride);
        for (embed_i32 column = args->left; column <= args->right; column += 4)
        {
            ground += compositor_brightness(line[column - args->rect.x]);
            samples += 1u;
        }
    }
    const embed_u32 text = compositor_brightness(command->color);
    const embed_u32 under = (samples != 0u) ? (ground / samples) : 0u;
    const embed_u32 apart = (text > under) ? (text - under) : (under - text);
    const embed_u32 band = (apart >= 192u) ? 0u : (apart >= 128u) ? 1u : (apart >= 64u) ? 2u : 3u;
    const unsigned char *const lift = compositor->contrast[band];
    const embed_u32 side = compositor->limits.atlas_side;
    for (embed_u32 at = 0u; at < command->count; at += 1u)
    {
        const CompositorGlyph *const glyph = &args->glyphs[at];
        const CompositorGlyphEntry *const entry = &compositor->entry[glyph->entry];
        if (!entry->baked || (entry->width == 0u) || (entry->height == 0u))
        {
            continue;
        }
        EMBED_ATOMIC_STORE(&compositor->page[entry->page].stamp, compositor->stamp);
        const embed_i32 x = COMPOSITOR_PIXEL(glyph->x) + entry->left;
        const embed_i32 y = COMPOSITOR_PIXEL(glyph->y) - entry->top;
        const embed_i32 from_x = (x > args->left) ? x : args->left;
        const embed_i32 from_y = (y > args->top) ? y : args->top;
        const embed_i32 to_x =
            ((x + (embed_i32)entry->width - 1) < args->right) ? (x + (embed_i32)entry->width - 1) : args->right;
        const embed_i32 to_y =
            ((y + (embed_i32)entry->height - 1) < args->bottom) ? (y + (embed_i32)entry->height - 1) : args->bottom;
        const unsigned char *const page = compositor->coverage + ((embed_u64)entry->page * side * side);
        for (embed_i32 row = from_y; row <= to_y; row += 1)
        {
            // the rows and columns drawn lie inside both the glyph's box and the target: no place here is negative
            embed_u32 *const line = args->target + ((embed_u64)(embed_u32)(row - args->rect.y) * args->stride);
            const unsigned char *const cover =
                page + ((embed_u64)(entry->y + (embed_u32)(row - y)) * side) + entry->x + (embed_u32)(from_x - x);
            for (embed_i32 column = from_x; column <= to_x; column += 1)
            {
                const embed_u32 lifted = lift[cover[column - from_x]];
                if (lifted != 0u)
                {
                    embed_u32 *const pixel = &line[column - args->rect.x];
                    *pixel = compositor_over_one(*pixel, compositor_covered(command->color, lifted + (lifted >> 7u)));
                }
            }
        }
    }
}

int compositor_part_draw(const CompositorPartCfg *args)
{
    const CompositorCommand *const command = args->command;
    // a tile's place is not negative and its number fits 16 bits
    const embed_u32 column = (embed_u32)args->rect.x >> COMPOSITOR_TILE_SHIFT;
    const embed_u32 row = (embed_u32)args->rect.y >> COMPOSITOR_TILE_SHIFT;
    if ((column < command->tile_left) || (column > command->tile_right) || (row < command->tile_top) ||
        (row > command->tile_bottom))
    {
        return 0;
    }
    const embed_i32 tile_right = args->rect.x + args->rect.width - 1;
    const embed_i32 tile_bottom = args->rect.y + args->rect.height - 1;
    const embed_i32 command_right = COMPOSITOR_PIXEL(command->x + command->width - 1);
    const embed_i32 command_bottom = COMPOSITOR_PIXEL(command->y + command->height - 1);
    const embed_i32 left = (COMPOSITOR_PIXEL(command->x) > args->rect.x) ? COMPOSITOR_PIXEL(command->x) : args->rect.x;
    const embed_i32 top = (COMPOSITOR_PIXEL(command->y) > args->rect.y) ? COMPOSITOR_PIXEL(command->y) : args->rect.y;
    const embed_i32 right = (command_right < tile_right) ? command_right : tile_right;
    const embed_i32 bottom = (command_bottom < tile_bottom) ? command_bottom : tile_bottom;
    if ((right < left) || (bottom < top))
    {
        return 0;
    }
    if (args->part_out != EMBED_NULL)
    {
        *args->part_out = (CompositorRect){left, top, right - left + 1, bottom - top + 1};
    }
    if (command->type == COMPOSITOR_FILL)
    {
        EMBED_CALL(compositor_fill_draw, CompositorCtx, .command = command, .target = args->target,
                   .stride = args->stride, .rect = args->rect, .left = left, .top = top, .right = right,
                   .bottom = bottom);
    }
    else if (command->type == COMPOSITOR_IMAGE)
    {
        EMBED_CALL(compositor_image_draw, CompositorCtx, .compositor = args->compositor, .command = command,
                   .target = args->target, .stride = args->stride, .rect = args->rect, .left = left, .top = top,
                   .right = right, .bottom = bottom);
    }
    else if (command->type == COMPOSITOR_GLYPH_RUN)
    {
        EMBED_CALL(compositor_run_draw, CompositorCtx, .compositor = args->compositor,
                   .glyphs = args->layer_read->glyphs_shown + command->image, .command = command,
                   .target = args->target, .stride = args->stride, .rect = args->rect, .left = left, .top = top,
                   .right = right, .bottom = bottom);
    }
    else if (command->type == COMPOSITOR_REGION)
    {
        EMBED_CALL(compositor_region_draw, CompositorDrawCfg, .compositor_read = args->compositor,
                   .surface_read = args->surface_read, .command = command, .target = args->target,
                   .stride = args->stride, .rect = args->rect, .left = left, .top = top, .right = right,
                   .bottom = bottom, .lamps = args->lamps);
    }
    else if (command->type == COMPOSITOR_CAPSULE)
    {
        EMBED_CALL(compositor_capsule_draw, CompositorDrawCfg, .command = command, .target = args->target,
                   .stride = args->stride, .rect = args->rect, .left = left, .top = top, .right = right,
                   .bottom = bottom);
    }
    else if (command->type == COMPOSITOR_SPRITE)
    {
        EMBED_CALL(compositor_sprite_draw, CompositorDrawCfg, .compositor_read = args->compositor, .command = command,
                   .target = args->target, .stride = args->stride, .rect = args->rect, .left = left, .top = top,
                   .right = right, .bottom = bottom);
    }
    return 1;
}

// The layer's commands that cover the tile `rect` drawn into the target in their order, each cut to the tile. The
// target's top left is the tile's, `stride` pixels a row
EMBED_INLINE void compositor_layer_draw(const CompositorCtx *args)
{
    const CompositorLayer *const layer = args->layer;
    for (embed_u32 at = 0u; at < layer->shown_count; at += 1u)
    {
        EMBED_CALL(compositor_part_draw, CompositorPartCfg, .compositor = args->compositor,
                   .surface_read = args->surface_read, .layer_read = layer, .command = &layer->shown[at],
                   .target = args->target, .stride = args->stride, .rect = args->rect);
    }
}

// The tile `cell` of the kept layer. Where the layer marked the tile, the code draws its pool tile again from the
// commands of the layer. It then puts them over the tile of the raster.
// A layer with no tile left in the pool draws its commands straight into the raster, which gives the same pixels
EMBED_INLINE void compositor_retained_compose(const CompositorCtx *args)
{
    Compositor *const compositor = args->compositor;
    CompositorLayer *const layer = args->layer;
    const embed_u16 slot = layer->slots[args->cell];
    if (slot == COMPOSITOR_NONE)
    {
        EMBED_CALL(compositor_layer_draw, CompositorCtx, .compositor = compositor, .surface_read = args->surface_read,
                   .layer = layer, .target = args->target, .stride = args->stride, .rect = args->rect);
        return;
    }
    embed_u32 *const tile = compositor->pool + ((embed_u64)slot * COMPOSITOR_TILE_PIXELS);
    if ((layer->dirty[args->cell >> 6u] >> (args->cell & 63u)) & 1u)
    {
        __builtin_memset(tile, 0, COMPOSITOR_TILE_PIXELS * EMBED_SIZEOF(embed_u32));
        EMBED_CALL(compositor_layer_draw, CompositorCtx, .compositor = compositor, .surface_read = args->surface_read,
                   .layer = layer, .target = tile, .stride = COMPOSITOR_TILE, .rect = args->rect);
    }
    // the tile's rows lie inside the raster's: its height is not negative
    for (embed_u32 row = 0u; row < (embed_u32)args->rect.height; row += 1u)
    {
        compositor_over(&(CompositorOverCfg){.target = args->target + ((embed_u64)row * args->stride),
                                             .source = tile + ((embed_u64)row * COMPOSITOR_TILE),
                                             .count = (embed_u32)args->rect.width});
    }
}

// the pixels of the tile `cell` of `surface`, cut to the surface
EMBED_INLINE CompositorRect compositor_cell_rect(const CompositorSurface *surface, embed_u32 cell)
{
    const embed_u32 x = (cell % surface->columns) << COMPOSITOR_TILE_SHIFT;
    const embed_u32 y = (cell / surface->columns) << COMPOSITOR_TILE_SHIFT;
    const embed_u32 width = ((x + COMPOSITOR_TILE) > surface->width) ? (surface->width - x) : COMPOSITOR_TILE;
    const embed_u32 height = ((y + COMPOSITOR_TILE) > surface->height) ? (surface->height - y) : COMPOSITOR_TILE;
    // a tile's place and size are below the surface's, far inside an int
    return (CompositorRect){(embed_i32)x, (embed_i32)y, (embed_i32)width, (embed_i32)height};
}

// The pool tiles of the cell `cell` settled for each layer that no lamp lights. An empty layer gives its pool tile
// back. A kept layer with none takes one where the pool has one, and marks the cell, as the new tile holds no pixels.
// The caller of a compose settles each cell before the workers start. Thus no worker changes the pool
EMBED_INLINE void compositor_cell_settled(const CompositorCtx *args)
{
    Compositor *const compositor = args->compositor;
    CompositorSurface *const surface = args->surface;
    for (embed_u32 at = 0u; at < COMPOSITOR_LAYERS; at += 1u)
    {
        CompositorLayer *const layer = &surface->layer[at];
        if ((surface->lamp_layers >> at) & 1u)
        {
            continue;
        }
        if (layer->shown_count == 0u)
        {
            EMBED_CALL(compositor_slot_free, CompositorCtx, .compositor = compositor, .layer = layer,
                       .cell = args->cell);
            continue;
        }
        if (((surface->retained >> at) & 1u) && (layer->slots[args->cell] == COMPOSITOR_NONE) &&
            (compositor->free_count != 0u))
        {
            compositor->free_count -= 1u;
            layer->slots[args->cell] = compositor->free_tiles[compositor->free_count];
            layer->dirty[args->cell >> 6u] |= 1ULL << (args->cell & 63u);
        }
    }
}

// The tile `cell` made whole into the raster, bottom layer to top, in the lane `lane`. It writes the pixels of the
// tile, its pool tiles and the places of its light, and no other tile reads them
static void compositor_cell_made(const CompositorCtx *args)
{
    Compositor *const compositor = args->compositor;
    CompositorSurface *const surface = args->surface;
    const Raster *const raster = args->raster;
    const CompositorRect rect = compositor_cell_rect(surface, args->cell);
    // a tile lies inside its surface: none of its terms is negative
    embed_u32 *const target = raster->pixels + ((embed_u64)(embed_u32)rect.y * raster->width) + (embed_u32)rect.x;
    for (embed_u32 line = 0u; line < (embed_u32)rect.height; line += 1u)
    {
        for (embed_u32 at = 0u; at < (embed_u32)rect.width; at += 1u)
        {
            target[((embed_u64)line * raster->width) + at] = surface->clear;
        }
    }
    for (embed_u32 at = 0u; at < COMPOSITOR_LAYERS; at += 1u)
    {
        CompositorLayer *const layer = &surface->layer[at];
        // a lit layer draws straight, and its lamps light the empty space of an empty layer too
        if ((surface->lamp_layers >> at) & 1u)
        {
            EMBED_CALL(compositor_lamp_layer, CompositorPartCfg, .compositor = compositor, .surface_read = surface,
                       .layer_read = layer, .lane = args->lane, .layer = at, .target = target, .stride = raster->width,
                       .rect = rect);
            continue;
        }
        if (layer->shown_count == 0u)
        {
            continue;
        }
        if ((surface->retained >> at) & 1u)
        {
            EMBED_CALL(compositor_retained_compose, CompositorCtx, .compositor = compositor, .surface_read = surface,
                       .layer = layer, .cell = args->cell, .target = target, .stride = raster->width, .rect = rect);
        }
        else
        {
            EMBED_CALL(compositor_layer_draw, CompositorCtx, .compositor = compositor, .surface_read = surface,
                       .layer = layer, .target = target, .stride = raster->width, .rect = rect);
        }
    }
}

// What the workers of one compose share. First the counter of the next tile of the list, then the count of the tiles,
// then the input of each tile
typedef struct
{
    embed_atomic_u32 next;
    embed_u32 count;
    Compositor *compositor;
    CompositorSurface *surface;
    const Raster *raster;
} CompositorShare;

// one worker of a compose: what it shares with the others, and its own lane
typedef struct
{
    CompositorShare *share;
    CompositorLane *lane;
} CompositorWorker;

// One worker, a job of the ring: the next tile from the counter, until the tiles run out. The answer is always 1, and
// the thread stays for the next job
static int compositor_worker_run(void *supplied)
{
    // Explicit cast takes the pointer that the compose gave as the worker that it holds until the job ends
    const CompositorWorker *const worker = (const CompositorWorker *)supplied;
    CompositorShare *const share = worker->share;
    for (;;)
    {
        const embed_u32 at = EMBED_ATOMIC_ADD_32(&share->next, 1u);
        if (at >= share->count)
        {
            return 1;
        }
        EMBED_CALL(compositor_cell_made, CompositorCtx, .compositor = share->compositor, .surface = share->surface,
                   .raster = share->raster, .lane = worker->lane, .cell = share->compositor->made_cell[at]);
    }
}

// the ring of the tiles as a shift, 2^6 places. A compose pushes COMPOSITOR_LANES - 1 jobs at most
#define COMPOSITOR_JOBS_SHIFT 6u

// the workers of each compose of the program, and the places of their ring
static EmbedTicketRingSlot s_tile_jobs[1u << COMPOSITOR_JOBS_SHIFT];
static JobWorkers s_tile_workers = JOB_WORKERS_INIT(compositor_worker_run, s_tile_jobs, COMPOSITOR_JOBS_SHIFT);

// The first `count` tiles of the list made into the raster. The tiles of a lit surface go over the workers of the ring,
// one for each lane, and the caller is one of them. The caller makes the tiles of a surface with no lamp alone. A
// thread that the system refuses leaves its share to the others.
//
// Each job ends before the call returns. Thus no worker reads the raster, the block or the room after the caller
// has them back. Then the times of the lanes go into the profile, each step as the mean of the workers. No worker takes
// longer than the call, and thus the steps are never more than the time of the frame
static void compositor_cells_made(const CompositorCtx *args)
{
    Compositor *const compositor = args->compositor;
    CompositorProfile *const profile = compositor->profile;
    CompositorShare share = {.next = EMBED_ATOMIC_INIT(0u),
                             .count = args->count,
                             .compositor = compositor,
                             .surface = args->surface,
                             .raster = args->raster};
    const embed_u32 lanes = (args->surface->lamp_layers != 0u) ? compositor->lanes : 1u;
    const embed_u32 asked = (lanes < args->count) ? lanes : args->count;
    const embed_u32 helpers = (asked > 1u) ? job_workers_started(&s_tile_workers, asked - 1u) : 0u;
    const embed_u32 workers = ((helpers + 1u) < asked) ? (helpers + 1u) : asked;
    CompositorWorker worker[COMPOSITOR_LANES];
    embed_u32 ticket[COMPOSITOR_LANES];
    for (embed_u32 at = 0u; at < workers; at += 1u)
    {
        CompositorLane *const lane = &compositor->lane[at];
        lane->timed = (CompositorProfile){.clock_ns = (profile != EMBED_NULL) ? profile->clock_ns : EMBED_NULL};
        lane->profile = (profile != EMBED_NULL) ? &lane->timed : EMBED_NULL;
        worker[at] = (CompositorWorker){.share = &share, .lane = lane};
    }
    for (embed_u32 at = 1u; at < workers; at += 1u)
    {
        ticket[at] = job_workers_push(&s_tile_workers, &worker[at]);
    }
    if (workers != 0u)
    {
        (void)compositor_worker_run(&worker[0]);
    }
    for (embed_u32 at = 1u; at < workers; at += 1u)
    {
        job_workers_waited(&s_tile_workers, ticket[at]);
    }
    unsigned long long spent[COMPOSITOR_PROFILE_STEPS] = {0ULL};
    for (embed_u32 at = 0u; (at < workers) && (profile != EMBED_NULL); at += 1u)
    {
        CompositorLane *const lane = &compositor->lane[at];
        for (embed_u32 step = 0u; step < COMPOSITOR_PROFILE_STEPS; step += 1u)
        {
            spent[step] += lane->timed.ns[step];
        }
        profile->lamps_lit += lane->timed.lamps_lit;
        profile->lamps_kept += lane->timed.lamps_kept;
        lane->profile = EMBED_NULL;
    }
    for (embed_u32 step = 0u; (step < COMPOSITOR_PROFILE_STEPS) && (profile != EMBED_NULL) && (workers != 0u);
         step += 1u)
    {
        profile->ns[step] += spent[step] / workers;
    }
}

embed_u32 compositor_compose(const CompositorComposeCfg *args)
{
    Compositor *const compositor = args->compositor;
    Raster *const raster = args->raster;
    if ((args->surface >= COMPOSITOR_SURFACES) || !compositor->surface[args->surface].open || (raster == EMBED_NULL) ||
        (raster->pixels == EMBED_NULL))
    {
        return 0u;
    }
    CompositorSurface *const surface = &compositor->surface[args->surface];
    if ((raster->width != surface->width) || (raster->height != surface->height))
    {
        return 0u;
    }
    EMBED_CALL(compositor_ring_fold, CompositorCtx, .surface = surface);
    compositor->stamp += 1u;
    embed_u32 made = 0u;
    // the box of the tiles made: the least top left and the greatest bottom right
    embed_u32 made_left = surface->width;
    embed_u32 made_top = surface->height;
    embed_u32 made_right = 0u;
    embed_u32 made_bottom = 0u;
    for (embed_u32 word = 0u; word < surface->words; word += 1u)
    {
        embed_u64 marked = surface->dirty[word];
        for (embed_u32 at = 0u; at < COMPOSITOR_LAYERS; at += 1u)
        {
            marked |= surface->layer[at].dirty[word];
        }
        while (marked != 0ULL)
        {
            // the lowest set bit's place is below 64
            const embed_u32 cell = (word << 6u) + (embed_u32)__builtin_ctzll(marked);
            marked &= marked - 1ULL;
            // a tile lies inside its surface: none of its terms is negative
            const CompositorRect rect = compositor_cell_rect(surface, cell);
            const embed_u32 x = (embed_u32)rect.x;
            const embed_u32 y = (embed_u32)rect.y;
            const embed_u32 right = x + (embed_u32)rect.width;
            const embed_u32 bottom = y + (embed_u32)rect.height;
            made_left = (x < made_left) ? x : made_left;
            made_top = (y < made_top) ? y : made_top;
            made_right = (right > made_right) ? right : made_right;
            made_bottom = (bottom > made_bottom) ? bottom : made_bottom;
            EMBED_CALL(compositor_cell_settled, CompositorCtx, .compositor = compositor, .surface = surface,
                       .cell = cell);
            compositor->made_cell[made] = cell;
            made += 1u;
        }
    }
    EMBED_CALL(compositor_cells_made, CompositorCtx, .compositor = compositor, .surface = surface, .raster = raster,
               .count = made);
    for (embed_u32 word = 0u; word < surface->words; word += 1u)
    {
        surface->dirty[word] = 0ULL;
        for (embed_u32 at = 0u; at < COMPOSITOR_LAYERS; at += 1u)
        {
            surface->layer[at].dirty[word] = 0ULL;
        }
    }
    if (args->made_out != EMBED_NULL)
    {
        // the box lies inside the surface, far inside an int, and it is empty where the compose made no tile
        *args->made_out =
            (made == 0u) ? (CompositorRect){0, 0, 0, 0}
                         : (CompositorRect){(embed_i32)made_left, (embed_i32)made_top,
                                            (embed_i32)(made_right - made_left), (embed_i32)(made_bottom - made_top)};
    }
    return made;
}

int compositor_glyphs_over(const CompositorGlyphsCfg *args)
{
    Compositor *const compositor = args->compositor;
    Raster *const raster = args->raster;
    if ((raster == EMBED_NULL) || (raster->pixels == EMBED_NULL))
    {
        return 0;
    }
    // the box of the run, cut to the clip and to the raster, whose sides are far inside an int
    embed_i32 left = (args->clip.x > 0) ? args->clip.x : 0;
    embed_i32 top = (args->clip.y > 0) ? args->clip.y : 0;
    embed_i32 right = args->clip.x + args->clip.width - 1;
    embed_i32 bottom = args->clip.y + args->clip.height - 1;
    right = (right < ((embed_i32)raster->width - 1)) ? right : ((embed_i32)raster->width - 1);
    bottom = (bottom < ((embed_i32)raster->height - 1)) ? bottom : ((embed_i32)raster->height - 1);
    embed_i32 run_left = right + 1;
    embed_i32 run_top = bottom + 1;
    embed_i32 run_right = left - 1;
    embed_i32 run_bottom = top - 1;
    for (embed_u32 at = 0u; at < args->count; at += 1u)
    {
        const CompositorGlyph *const glyph = &args->glyphs[at];
        if ((glyph->entry >= compositor->limits.glyphs_max) || !compositor->entry[glyph->entry].baked)
        {
            return 0;
        }
        const CompositorGlyphEntry *const entry = &compositor->entry[glyph->entry];
        const embed_i32 x = COMPOSITOR_PIXEL(glyph->x) + entry->left;
        const embed_i32 y = COMPOSITOR_PIXEL(glyph->y) - entry->top;
        // a glyph's box is far inside an int
        run_left = (x < run_left) ? x : run_left;
        run_top = (y < run_top) ? y : run_top;
        run_right = ((x + (embed_i32)entry->width - 1) > run_right) ? (x + (embed_i32)entry->width - 1) : run_right;
        run_bottom =
            ((y + (embed_i32)entry->height - 1) > run_bottom) ? (y + (embed_i32)entry->height - 1) : run_bottom;
    }
    left = (run_left > left) ? run_left : left;
    top = (run_top > top) ? run_top : top;
    right = (run_right < right) ? run_right : right;
    bottom = (run_bottom < bottom) ? run_bottom : bottom;
    if ((right < left) || (bottom < top))
    {
        return 1;
    }
    const CompositorCommand command = {.type = COMPOSITOR_GLYPH_RUN, .color = args->color, .count = args->count};
    EMBED_CALL(compositor_run_draw, CompositorCtx, .compositor = compositor, .glyphs = args->glyphs,
               .command = &command, .target = raster->pixels, .stride = raster->width,
               .rect = {0, 0, (embed_i32)raster->width, (embed_i32)raster->height}, .left = left, .top = top,
               .right = right, .bottom = bottom);
    return 1;
}
