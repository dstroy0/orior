// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_fill.c: the fill of each record of a map from the fields of a node, for TMX and for TMJ. A field is an attribute
// of an element or a member of an object. The data of a layer of tiles is CSV or base64, and base64 comes with no
// compression, zlib, gzip, or zstd. The gids of base64 are little endian, and each turns into a word of the host.
//
// A number can have an exponent and any count of digits, as Tiled writes it. A number of a game file has neither
#include "../../base/arith/arith.h"
#include "../../codecs/base64/base64.h"
#include "../../codecs/inflate/inflate.h"
#include "../../codecs/zstd/zstd.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "map_data.h"
#include "map_grid.h"
#include "map_internal.h"
#include "memoria_operor/memoria_operor.h"

// the greatest number of a double
#define MAP_NUMBER_TOP 1.7976931348623157e308

// The orientations of a map that the read takes, each at the place of its code. The word `oblique` of Tiled has no row
static const char *const s_orientations[] = {"orthogonal", "isometric", "staggered", "hexagonal"};
static const StatementWords s_orientation_words = {
    s_orientations, (unsigned int)(EMBED_SIZEOF(s_orientations) / EMBED_SIZEOF(s_orientations[0]))};

_Static_assert((EMBED_SIZEOF(s_orientations) / EMBED_SIZEOF(s_orientations[0])) == (REDDO2D_MAP_HEXAGONAL + 1u),
               "each orientation of map.h must have its word");

// the orders of the draw of the tiles, each at the place of its code
static const char *const s_render_orders[] = {"right-down", "right-up", "left-down", "left-up"};
static const StatementWords s_render_order_words = {
    s_render_orders, (unsigned int)(EMBED_SIZEOF(s_render_orders) / EMBED_SIZEOF(s_render_orders[0]))};

_Static_assert((EMBED_SIZEOF(s_render_orders) / EMBED_SIZEOF(s_render_orders[0])) == (REDDO2D_MAP_LEFT_UP + 1u),
               "each order of map.h must have its word");

// the words of the compressions of base64, each at the place of its code. No compression has no word
static const char *const s_compressions[] = {"", "zlib", "gzip", "zstd"};
static const StatementWords s_compression_words = {
    s_compressions, (unsigned int)(EMBED_SIZEOF(s_compressions) / EMBED_SIZEOF(s_compressions[0]))};

_Static_assert((EMBED_SIZEOF(s_compressions) / EMBED_SIZEOF(s_compressions[0])) == (REDDO2D_MAP_ZSTD + 1u),
               "each compression of map_data.h must have its word");

StatementWord map_word(const MapSource *source, unsigned int node, const char *name)
{
    if (source->kind == REDDO2D_MAP_TMX)
    {
        const unsigned int attribute =
            EMBED_CALL(reddo2d_xml.attribute, Reddo2dXmlCfg, .xml_read = source->xml, .node = node, .name = name);
        if (attribute == REDDO2D_NONE)
        {
            return (StatementWord){EMBED_NULL, 0u};
        }
        const Reddo2dXmlPiece value = source->xml->attributes[attribute].value;
        return (StatementWord){source->xml->text + value.at, value.length};
    }
    const unsigned int member = cfg_json_member(source->text, source->tokens, node, name);
    if (member == 0u)
    {
        return (StatementWord){EMBED_NULL, 0u};
    }
    // a token of a map file lies inside its text, whose length is an unsigned int
    return (StatementWord){source->text + source->tokens[member].start,
                           (unsigned int)(source->tokens[member].end - source->tokens[member].start)};
}

