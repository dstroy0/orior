// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// scene_draw.c: the draw of a world through the compositor. A layer of tiles records the tiles in the view alone, and
// the parallax of the layer moves it by a share of the view. The instances draw in the order of their depth, the
// deepest first, and in the order of their rows inside one depth. The draw sorts them only where that order changes.
// The texts of the GUI go last, over the view, from the runs of glyphs that the bake of the texts made (scene_text.c)
#include "memoria_operor/memoria_operor.h"
#include "scene.h"

// the whole share of the way between two steps, and of an opacity, in 16.16
#define DRAW_WHOLE 65536

// A draw. It holds the scene, the world, the surface of the compositor and the view in 16.16. Then it holds the
// share of the way between the two steps, and the count of the commands that the compositor refused
typedef struct
{
    Reddo2dScene *scene;
    const Reddo2dWorld *world;
    GuiCompositor *compositor;
    embed_u32 surface;
    embed_i32 view_x;
    embed_i32 view_y;
    embed_i32 alpha;
    unsigned int refused;
} SceneDraw;

// the place the share `alpha` of the way from `before` to `after`, all in 16.16
static embed_i32 draw_between(embed_i32 before, embed_i32 after, embed_i32 alpha)
{
    // two places of a room lie inside 32767 pixels, and a share of their way stays inside 32 bits
    return before + (embed_i32)((((embed_i64)after - (embed_i64)before) * alpha) / DRAW_WHOLE);
}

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
    const embed_i32 share = draw_inside(opacity, 0, DRAW_WHOLE);
    // a share of 65536 at most times 255 stays inside 32 bits, and the result is a byte
    const embed_u32 alpha = (embed_u32)(((share * 255) + (DRAW_WHOLE / 2)) / DRAW_WHOLE);
    return alpha * 0x01010101u;
}

// the rectangle of the image `image` from `source_x`, `source_y`, `width` by `height`, at x and y in 16.16
static void draw_region(SceneDraw *draw, embed_u32 layer, embed_i32 x, embed_i32 y, const Reddo2dSceneFrame *frame,
                        embed_u32 light, embed_u32 flip)
{
    const int recorded =
        EMBED_CALL(gui_compositor_record.region, GuiCompositorRegionCfg, .compositor = draw->compositor,
                   .surface = draw->surface, .layer = layer, .x = x, .y = y, .image = frame->image,
                   .source_x = frame->source_x, .source_y = frame->source_y, .width = frame->width,
                   .height = frame->height, .light = light, .dark = 0u, .mode = GUI_COMPOSITOR_NORMAL, .flip = flip);
    draw->refused += recorded ? 0u : 1u;
}

// The top left in 16.16 of the layer `at` of `map`, moved by the share of the view that its parallax gives. It also
// moves by the place that its speed gives, between the two steps
static void draw_origin(const SceneDraw *draw, const Reddo2dMap *map, unsigned int at, embed_i32 *x, embed_i32 *y)
{
    const Reddo2dMapLayer *const layer = &map->layers[at];
    const Reddo2dWorld *const world = draw->world;
    const embed_i32 moved_x = draw_between(world->layer_xprevious[at], world->layer_x[at], draw->alpha);
    const embed_i32 moved_y = draw_between(world->layer_yprevious[at], world->layer_y[at], draw->alpha);
    // a view inside 32767 pixels times a parallax stays inside 32 bits after the shift
    *x = layer->offset_x + moved_x - (embed_i32)(((embed_i64)draw->view_x * layer->parallax_x) / DRAW_WHOLE);
    *y = layer->offset_y + moved_y - (embed_i32)(((embed_i64)draw->view_y * layer->parallax_y) / DRAW_WHOLE);
}

