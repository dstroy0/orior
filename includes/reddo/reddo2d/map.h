// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map.h: the read of a map of Tiled, in TMX through xml.h or in TMJ through cfg_json.h. The words are Tiled's. A map
// is orthogonal, isometric, staggered or hexagonal, and it is finite. Its tiles have a width and a height.
//
// The map holds its tilesets, its layers of tiles, of objects and of images, and the objects of its object layers. A
// group passes its offset, its parallax, its opacity, its tint and its visibility to the layers inside it. The map
// keeps each layer with what it takes.
//
// The data of a layer of tiles is CSV, or base64 with no compression, zlib, gzip, or zstd. Each tile is its gid, with
// the flips of Tiled in its top four bits. A tileset that a map names by its `source` reads from its own TSX or TSJ
// file, which the caller gives. A property of a tile that is a bool and true is a flag of the tile. An animated tile
// has its frames, each a tile of the same tileset with its time.
//
// Last, the finish gives each flag a bit, and each place of the map the bits of its tiles in all the layers. The flag
// `solid` fills the grid of solid tiles of the physics, by rows and by columns (map.c). That grid is a box for each
// cell, and thus only an orthogonal map can hold a solid tile
#ifndef REDDO2D_MAP_H
#define REDDO2D_MAP_H
#include "../../platform/platform_pool.h"
#include "../physics/physics.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dMapCfg Reddo2dMapCfg;

// The bounds of a map: its layers, its tilesets, its objects, the names of its flags, and the places of a layer
#define REDDO2D_MAP_LAYERS 64u
#define REDDO2D_MAP_TILESETS 32u
#define REDDO2D_MAP_OBJECTS 4096u
#define REDDO2D_MAP_FLAGS 32u
#define REDDO2D_MAP_PLACES (1u << 20u)

// the bytes of a path of a map, as the path of a file of a game
#define REDDO2D_MAP_PATH_BYTES 256u

// The flips of a gid: across, down, and across the diagonal. Then the turn of a hexagonal map, and the gid without
// them
#define REDDO2D_MAP_FLIP_ACROSS 0x80000000u
#define REDDO2D_MAP_FLIP_DOWN 0x40000000u
#define REDDO2D_MAP_FLIP_DIAGONAL 0x20000000u
#define REDDO2D_MAP_TURN 0x10000000u
#define REDDO2D_MAP_GID 0x0fffffffu

// what a layer is: a layer of tiles, of objects, or of an image
#define REDDO2D_MAP_TILE_LAYER 0u
#define REDDO2D_MAP_OBJECT_LAYER 1u
#define REDDO2D_MAP_IMAGE_LAYER 2u

// the form of a map file, TMX or TMJ, as its first byte past a byte order mark and the blanks gives it
#define REDDO2D_MAP_TMX 0u
#define REDDO2D_MAP_TMJ 1u

// the orientation of a map, in the words of Tiled
#define REDDO2D_MAP_ORTHOGONAL 0u
#define REDDO2D_MAP_ISOMETRIC 1u
#define REDDO2D_MAP_STAGGERED 2u
#define REDDO2D_MAP_HEXAGONAL 3u

// the orders of the draw of the tiles of an orthogonal map, in the words of `renderorder` of Tiled
#define REDDO2D_MAP_RIGHT_DOWN 0u
#define REDDO2D_MAP_RIGHT_UP 1u
#define REDDO2D_MAP_LEFT_DOWN 2u
#define REDDO2D_MAP_LEFT_UP 3u

// A layer in the order of the file. It holds what it is, its name, and its offset in 16.16 pixels. Its parallax is
// 16.16, 1 for a layer that moves with the view. Its opacity is 16.16 from 0 to 1. Its tint is 0xaarrggbb, its own
// color times that of each group that holds it, and white where none has one. Then visible is 1 or 0.
//
// A layer of tiles holds its first gid in the gids of the map, a layer of objects its first object, each with its
// count. A layer of an image holds the path of its image
typedef struct
{
    unsigned int kind;
    char name[REDDO2D_CHAIN_BYTES];
    embed_i32 offset_x;
    embed_i32 offset_y;
    embed_i32 parallax_x;
    embed_i32 parallax_y;
    embed_i32 opacity;
    embed_u32 tint;
    unsigned int visible;
    unsigned int first;
    unsigned int count;
    char image[REDDO2D_MAP_PATH_BYTES];
    unsigned int line;
} Reddo2dMapLayer;