unsigned int map_text(const MapSource *source, unsigned int node, const char *name, char *out, unsigned int room)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = room);
    if (source->kind == REDDO2D_MAP_TMX)
    {
        const unsigned int attribute =
            EMBED_CALL(reddo2d_xml.attribute, Reddo2dXmlCfg, .xml_read = source->xml, .node = node, .name = name);
        return ((attribute == REDDO2D_NONE) ||
                (EMBED_CALL(reddo2d_xml.unescaped, Reddo2dXmlCfg, .xml_read = source->xml,
                            .piece = source->xml->attributes[attribute].value, .out = out,
                            .room = room) != REDDO2D_NONE))
                   ? REDDO2D_READ
                   : REDDO2D_TEXT_LONG;
    }
    const unsigned int member = cfg_json_member(source->text, source->tokens, node, name);
    return ((member == 0u) || cfg_json_string(source->text, &source->tokens[member], out, room)) ? REDDO2D_READ
                                                                                                 : REDDO2D_TEXT_LONG;
}

unsigned int map_line(const MapSource *source, unsigned int node)
{
    if (source->kind == REDDO2D_MAP_TMX)
    {
        return EMBED_CALL(reddo2d_xml.line, Reddo2dXmlCfg, .xml_read = source->xml, .at = source->xml->nodes[node].at);
    }
    unsigned int line = 1u;
    const char *at = source->text;
    const char *const end = source->text + source->tokens[node].start;
    while (at < end)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = at, .bytes = (embed_word)(end - at), .val = (embed_u8)'\n');
        if (next == EMBED_NULL)
        {
            break;
        }
        line += 1u;
        at = next + 1;
    }
    return line;
}

unsigned int map_number(StatementWord word, double *value)
{
    if (word.text == EMBED_NULL)
    {
        return REDDO2D_READ;
    }
    // The byte past the word is a byte of the file that ends the number, a quote or a byte of JSON. The conversion
    // passes over a blank before a number, and a number of a map has none
    const char *end = EMBED_NULL;
    const double read = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = word.text, .end = &end);
    if ((word.length == 0u) || (end != (word.text + word.length)) ||
        EMBED_CALL(cellul.ws, CatenaFinitaCfg, .src = word.text))
    {
        return REDDO2D_NUMBER;
    }
    if ((read < -MAP_NUMBER_TOP) || (read > MAP_NUMBER_TOP))
    {
        return REDDO2D_RANGE;
    }
    *value = read;
    return REDDO2D_READ;
}

unsigned int map_whole(StatementWord word, double high, unsigned int *value)
{
    double number = 0.0;
    const unsigned int answer = map_number(word, &number);
    if ((word.text == EMBED_NULL) || (answer != REDDO2D_READ))
    {
        return answer;
    }
    if ((number < 0.0) || (number > high) || (number != arith_floor(number)))
    {
        return REDDO2D_RANGE;
    }
    // a whole number from 0 to `high`, which an unsigned int holds
    *value = (unsigned int)number;
    return REDDO2D_READ;
}

// The field read as a truth into `value`: true or 1, false or 0. It keeps its value where the node has no such field
static unsigned int map_truth(StatementWord word, unsigned int *value)
{
    const unsigned int truth = (statement_word_is(word, "true") || statement_word_is(word, "1")) ? 1u : 0u;
    const unsigned int other = (statement_word_is(word, "false") || statement_word_is(word, "0")) ? 1u : 0u;
    *value = truth | ((word.text == EMBED_NULL) ? *value : 0u);
    return ((word.text == EMBED_NULL) || (truth == 1u) || (other == 1u)) ? REDDO2D_READ : REDDO2D_NUMBER;
}

// The grid of the map at the node `node` into `map`: its orientation, the side of its hexagon, and its stagger. Then
// comes the order of the draw of its tiles. A map with no orientation is orthogonal. Each word of the axis but `x` is
// y, and each word of the index but `even` is odd, as Tiled reads them. A map with no order, or with a word of no
// order, draws to the right and then down. The answer is REDDO2D_READ, REDDO2D_NUMBER, REDDO2D_RANGE, or
// REDDO2D_UNKNOWN for a word of no orientation
static unsigned int map_grid_filled(const MapSource *source, unsigned int node, Reddo2dMap *map)
{
    const StatementWord orientation = map_word(source, node, "orientation");
    map->orientation = REDDO2D_MAP_ORTHOGONAL;
    map->stagger_x = statement_word_is(map_word(source, node, "staggeraxis"), "x") ? 1u : 0u;
    map->stagger_even = statement_word_is(map_word(source, node, "staggerindex"), "even") ? 1u : 0u;
    map->render_order = REDDO2D_MAP_RIGHT_DOWN;
    (void)statement_code(map_word(source, node, "renderorder"), &s_render_order_words, &map->render_order);
    const unsigned int answer = (orientation.text != EMBED_NULL)
                                    ? statement_code(orientation, &s_orientation_words, &map->orientation)
                                    : REDDO2D_READ;
    return (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "hexsidelength"), 4096.0, &map->hex_side)
                                    : answer;
}

