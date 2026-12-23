// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// aseprite_internal.h: the tables of a file of Aseprite. Each frame, layer, cel, tag, slice, tileset and palette of the
// file is a record. A name and the pixels of an image stay in the bytes of the file, and a record holds their place and
// their length. The bytes of the file thus last as long as the tables.
//
// One cell holds each table at its count, and it goes back at once. The sources of the import and its check alone
// include this (aseprite.c)
#ifndef REDDO2D_ASEPRITE_INTERNAL_H
#define REDDO2D_ASEPRITE_INTERNAL_H
#include "../../raster/raster.h"
#include "aseprite.h"

// the flags of the header: the opacity of a layer counts, and the blend mode and the opacity of a group count
#define ASE_FILE_OPACITY 1u
#define ASE_FILE_GROUPS 2u

// The flags of a layer that a draw reads: it shows, it is the background, and it is a reference
#define ASE_LAYER_VISIBLE 1u
#define ASE_LAYER_BACKGROUND 8u
#define ASE_LAYER_REFERENCE 64u

// the types of a layer
#define ASE_LAYER_IMAGE 0u
#define ASE_LAYER_GROUP 1u
#define ASE_LAYER_TILEMAP 2u

// the types of a cel
#define ASE_CEL_RAW 0u
#define ASE_CEL_LINKED 1u
#define ASE_CEL_ZLIB 2u
#define ASE_CEL_TILEMAP 3u

// the types of the chunks of a file
#define ASE_CHUNK_PALETTE_OLD 0x0004u
#define ASE_CHUNK_PALETTE_64 0x0011u
#define ASE_CHUNK_LAYER 0x2004u
#define ASE_CHUNK_CEL 0x2005u
#define ASE_CHUNK_CEL_EXTRA 0x2006u
#define ASE_CHUNK_TAGS 0x2018u
#define ASE_CHUNK_PALETTE 0x2019u
#define ASE_CHUNK_USER_DATA 0x2020u
#define ASE_CHUNK_SLICE 0x2022u
#define ASE_CHUNK_TILESET 0x2023u

// the flags of a slice, and the two flags of a tileset that put more fields into its chunk
#define ASE_SLICE_CENTER 1u
#define ASE_SLICE_PIVOT 2u
#define ASE_TILESET_EXTERNAL 1u
#define ASE_TILESET_INSIDE 2u

// the colors of the palette of a sprite with 8 bits a pixel
#define ASE_COLORS 256u

// A walk over the bytes of a file: the bytes, the end that the walk must not pass, and its place. `failed` is 1 after a
// read past the end, and the place of the first such read stays in `at`
typedef struct
{
    const unsigned char *bytes;
    unsigned int end;
    unsigned int at;
    unsigned int failed;
} AseWalk;

// A frame: its time in milliseconds, then its cels in the table of the cels, in the order of their draw
typedef struct
{
    unsigned int duration;
    unsigned int cel_first;
    unsigned int cels;
} AseFrame;

// A layer, in the order of the file. `parent` is the place of its group, REDDO2D_NONE at the top. `shown` is 1 where
// the layer and each group above it are visible. `tileset` is of a tilemap layer alone
typedef struct
{
    unsigned int flags;
    unsigned int type;
    unsigned int level;
    unsigned int blend;
    unsigned int opacity;
    unsigned int tileset;
    unsigned int parent;
    unsigned int shown;
    unsigned int name_at;
    unsigned int name_length;
} AseLayer;

// A cel: its frame, its layer, its place, its z-index, its opacity and its type. `link` is the frame of a linked cel.
// Then come the type, the size and the bytes of its image. A linked cel has those of the cel at the end of its links.
// The size of a tilemap is in tiles, and its bytes begin at its count of bits for each tile. `at` is the place of the
// chunk in the file
typedef struct
{
    unsigned int frame;
    unsigned int layer;
    embed_i32 x;
    embed_i32 y;
    embed_i32 z;
    unsigned int opacity;
    unsigned int type;
    unsigned int link;
    unsigned int image;
    unsigned int width;
    unsigned int height;
    unsigned int data_at;
    unsigned int data_size;
    unsigned int at;
} AseCel;