// A flag of a tile: the tile in its tileset, and the name of the bool property that is true
typedef struct
{
    unsigned int tile;
    char name[REDDO2D_CHAIN_BYTES];
} Reddo2dMapFlag;

// A frame of an animated tile: the tile in its tileset, and its time in milliseconds
typedef struct
{
    unsigned int tile;
    unsigned int duration;
} Reddo2dMapFrame;

// An animation of a tile of a tileset: the tile, its first frame in the frames of the tileset, and their count. Then
// the time of all its frames in milliseconds. That time is 0 where a frame has a duration of 0, and the animation then
// stays on that frame
typedef struct
{
    unsigned int tile;
    unsigned int first;
    unsigned int count;
    unsigned int total;
} Reddo2dMapAnimation;

// A tileset: its first gid, its count of tiles, its columns, and its tiles in pixels. It holds the move of each of its
// tiles in 16.16, down where `offset_y` is above 0. It holds its name, the path of its own file where it has one, and
// its image with the size of the image.
//
// Then come its flags, its animations and the frames of its animations, each with its count. Last is whether the map
// has its tiles, 1 or 0
typedef struct
{
    unsigned int first_gid;
    unsigned int tiles;
    unsigned int columns;
    unsigned int tile_width;
    unsigned int tile_height;
    unsigned int spacing;
    unsigned int margin;
    embed_i32 offset_x;
    embed_i32 offset_y;
    char name[REDDO2D_CHAIN_BYTES];
    char source[REDDO2D_MAP_PATH_BYTES];
    char image[REDDO2D_MAP_PATH_BYTES];
    unsigned int image_width;
    unsigned int image_height;
    Reddo2dMapFlag *flags;
    unsigned int flags_count;
    Reddo2dMapAnimation *animations;
    unsigned int animations_count;
    Reddo2dMapFrame *frames;
    unsigned int frames_count;
    unsigned int read;
    unsigned int line;
} Reddo2dMapTileset;

// An object of an object layer: its layer, its name, and its type, which Tiled also calls its class. Its box is in
// 16.16 pixels from its top left, and the box of a tile object moves up by its height to that corner. Its turn is in
// 16.16 degrees. It holds its gid, 0 where it is not a tile, and whether it is visible.
//
// The place is as the file gives it. An isometric map gives it along the axes of its cells, and the grid gives the
// place in the room (map_grid.h)
typedef struct
{
    unsigned int layer;
    char name[REDDO2D_CHAIN_BYTES];
    char type[REDDO2D_CHAIN_BYTES];
    embed_i32 x;
    embed_i32 y;
    embed_i32 width;
    embed_i32 height;
    embed_i32 rotation;
    unsigned int gid;
    unsigned int visible;
    unsigned int line;
} Reddo2dMapObject;

// the cells of a map: its tables, its finish, and the flags, the animations and the frames of each tileset of its own
// file
#define REDDO2D_MAP_CELLS (2u + REDDO2D_MAP_TILESETS)