// Whether each cell of `map` has a width and a height, and each way from a cell to the next is above 0. A staggered
// grid halves its tile in whole pixels, and thus a tile 1 pixel wide or high gives it a cell with no side
static int map_grid_sided(const Reddo2dMap *map)
{
    Reddo2dGridForm form;
    EMBED_CALL(reddo2d_grid.formed, Reddo2dGridCfg, .map_read = map, .form_out = &form);
    return (form.cell_width > 0) && (form.cell_height > 0) && (form.cell_pitch > 0) && (form.line_pitch > 0);
}

unsigned int map_head_filled(MapRead *read, unsigned int node)
{
    const MapSource *const source = read->source;
    Reddo2dMap *const map = read->map;
    unsigned int infinite = 0u;
    unsigned int tile_width = 0u;
    unsigned int tile_height = 0u;
    read->node = node;
    unsigned int answer = map_truth(map_word(source, node, "infinite"), &infinite);
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "width"), 65535.0, &map->width) : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "height"), 65535.0, &map->height) : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "tilewidth"), 4096.0, &tile_width) : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "tileheight"), 4096.0, &tile_height) : answer;
    answer = (answer == REDDO2D_READ) ? map_grid_filled(source, node, map) : answer;
    answer = ((answer == REDDO2D_READ) && (infinite == 1u)) ? REDDO2D_UNKNOWN : answer;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    if ((map->width == 0u) || (map->height == 0u) || (tile_width == 0u) || (tile_height == 0u))
    {
        return REDDO2D_RANGE;
    }
    map->tile_width = tile_width;
    map->tile_height = tile_height;
    if (!map_grid_sided(map))
    {
        return REDDO2D_RANGE;
    }
    // a map of 65535 by 65535 tiles at most, whose product fits 64 bits
    return (((unsigned long long)map->width * map->height) > REDDO2D_MAP_PLACES) ? REDDO2D_TOO_LARGE : REDDO2D_READ;
}

unsigned int map_tileset_filled(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset)
{
    const MapSource *const source = read->source;
    read->node = node;
    tileset->line = map_line(source, node);
    unsigned int answer = map_text(source, node, "name", tileset->name, REDDO2D_CHAIN_BYTES);
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "tilewidth"), 4096.0, &tileset->tile_width)
                                      : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "tileheight"), 4096.0, &tileset->tile_height)
                                      : answer;
    answer =
        (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "spacing"), 4096.0, &tileset->spacing) : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "margin"), 4096.0, &tileset->margin) : answer;
    answer = (answer == REDDO2D_READ)
                 ? map_whole(map_word(source, node, "tilecount"), (double)REDDO2D_MAP_GID, &tileset->tiles)
                 : answer;
    answer =
        (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "columns"), 65535.0, &tileset->columns) : answer;
    return answer;
}

unsigned int map_image_filled(MapRead *read, unsigned int node, const char *const names[3], Reddo2dMapTileset *tileset)
{
    const MapSource *const source = read->source;
    read->node = node;
    unsigned int answer = map_text(source, node, names[0], tileset->image, REDDO2D_MAP_PATH_BYTES);
    answer =
        (answer == REDDO2D_READ) ? map_whole(map_word(source, node, names[1]), 65535.0, &tileset->image_width) : answer;
    return (answer == REDDO2D_READ) ? map_whole(map_word(source, node, names[2]), 65535.0, &tileset->image_height)
                                    : answer;
}