// The tile of the gid `raw` of `map`, with its flips, at the top left of its cell `x`, `y` in 16.16. A tile taller
// than the cell grows up from the bottom of the cell, as Tiled draws it
static void draw_tile(SceneDraw *draw, const Reddo2dMap *map, unsigned int file, embed_u32 raw, embed_i32 x,
                      embed_i32 y, embed_u32 layer, embed_u32 light)
{
    const unsigned int gid = raw & REDDO2D_MAP_GID;
    const unsigned int at = EMBED_CALL(reddo2d_map.tileset, Reddo2dMapCfg, .map_read = map, .gid = gid);
    const Reddo2dMapTileset *const tileset = &map->tilesets[at];
    const unsigned int local = gid - tileset->first_gid;
    const Reddo2dSceneFrame frame = {
        draw->scene->tileset_image[file][at],
        tileset->margin + ((local % tileset->columns) * (tileset->tile_width + tileset->spacing)),
        tileset->margin + ((local / tileset->columns) * (tileset->tile_height + tileset->spacing)),
        tileset->tile_width,
        tileset->tile_height,
        0,
        0,
    };
    const embed_u32 flip = (((raw & REDDO2D_MAP_FLIP_ACROSS) != 0u) ? GUI_COMPOSITOR_FLIP_ACROSS : 0u) |
                           (((raw & REDDO2D_MAP_FLIP_DOWN) != 0u) ? GUI_COMPOSITOR_FLIP_DOWN : 0u);
    // the tiles of a tileset are inside 32767 pixels
    draw_region(draw, layer, x, y + REDDO2D_FIXED(map->tile_size) - REDDO2D_FIXED((embed_i32)tileset->tile_height),
                &frame, light, flip);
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
    const GuiCompositorImage *const held = &draw->compositor->image[image];
    const Reddo2dSceneFrame frame = {image, 0u, 0u, held->width, held->height, 0, 0};
    embed_i32 origin_x = 0;
    embed_i32 origin_y = 0;
    draw_origin(draw, map, at, &origin_x, &origin_y);
    draw_region(draw, draw->scene->layer_place[file][at], origin_x, origin_y, &frame, draw_light(layer->opacity), 0u);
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
        // a sprite has far fewer than 32768 frames
        const embed_i32 last = (embed_i32)scene->sprites[sprite].frames - 1;
        const embed_i32 index = draw_inside(world->image_index[row] >> REDDO2D_FIXED_SHIFT, 0, last);
        const Reddo2dSceneFrame *const frame = &scene->frames[scene->first[sprite] + (unsigned int)index];
        const int across = world->image_xscale[row] < 0;
        const int down = world->image_yscale[row] < 0;
        // the size of a frame lies inside its page
        const embed_i32 left = across ? -(frame->left + (embed_i32)frame->width) : frame->left;
        const embed_i32 top = down ? -(frame->top + (embed_i32)frame->height) : frame->top;
        const embed_i32 x = draw_between(world->xprevious[row], world->x[row], draw->alpha) - draw->view_x;
        const embed_i32 y = draw_between(world->yprevious[row], world->y[row], draw->alpha) - draw->view_y;
        const embed_u32 flip = (across ? GUI_COMPOSITOR_FLIP_ACROSS : 0u) | (down ? GUI_COMPOSITOR_FLIP_DOWN : 0u);
        draw_region(draw, REDDO2D_LAYER_INSTANCES, x + REDDO2D_FIXED(left), y + REDDO2D_FIXED(top), frame,
                    draw_light(world->image_alpha[row]), flip);
    }
}

// The figures of the value `value` in 16.16 into `figures`, as places in the figures of the scene, as GameMaker writes
// a number. A whole value has no point, and any other has two figures after its point, rounded. The answer is the count
static unsigned int draw_figures(embed_i32 value, unsigned int *figures)
{
    const unsigned int below = (value < 0) ? 1u : 0u;
    // the size of a value of 32 bits fits 64 bits with its sign turned
    const embed_u64 size = below ? (embed_u64)(-(embed_i64)value) : (embed_u64)value;
    const embed_u64 hundredths = ((size * 100ULL) + 32768ULL) >> 16u;
    figures[0] = 10u;
    unsigned int digits = 1u;
    for (embed_u64 rest = hundredths / 1000ULL; rest != 0ULL; rest /= 10ULL)
    {
        digits += 1u;
    }
    embed_u64 whole = hundredths / 100ULL;
    for (unsigned int at = below + digits; at > below; at -= 1u)
    {
        // a figure is below 10
        figures[at - 1u] = (unsigned int)(whole % 10ULL);
        whole /= 10ULL;
    }
    const unsigned int count = below + digits;
    figures[count] = 11u;
    // each figure of the fraction is below 10
    figures[count + 1u] = (unsigned int)((hundredths / 10ULL) % 10ULL);
    figures[count + 2u] = (unsigned int)(hundredths % 10ULL);
    return count + ((((embed_u32)value & 0xffffu) != 0u) ? 3u : 0u);
}