// A map as the read gives it. It holds its size in tiles, and the width and the height of a tile in pixels, each
// above 0.
//
// Then it holds its orientation, a code of REDDO2D_MAP_ORTHOGONAL and those after it. A hexagonal map holds the side of
// its hexagon in pixels. A staggered or hexagonal map holds 1 where it staggers on x, else 0 for y. Then it holds 1
// where the first row or column moves, as the index `even` of Tiled has it. Then it holds the order of the draw of its
// tiles, a code of REDDO2D_MAP_RIGHT_DOWN and those after it.
//
// Then come its tables, each with its count. They are the layers, the tilesets, the objects, and the gids of its layers
// of tiles, layer after layer. Last of them are the flags, the animations and the frames of the tilesets in the map
// file.
//
// The finish gives the names of the flags in order, each a bit, and the bits of each gid. For each gid it also gives
// the place of its animation in its tileset plus 1, 0 for none. Then it gives the bits of each place, the flips that
// the gids of its layers hold, and the grid of the solid tiles. Last are the cells of the map and their tier
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int tile_width;
    unsigned int tile_height;
    unsigned int orientation;
    unsigned int hex_side;
    unsigned int stagger_x;
    unsigned int stagger_even;
    unsigned int render_order;
    Reddo2dMapLayer *layers;
    unsigned int layers_count;
    Reddo2dMapTileset *tilesets;
    unsigned int tilesets_count;
    Reddo2dMapObject *objects;
    unsigned int objects_count;
    embed_u32 *gids;
    unsigned int gids_count;
    Reddo2dMapFlag *flags;
    unsigned int flags_count;
    Reddo2dMapAnimation *animations;
    unsigned int animations_count;
    Reddo2dMapFrame *frames;
    unsigned int frames_count;
    char names[REDDO2D_MAP_FLAGS][REDDO2D_CHAIN_BYTES];
    unsigned int names_count;
    embed_u32 *gid_bits;
    embed_u32 *gid_animation;
    unsigned int gid_end;
    embed_u32 *bits;
    embed_u32 flips;
    unsigned char *solid;
    unsigned char *solid_down;
    PhysicsTiles tiles;
    void *cells[REDDO2D_MAP_CELLS];
    unsigned int persistent;
} Reddo2dMap;

// The keys of a layer that an editor writes, in this order: offsetx, offsety, parallaxx, parallaxy, opacity, visible
// and tintcolor. Tiled gives them each the same name in TMX and in TMJ
#define REDDO2D_MAP_KEYS 7u

// A key of a layer in the text of its file. It holds the name of the key, and whether the file gives it. A key that
// the file gives holds the first byte of its value and its bytes, with no quotes. Then it holds the bytes that a
// removal of the key takes out, from `from` to the byte before `to`.
//
// A key that the file does not give holds the byte where its write goes, in `from` and `to` alike. Then the key holds
// whether the file is TMJ. A write in TMX is an attribute, and a write in TMJ is a member. Last, `quoted` is 1 where
// the write puts its value in quotes of its own, as a color in TMJ is a string. It is 0 where the file has those quotes
typedef struct
{
    const char *key;
    unsigned int given;
    unsigned int at;
    unsigned int length;
    unsigned int from;
    unsigned int to;
    unsigned int json;
    unsigned int quoted;
} Reddo2dMapKey;

// A layer in the text of its file. It holds its bytes, from `from` to the byte before `to`: the element of TMX, or the
// object of TMJ. Then it holds its parent: in TMX the node of the element that holds it, in TMJ the token of the
// array. Two layers with the same parent are siblings. Then it holds its place among its siblings that
// are layers, from 0 in the order of the file. Last, it holds the layer before it among them, REDDO2D_NONE for the
// first
typedef struct
{
    unsigned int from;
    unsigned int to;
    unsigned int parent;
    unsigned int place;
    unsigned int before;
} Reddo2dMapLayerPlace;