unsigned int map_offset_filled(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset)
{
    double offset[2] = {0.0, 0.0};
    read->node = node;
    unsigned int answer = map_number(map_word(read->source, node, "x"), &offset[0]);
    answer = (answer == REDDO2D_READ) ? map_number(map_word(read->source, node, "y"), &offset[1]) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(offset[0], &tileset->offset_x) : answer;
    return (answer == REDDO2D_READ) ? statement_fixed(offset[1], &tileset->offset_y) : answer;
}

unsigned int map_flag_filled(MapRead *read, unsigned int node, unsigned int tile, Reddo2dMapFlag *flag,
                             unsigned int *kept)
{
    const MapSource *const source = read->source;
    read->node = node;
    *kept = (statement_word_is(map_word(source, node, "type"), "bool") &&
             statement_word_is(map_word(source, node, "value"), "true"))
                ? 1u
                : 0u;
    flag->tile = tile;
    return (*kept == 1u) ? map_text(source, node, "name", flag->name, REDDO2D_CHAIN_BYTES) : REDDO2D_READ;
}

unsigned int map_frame_filled(MapRead *read, unsigned int node, Reddo2dMapTileset *tileset)
{
    const MapSource *const source = read->source;
    Reddo2dMapAnimation *const animation = &tileset->animations[tileset->animations_count - 1u];
    Reddo2dMapFrame *const frame = &tileset->frames[tileset->frames_count];
    *frame = (Reddo2dMapFrame){0u, 0u};
    read->node = node;
    unsigned int answer = map_whole(map_word(source, node, "tileid"), (double)REDDO2D_MAP_GID, &frame->tile);
    answer = ((answer == REDDO2D_READ) && (frame->tile >= tileset->tiles)) ? REDDO2D_RANGE : answer;
    // the most that the time of the animation has room for in 32 bits
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "duration"),
                                                  (double)(0xffffffffu - animation->total), &frame->duration)
                                      : answer;
    // a time of 0 after a frame is that of an animation that stays
    const int stays = (frame->duration == 0u) || ((animation->count != 0u) && (animation->total == 0u));
    animation->total = stays ? 0u : (animation->total + frame->duration);
    animation->count += 1u;
    tileset->frames_count += 1u;
    return answer;
}

void map_tiles_begun(const Reddo2dMap *map, Reddo2dMapTileset *tileset)
{
    tileset->flags = map->flags + map->flags_count;
    tileset->animations = map->animations + map->animations_count;
    tileset->frames = map->frames + map->frames_count;
}

void map_tiles_ended(Reddo2dMap *map, const Reddo2dMapTileset *tileset)
{
    map->flags_count += tileset->flags_count;
    map->animations_count += tileset->animations_count;
    map->frames_count += tileset->frames_count;
}

// The color of the field into `value` as 0xaarrggbb: `#rrggbb`, whose alpha is whole, or `#aarrggbb`. It keeps its
// value where the node has no such field, or an empty one. The answer is REDDO2D_READ or REDDO2D_NUMBER
static unsigned int map_color(StatementWord word, embed_u32 *value)
{
    double number = 0.0;
    if (word.length == 0u)
    {
        return REDDO2D_READ;
    }
    const int opaque = word.length == 7u;
    const StatementWord digits = {word.text + 1, word.length - 1u};
    if ((word.text[0] != '#') || (statement_color(digits, opaque ? 6u : 8u, &number) != REDDO2D_READ))
    {
        return REDDO2D_NUMBER;
    }
    // a number of 8 hex digits at most, which 32 bits hold
    *value = (embed_u32)number | (opaque ? 0xff000000u : 0u);
    return REDDO2D_READ;
}

// the byte at `shift` of two colors multiplied together
static embed_u32 map_channel(embed_u32 one, embed_u32 other, unsigned int shift)
{
    return (((((one >> shift) & 0xffu) * ((other >> shift) & 0xffu)) + 127u) / 255u) << shift;
}

// two colors multiplied together on each channel
static embed_u32 map_tinted(embed_u32 one, embed_u32 other)
{
    return map_channel(one, other, 0u) | map_channel(one, other, 8u) | map_channel(one, other, 16u) |
           map_channel(one, other, 24u);
}