// a tag: its first and its last frame, its direction, its count of repeats, and its name
typedef struct
{
    unsigned int from;
    unsigned int to;
    unsigned int direction;
    unsigned int repeat;
    unsigned int name_at;
    unsigned int name_length;
} AseTag;

// a slice: its flags, its name, and its keys in the table of the keys
typedef struct
{
    unsigned int flags;
    unsigned int name_at;
    unsigned int name_length;
    unsigned int key_first;
    unsigned int keys;
} AseSlice;

// A key of a slice, which holds from its frame to the next key. The box is x, y, width and height. The center and the
// pivot are from the corner of the box, 0 where the flags of the slice give none
typedef struct
{
    unsigned int frame;
    embed_i32 box[4];
    embed_i32 center[4];
    embed_i32 pivot[2];
} AseSliceKey;

// A tileset: its id, its flags, its count of tiles, the size of a tile, its base index and its name. Then the zlib data
// of its tiles in the file, or the external file and the id of the tileset there
typedef struct
{
    unsigned int id;
    unsigned int flags;
    unsigned int tiles;
    unsigned int width;
    unsigned int height;
    embed_i32 base;
    unsigned int name_at;
    unsigned int name_length;
    unsigned int data_at;
    unsigned int data_size;
    unsigned int file_id;
    unsigned int file_tileset;
} AseTileset;

// a palette chunk: the frame that holds it, its type, and the place and the size of its data
typedef struct
{
    unsigned int frame;
    unsigned int type;
    unsigned int data_at;
    unsigned int data_size;
} AsePalette;

// A chunk with no table of its own: its type, and the place and the size of its data. `of` is the place in the file of
// the chunk that a user data or a cel extra belongs to. It is 0 for the sprite, and for each other type
typedef struct
{
    unsigned int type;
    unsigned int at;
    unsigned int size;
    unsigned int of;
} AseChunk;

// the count of each table
typedef struct
{
    unsigned int frames;
    unsigned int layers;
    unsigned int cels;
    unsigned int tags;
    unsigned int slices;
    unsigned int slice_keys;
    unsigned int tilesets;
    unsigned int palettes;
    unsigned int chunks;
} AseCounts;

// A file of Aseprite: its bytes, the fields of its header, and its tables in one cell. `palette` is the palette of the
// frame `palette_frame`, after the first `palettes_put` chunks of the table. `at` is the byte of the last refusal
typedef struct
{
    const unsigned char *bytes;
    unsigned int length;
    unsigned int width;
    unsigned int height;
    unsigned int depth;
    unsigned int flags;
    unsigned int speed;
    unsigned int clear_index;
    AseCounts count;
    AseFrame *frames;
    AseLayer *layers;
    AseCel *cels;
    AseTag *tags;
    AseSlice *slices;
    AseSliceKey *slice_keys;
    AseTileset *tilesets;
    AsePalette *palettes;
    AseChunk *chunks;
    Color palette[ASE_COLORS];
    unsigned int palette_frame;
    unsigned int palettes_put;
    void *cell;
    unsigned int at;
} Aseprite;

// The `length` bytes at `bytes` read into the tables of `ase`, which the end gives back after any answer. The answer is
// a refusal of reddo2d_aseprite_imported, with the place of its byte in `at`
unsigned int aseprite_read(Aseprite *ase, const unsigned char *bytes, unsigned int length, const CellOwner *owner);
// the cell of the tables given back, where there is one
void aseprite_ended(Aseprite *ase, const CellOwner *owner);
// The palette of `ase` set to that of the frame `frame`: opaque black, then each palette chunk up to that frame
void aseprite_palette_set(Aseprite *ase, unsigned int frame);

#endif