// The `length` bytes at `text` read into `map` as TMX or TMJ, its cells taken for `owner` on the persistent tier where
// `persistent` is 1, else the temporary tier. The answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_MARKUP for a file that does not read as XML or JSON, or that has no map.
// - REDDO2D_UNKNOWN for an oblique map, an infinite map, or data in a form that Tiled does not write.
// - REDDO2D_NUMBER for a number or data that does not read, and REDDO2D_RANGE for a number past its bounds. A number
//   can have an exponent and any count of digits.
//   A map or a tile with no width or no height is past its bounds. So is a staggered or a hexagonal map whose cells
//   have none, as those of a tile 1 pixel wide. So are data of another count of tiles than the map. So are a frame past
//   the tiles of its tileset, and an animation whose time in milliseconds passes 32 bits.
// - REDDO2D_TEXT_LONG for a name past REDDO2D_CHAIN_BYTES or a path past REDDO2D_MAP_PATH_BYTES.
// - REDDO2D_TOO_LARGE for a table past its bound, and REDDO2D_NO_CELL.
//
// The line of a refusal goes into `line_out`. A refusal gives back each cell of the map
unsigned int reddo2d_map_read(const Reddo2dMapCfg *args);
// The `length` bytes at `text`, the TSX or TSJ file of the tileset `tileset` of `map`, read into its flags and its
// animations. The answer is REDDO2D_READ, or a refusal of reddo2d_map_read. A refusal changes nothing of the map
unsigned int reddo2d_map_tileset_read(const Reddo2dMapCfg *args);
// The finish of `map` after the read of each tileset. It gives the bits of the flags, of each gid and of each place,
// the animation of each gid, and the grid of solid tiles. The answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_NAME_UNKNOWN for a tileset that the caller did not read. A gid that no tileset takes is a tile with no
//   picture and no flag.
// - REDDO2D_UNKNOWN for a map that is not orthogonal with a layer that holds a solid tile, at the line of that layer.
// - REDDO2D_TABLE_FULL for more names of flags than REDDO2D_MAP_FLAGS, and REDDO2D_NO_CELL.
unsigned int reddo2d_map_finished(const Reddo2dMapCfg *args);
// The bit of the flag `name` of `map_read` after its finish, REDDO2D_NONE where no tile has the flag
unsigned int reddo2d_map_flag(const Reddo2dMapCfg *args);
// The tileset of the gid `gid` of `map_read`, its flips taken off, REDDO2D_NONE for the gid 0 or a gid of no tileset
unsigned int reddo2d_map_tileset(const Reddo2dMapCfg *args);
// The keys of each layer of the `length` bytes at `text` into `keys_out`, REDDO2D_MAP_KEYS for each layer. The place of
// each layer goes into `places_out`, and the count of the layers into `layers_out`. The layers come in the order that
// reddo2d_map_read puts them in the map, and each table has room for REDDO2D_MAP_LAYERS of them. The parse and the walk
// of TMJ each take one cell of the temporary tier from `owner`, and give it back. The answer is REDDO2D_READ, a refusal
// of the parse of reddo2d_map_read, REDDO2D_NO_CELL, or REDDO2D_TOO_LARGE for more layers than REDDO2D_MAP_LAYERS. A
// refusal gives a count of 0
unsigned int reddo2d_map_keys(const Reddo2dMapCfg *args);
// Each cell of `map` given back
void reddo2d_map_ended(const Reddo2dMapCfg *args);

struct Reddo2dMapCfg
{
    const char *text;
    unsigned int length;
    Reddo2dMap *map;
    const Reddo2dMap *map_read;
    unsigned int tileset;
    unsigned int persistent;
    const CellOwner *owner;
    unsigned int *line_out;
    const char *name;
    unsigned int gid;
    Reddo2dMapKey *keys_out;
    Reddo2dMapLayerPlace *places_out;
    unsigned int *layers_out;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dMapCfg *args);
    unsigned int (*tileset_read)(const Reddo2dMapCfg *args);
    unsigned int (*finished)(const Reddo2dMapCfg *args);
    unsigned int (*flag)(const Reddo2dMapCfg *args);
    unsigned int (*tileset)(const Reddo2dMapCfg *args);
    unsigned int (*keys)(const Reddo2dMapCfg *args);
    void (*ended)(const Reddo2dMapCfg *args);
} Reddo2dMapNs;
EMBED_TABLE_LAYOUT(Reddo2dMapNs, read, tileset_read, finished, flag, tileset, keys, ended);
EMBED_TABLE_STORAGE Reddo2dMapNs reddo2d_map EMBED_UNUSED = {
    .read = reddo2d_map_read,
    .tileset_read = reddo2d_map_tileset_read,
    .finished = reddo2d_map_finished,
    .flag = reddo2d_map_flag,
    .tileset = reddo2d_map_tileset,
    .keys = reddo2d_map_keys,
    .ended = reddo2d_map_ended,
};

#endif