unsigned int map_group_filled(MapRead *read, unsigned int node, const MapGroup *outer, MapGroup *group)
{
    const MapSource *const source = read->source;
    double offset_x = 0.0;
    double offset_y = 0.0;
    double parallax_x = 1.0;
    double parallax_y = 1.0;
    double opacity = 1.0;
    unsigned int visible = 1u;
    embed_u32 tint = MAP_TINT_NONE;
    read->node = node;
    unsigned int answer = map_number(map_word(source, node, "offsetx"), &offset_x);
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "offsety"), &offset_y) : answer;
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "parallaxx"), &parallax_x) : answer;
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "parallaxy"), &parallax_y) : answer;
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "opacity"), &opacity) : answer;
    answer = (answer == REDDO2D_READ) ? map_truth(map_word(source, node, "visible"), &visible) : answer;
    answer = (answer == REDDO2D_READ) ? map_color(map_word(source, node, "tintcolor"), &tint) : answer;
    *group = (MapGroup){.offset_x = outer->offset_x + offset_x,
                        .offset_y = outer->offset_y + offset_y,
                        .parallax_x = outer->parallax_x * parallax_x,
                        .parallax_y = outer->parallax_y * parallax_y,
                        .opacity = outer->opacity * opacity,
                        .visible = outer->visible & visible,
                        .tint = map_tinted(outer->tint, tint)};
    // a product past the numbers of a double, times 0, is no number, and no number is not itself
    const int lost = (group->parallax_x != group->parallax_x) || (group->parallax_y != group->parallax_y);
    return ((answer == REDDO2D_READ) && (lost || (opacity < 0.0) || (opacity > 1.0))) ? REDDO2D_RANGE : answer;
}

unsigned int map_layer_put(MapRead *read, unsigned int node, unsigned int kind, const MapGroup *group)
{
    Reddo2dMap *const map = read->map;
    Reddo2dMapLayer *const layer = &map->layers[map->layers_count];
    const unsigned int places = map->width * map->height;
    MapGroup own;
    unsigned int width = map->width;
    unsigned int height = map->height;
    unsigned int answer = map_group_filled(read, node, group, &own);
    answer = (answer == REDDO2D_READ) ? map_text(read->source, node, "name", layer->name, REDDO2D_CHAIN_BYTES) : answer;
    answer =
        (answer == REDDO2D_READ) ? map_text(read->source, node, "image", layer->image, REDDO2D_MAP_PATH_BYTES) : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(read->source, node, "width"), 65535.0, &width) : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(read->source, node, "height"), 65535.0, &height) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(own.offset_x, &layer->offset_x) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(own.offset_y, &layer->offset_y) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(own.parallax_x, &layer->parallax_x) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(own.parallax_y, &layer->parallax_y) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(own.opacity, &layer->opacity) : answer;
    if ((answer == REDDO2D_READ) && (kind == REDDO2D_MAP_TILE_LAYER) &&
        ((width != map->width) || (height != map->height)))
    {
        answer = REDDO2D_RANGE;
    }
    layer->kind = kind;
    layer->visible = own.visible;
    layer->tint = own.tint;
    layer->line = map_line(read->source, node);
    layer->first = (kind == REDDO2D_MAP_TILE_LAYER) ? map->gids_count : map->objects_count;
    layer->count = (kind == REDDO2D_MAP_TILE_LAYER) ? places : 0u;
    map->gids_count += layer->count;
    map->layers_count += 1u;
    return answer;
}