// The text of the rule `rule` for the row `row`, REDDO2D_NONE for the game, on the HUD layer. A word draws its run,
// and a variable draws its figures
static void draw_text(SceneDraw *draw, unsigned int rule, unsigned int row)
{
    const Reddo2dScene *const scene = draw->scene;
    const Reddo2dAction *const action = &draw->world->game->rules[rule].action;
    GuiCompositorGlyph run[REDDO2D_CHAIN_BYTES];
    unsigned int count = scene->text_count[rule];
    const GuiCompositorGlyph *const glyphs = &scene->text_glyphs[scene->text_first[rule]];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        run[at] =
            (GuiCompositorGlyph){glyphs[at].x + action->value[0], glyphs[at].y + action->value[1], glyphs[at].entry};
    }
    if (action->variable != REDDO2D_NONE)
    {
        unsigned int figures[16];
        count = draw_figures(EMBED_CALL(reddo2d_world.value, Reddo2dWorldCfg, .world_read = draw->world, .row = row,
                                        .variable = action->variable),
                             figures);
        embed_i32 pen = action->value[0];
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            run[at] =
                (GuiCompositorGlyph){pen, action->value[1] + scene->text_baseline, scene->figure_entry[figures[at]]};
            pen += scene->figure_advance[figures[at]];
        }
    }
    const int recorded = EMBED_CALL(
        gui_compositor_record.glyphs, GuiCompositorGlyphsCfg, .compositor = draw->compositor, .surface = draw->surface,
        .layer = REDDO2D_LAYER_HUD, .color = REDDO2D_TEXT_COLOR, .glyphs = run, .count = count);
    draw->refused += recorded ? 0u : 1u;
}

// the text of each rule of the run `first` to `end` whose conditions hold for the row `row`
static void draw_texts(SceneDraw *draw, unsigned int first, unsigned int end, unsigned int row)
{
    for (unsigned int rule = first; rule < end; rule += 1u)
    {
        if (EMBED_CALL(reddo2d_world.held, Reddo2dWorldCfg, .world_read = draw->world, .rule = rule, .row = row))
        {
            draw_text(draw, rule, row);
        }
    }
}

// The draw of the GUI: the rules of the game once, then the rules of each visible instance, in the order of the draw
static void draw_gui(SceneDraw *draw)
{
    const Reddo2dWorld *const world = draw->world;
    const Reddo2dScene *const scene = draw->scene;
    draw_texts(draw, scene->gui_first, scene->gui_end, REDDO2D_NONE);
    for (unsigned int at = 0u; at < world->count; at += 1u)
    {
        // the low word of a key is its row
        const unsigned int row = (unsigned int)(scene->order[at] & 0xffffffffu);
        const unsigned int shown = REDDO2D_ALIVE | REDDO2D_VISIBLE;
        if ((world->flags[row] & shown) == shown)
        {
            const Reddo2dRun run = world->runs[world->object[row]][REDDO2D_WORLD_DRAW_GUI];
            draw_texts(draw, run.first, run.end, row);
        }
    }
}

unsigned int reddo2d_scene_drawn(const Reddo2dSceneCfg *args)
{
    const Reddo2dWorld *const world = args->world_read;
    const embed_i32 alpha = draw_inside(args->alpha, 0, DRAW_WHOLE);
    SceneDraw draw = {args->scene,
                      world,
                      args->compositor,
                      args->surface,
                      draw_between(world->view_xprevious, world->view_x, alpha),
                      draw_between(world->view_yprevious, world->view_y, alpha),
                      alpha,
                      0u};
    for (embed_u32 layer = REDDO2D_LAYER_FAR; layer <= REDDO2D_LAYER_HUD; layer += 1u)
    {
        EMBED_CALL(gui_compositor_record.begin, GuiCompositorLayerCfg, .compositor = args->compositor,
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
    draw_gui(&draw);
    for (embed_u32 layer = REDDO2D_LAYER_FAR; layer <= REDDO2D_LAYER_HUD; layer += 1u)
    {
        (void)EMBED_CALL(gui_compositor_record.end, GuiCompositorLayerCfg, .compositor = args->compositor,
                         .surface = args->surface, .layer = layer);
    }
    return draw.refused;
}
