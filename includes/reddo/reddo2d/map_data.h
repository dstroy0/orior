// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_data.h: the tiles of one layer in the text of its map file, for an editor. One call finds the bytes of the data.
// One call gives its gids. One call gives the text that takes the place of those bytes, in the form that the file has.
// No call changes the text of the file.
//
// The forms are CSV, base64 with its compressions, a list of TMJ, and `tile` elements of TMX. A layer of TMX with no
// data is empty, and a put gives it data in CSV. The chunks of an infinite map have no place here
#ifndef REDDO2D_MAP_DATA_H
#define REDDO2D_MAP_DATA_H
#include "../../platform/platform_pool.h"
#include "embed_dispatch_layout.h"
#include "reddo2d.h"

typedef struct Reddo2dMapDataCfg Reddo2dMapDataCfg;

// the form of the data: numbers of CSV, base64, a list of numbers of TMJ, or an element for each tile
#define REDDO2D_MAP_CSV 0u
#define REDDO2D_MAP_BASE64 1u
#define REDDO2D_MAP_LIST 2u
#define REDDO2D_MAP_ELEMENTS 3u

// the compression of base64
#define REDDO2D_MAP_PLAIN 0u
#define REDDO2D_MAP_ZLIB 1u
#define REDDO2D_MAP_GZIP 2u
#define REDDO2D_MAP_ZSTD 3u

// What the text of a layer lacks for its data, each a bit. REDDO2D_MAP_NO_END is for an element that closes itself,
// and thus has no end tag. REDDO2D_MAP_NO_DATA is for a layer with no `data` element
#define REDDO2D_MAP_NO_END 1u
#define REDDO2D_MAP_NO_DATA 2u

// The data of a layer in the text of its file: its bytes, from `from` to the byte before `to`. They have no quotes and
// no brackets, and those of base64 have no blank at an end. Then come its encoding, its compression, and the size of
// the map in tiles.
//
// Last is what the text lacks. Where it lacks something, the bytes are the end of the tag of an element that closes
// itself, or none before an end tag. The layer is then empty, and the text of a put has the tags too
typedef struct
{
    unsigned int from;
    unsigned int to;
    unsigned int encoding;
    unsigned int compression;
    unsigned int columns;
    unsigned int rows;
    unsigned int lacks;
} Reddo2dMapData;

// The place of the data of the layer `layer` of the `length` bytes at `text` into `data_out`. The layers count in the
// order that reddo2d_map_read puts them in the map. The parse and the walk of TMJ each take one cell of the temporary
// tier from `owner`, and give it back. The answer is REDDO2D_READ, or one of these refusals, which changes nothing:
// - a refusal of the parse, or of the head of the map, as reddo2d_map_read gives it. It is REDDO2D_UNKNOWN for an
//   infinite map.
// - REDDO2D_NAME_UNKNOWN for a layer past the last, or one that is not of tiles.
// - REDDO2D_UNKNOWN for data in a form that is not here, as chunks are.
// - REDDO2D_RANGE for a layer of another size than the map, or data with an encoding and no text
unsigned int reddo2d_map_data_found(const Reddo2dMapDataCfg *args);
// The gids of the data `data` of `text` into `gids_out`, `columns * rows` of them, with their flips. A `tile` element
// with no gid is 0, and so is each place past the last element. The answer is REDDO2D_READ, REDDO2D_NUMBER for data
// that does not read, REDDO2D_RANGE for data of another count of tiles, or REDDO2D_NO_CELL
unsigned int reddo2d_map_data_read(const Reddo2dMapDataCfg *args);
// the most bytes that a put of the data `data` needs for its text and a 0 after it
unsigned long long reddo2d_map_data_bytes(const Reddo2dMapDataCfg *args);
// The `columns * rows` gids at `gids` as the text of the data `data` of `text` into `out` of `room` bytes, with its
// count into `length_out`. That text takes the place of the bytes of `data`. CSV, a list and `tile` elements keep each
// byte that is not of a gid. Base64 takes one cell of the temporary tier from `owner`, and gives it back.
//
// The answer is REDDO2D_READ, REDDO2D_TOO_LARGE for too small a `room`, REDDO2D_NO_CELL, or a refusal of the read of
// the data. A refusal gives a count of 0, and the bytes of `out` are then no text of the data
unsigned int reddo2d_map_data_put(const Reddo2dMapDataCfg *args);

struct Reddo2dMapDataCfg
{
    const char *text;
    unsigned int length;
    unsigned int layer;
    const Reddo2dMapData *data;
    Reddo2dMapData *data_out;
    const embed_u32 *gids;
    embed_u32 *gids_out;
    char *out;
    unsigned long long room;
    unsigned long long *length_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*found)(const Reddo2dMapDataCfg *args);
    unsigned int (*read)(const Reddo2dMapDataCfg *args);
    unsigned long long (*bytes)(const Reddo2dMapDataCfg *args);
    unsigned int (*put)(const Reddo2dMapDataCfg *args);
} Reddo2dMapDataNs;
EMBED_TABLE_LAYOUT(Reddo2dMapDataNs, found, read, bytes, put);
EMBED_TABLE_STORAGE Reddo2dMapDataNs reddo2d_map_data EMBED_UNUSED = {
    .found = reddo2d_map_data_found,
    .read = reddo2d_map_data_read,
    .bytes = reddo2d_map_data_bytes,
    .put = reddo2d_map_data_put,
};

#endif