unsigned int map_object_put(MapRead *read, unsigned int node)
{
    const MapSource *const source = read->source;
    Reddo2dMap *const map = read->map;
    Reddo2dMapObject *const object = &map->objects[map->objects_count];
    const StatementWord type = map_word(source, node, "type");
    double box[5] = {0.0, 0.0, 0.0, 0.0, 0.0};
    read->node = node;
    object->layer = map->layers_count - 1u;
    object->visible = 1u;
    object->line = map_line(source, node);
    unsigned int answer = map_text(source, node, "name", object->name, REDDO2D_CHAIN_BYTES);
    answer = (answer == REDDO2D_READ) ? map_text(source, node, (type.text != EMBED_NULL) ? "type" : "class",
                                                 object->type, REDDO2D_CHAIN_BYTES)
                                      : answer;
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "x"), &box[0]) : answer;
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "y"), &box[1]) : answer;
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "width"), &box[2]) : answer;
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "height"), &box[3]) : answer;
    answer = (answer == REDDO2D_READ) ? map_number(map_word(source, node, "rotation"), &box[4]) : answer;
    answer = (answer == REDDO2D_READ) ? map_whole(map_word(source, node, "gid"), MAP_GID_TOP, &object->gid) : answer;
    answer = (answer == REDDO2D_READ) ? map_truth(map_word(source, node, "visible"), &object->visible) : answer;
    // the place of a tile object is its bottom left, and the box keeps its top left
    box[1] -= (object->gid != 0u) ? box[3] : 0.0;
    answer = (answer == REDDO2D_READ) ? statement_fixed(box[0], &object->x) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(box[1], &object->y) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(box[2], &object->width) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(box[3], &object->height) : answer;
    answer = (answer == REDDO2D_READ) ? statement_fixed(box[4], &object->rotation) : answer;
    map->layers[object->layer].count += 1u;
    map->objects_count += 1u;
    return answer;
}

// The CSV `data` into the `places` gids at `gids`. Each number is a step of the read, and a jump passes the bytes
// between two numbers. The answer is REDDO2D_READ, REDDO2D_NUMBER, or REDDO2D_RANGE for another count of numbers
static unsigned int map_csv_read(StatementWord data, embed_u32 *gids, unsigned int places)
{
    unsigned int count = 0u;
    unsigned int at = 0u;
    while (at < data.length)
    {
        at += (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = data.text + at, .cap = data.length - at,
                                       .other = MAP_CSV_BETWEEN);
        if (at == data.length)
        {
            break;
        }
        const unsigned int digits = (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = data.text + at,
                                                             .cap = data.length - at, .other = MAP_DIGITS);
        if ((count == places) || (digits == 0u) || (digits > MAP_GID_DIGITS))
        {
            return (count == places) ? REDDO2D_RANGE : REDDO2D_NUMBER;
        }
        // a number of 10 digits at most, and the byte past it is a byte of the file that ends it
        const embed_word value = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = data.text + at);
        if (value > 0xffffffffULL)
        {
            return REDDO2D_RANGE;
        }
        // a value inside 32 bits
        gids[count] = (embed_u32)value;
        count += 1u;
        at += digits;
    }
    return (count == places) ? REDDO2D_READ : REDDO2D_RANGE;
}

// The base64 `data` with the compression `compression` into the `places` gids at `gids`, as their bytes. Data with
// a compression goes through a cell of the temporary tier from `owner`. The answer is REDDO2D_READ, REDDO2D_NUMBER,
// REDDO2D_RANGE for another count of bytes, or REDDO2D_NO_CELL
static unsigned int map_base64_read(StatementWord data, unsigned int compression, embed_u32 *gids, unsigned int places,
                                    const CellOwner *owner)
{
    const unsigned long long bytes = (unsigned long long)places * 4ULL;
    const int zlib = compression == REDDO2D_MAP_ZLIB;
    const int gzip = compression == REDDO2D_MAP_GZIP;
    const unsigned long long room = base64_decode_bound(data.length);
    const int packed = compression != REDDO2D_MAP_PLAIN;
    unsigned char *const cell = packed ? g_platform_guard->temporary_buf_alloc(room, owner) : EMBED_NULL;
    if (packed && (cell == EMBED_NULL))
    {
        return REDDO2D_NO_CELL;
    }
    // Explicit casts read the text of the file as its bytes, and give the gids as the bytes that the decode fills
    const unsigned char *const text = (const unsigned char *)data.text;
    unsigned char *const out = (unsigned char *)(void *)gids;
    const long long decoded = base64_decode(&(EngineBytesRequest){
        .in = text, .in_bytes = data.length, .out = packed ? cell : out, .out_capacity = packed ? room : bytes});
    long long made = decoded;
    if (packed && (decoded != ENGINE_BYTES_ERROR))
    {
        // a count that is not an error is not negative
        const EngineBytesRequest request = {
            .in = cell, .in_bytes = (unsigned long long)decoded, .out = out, .out_capacity = bytes};
        made = zlib ? inflate_zlib_decode(&request) : (gzip ? inflate_gzip_decode(&request) : zstd_decode(&request));
    }
    if (packed)
    {
        g_platform_guard->buf_release(cell, owner);
    }
    if (made == ENGINE_BYTES_ERROR)
    {
        return REDDO2D_NUMBER;
    }
    // a count that is not an error is not negative
    if ((unsigned long long)made != bytes)
    {
        return REDDO2D_RANGE;
    }
    for (unsigned int place = 0u; place < places; place += 1u)
    {
        // the 4 bytes of a gid read as one value of 32 bits
        gids[place] = (embed_u32)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = out + ((embed_word)place * 4u),
                                            .width = MMGR_ENDIAN_32);
    }
    return REDDO2D_READ;
}

unsigned int map_data_coded(StatementWord encoding, StatementWord compression, unsigned int *encoding_out,
                            unsigned int *compression_out)
{
    const int csv = statement_word_is(encoding, "csv");
    *encoding_out = csv ? REDDO2D_MAP_CSV : REDDO2D_MAP_BASE64;
    *compression_out = REDDO2D_MAP_PLAIN;
    if ((!csv && !statement_word_is(encoding, "base64")) || (csv && (compression.length != 0u)))
    {
        return REDDO2D_UNKNOWN;
    }
    return (compression.length == 0u) ? REDDO2D_READ
                                      : statement_code(compression, &s_compression_words, compression_out);
}

// the bytes `data` with no escape in the codes of map_gids_read, into the `places` gids at `gids`: its answer
static unsigned int map_plain_read(StatementWord data, unsigned int encoding, unsigned int compression, embed_u32 *gids,
                                   unsigned int places, const CellOwner *owner)
{
    return (encoding == REDDO2D_MAP_CSV) ? map_csv_read(data, gids, places)
                                         : map_base64_read(data, compression, gids, places, owner);
}

int map_escaped(StatementWord data)
{
    return EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = data.text, .cap = data.length, .byte = '\\') != EMBED_NULL;
}

unsigned int map_gids_read(StatementWord data, unsigned int encoding, unsigned int compression, embed_u32 *gids,
                           unsigned int places, const CellOwner *owner)
{
    if (!map_escaped(data))
    {
        return map_plain_read(data, encoding, compression, gids, places, owner);
    }
    const embed_word room = (embed_word)data.length + 1u;
    char *const cell = g_platform_guard->temporary_buf_alloc(room, owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const CfgJsonToken token = {.type = CFG_JSON_STRING, .start = 0u, .end = data.length};
    unsigned int answer = REDDO2D_NUMBER;
    if (cfg_json_string(data.text, &token, cell, room))
    {
        // the text with its escapes read is `data.length` bytes at most
        const StatementWord plain = {cell,
                                     (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = cell, .cap = room)};
        answer = map_plain_read(plain, encoding, compression, gids, places, owner);
    }
    g_platform_guard->buf_release(cell, owner);
    return answer;
}

unsigned int map_data_read(MapRead *read, StatementWord data, StatementWord encoding, StatementWord compression)
{
    Reddo2dMap *const map = read->map;
    const Reddo2dMapLayer *const layer = &map->layers[map->layers_count - 1u];
    unsigned int encoded = 0u;
    unsigned int compressed = 0u;
    const unsigned int answer = map_data_coded(encoding, compression, &encoded, &compressed);
    return (answer == REDDO2D_READ)
               ? map_gids_read(data, encoded, compressed, map->gids + layer->first, layer->count, read->owner)
               : answer;
}
