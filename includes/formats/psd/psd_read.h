// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd_read.h: the read of a PSD file of Adobe Photoshop, and of a PSB file, its form for large images. The files have 8
// bits for each channel, in the colors RGB or in gray. The bytes of the file stay in memory for the length of the read.
//
// The order of a read:
// - psd_read_opened gives the size of the image, its guides and the count of its layers.
// - psd_read_layers gives a record for each layer, from the lowest one up.
// - psd_read_pixels gives the pixels of one layer.
//
// A group takes two records. The lower one is PSD_READ_GROUP_END, and it has no name. The upper one is PSD_READ_GROUP,
// with the name of the group. The layers of the group stand between them.
//
// The read follows no length of the file past the end of its part. A file that asks for that gives PSD_READ_DAMAGED
// (psd_read.c)
#ifndef PSD_READ_H
#define PSD_READ_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct PsdReadCfg PsdReadCfg;

// The answers of a read. The first is a read that went. Then a file that is no PSD, a depth other than 8 bits, and
// colors other than RGB and gray. Last, a file whose bytes do not fit the format
#define PSD_READ_WHOLE 0u
#define PSD_READ_OTHER 1u
#define PSD_READ_DEPTH 2u
#define PSD_READ_COLORS 3u
#define PSD_READ_DAMAGED 4u
// the kinds of a record: a layer, the upper and the lower record of a group
#define PSD_READ_LAYER 0u
#define PSD_READ_GROUP 1u
#define PSD_READ_GROUP_END 2u
// The most pixels of a side of a PSB file. Then the bytes of a name at most, with its end: 255 units of UTF-16
#define PSD_READ_SIDE_MAX 300000u
#define PSD_READ_NAME 768u
// The planes of a layer: alpha, red, green, blue, and its mask. Then the parts of a pixel that a guide counts in
#define PSD_READ_PLANES 5u
#define PSD_READ_MASK 4u
#define PSD_READ_GUIDE_PARTS 32

// An open file: its bytes, the size of its image and the count of its records. `large` is 1 for a PSB, and `gray` for
// an image in gray. Then comes the first vertical guide and the first horizontal one. Each is its place in parts of a
// pixel, with 1 in `guided` where the file has it. Last are the place of the records and the end of their pixels
typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned int width;
    unsigned int height;
    unsigned int layers;
    unsigned int large;
    unsigned int gray;
    unsigned int guided[2];
    int guides[2];
    unsigned long long records;
    unsigned long long end;
} PsdReadFile;

// A rectangle in the image, which can be outside of it
typedef struct
{
    int left;
    int top;
    unsigned int width;
    unsigned int height;
} PsdReadRect;

// A record: its kind, its place and its name in UTF-8. `blend` is one of the PSD_* of psd.h, and a mode that they do
// not have is PSD_NORMAL. `opacity` goes to 255. `clipped` is 1 for a layer that the layer under it clips, and `shown`
// is 1 for one that shows.
//
// `masked` is 1 for a layer with a mask that is on. The mask has a place, and `outside` is its value out of that place.
// Then come the place and the bytes of each plane in the file, 0 for a plane that the layer does not have.
//
// Last are the place and the bytes of the id of its source in the file, for a smart object. Two smart objects of one
// source have the same bytes there. Both are 0 for another layer
typedef struct
{
    unsigned int kind;
    PsdReadRect place;
    unsigned int blend;
    unsigned int opacity;
    unsigned int clipped;
    unsigned int shown;
    unsigned int masked;
    PsdReadRect mask;
    unsigned int outside;
    unsigned long long at[PSD_READ_PLANES];
    unsigned long long bytes[PSD_READ_PLANES];
    unsigned long long source_at;
    unsigned long long source_bytes;
    char name[PSD_READ_NAME];
} PsdReadLayer;

// The `size` bytes at `bytes` opened as `file`. `file` reads them until its last use [BORROWS]. The answer is a
// PSD_READ_*
unsigned int psd_read_opened(const PsdReadCfg *args);
// the records of `file_read` into `layers`, which has room for `file_read->layers` of them
unsigned int psd_read_layers(const PsdReadCfg *args);
// the bytes of the room that the pixels of `layer_read` take
unsigned long long psd_read_room(const PsdReadCfg *args);
// The pixels of `layer_read` into `raster`, which has the size of its place, through the `room_bytes` bytes at `room`.
// The colors do not carry their alpha. The alpha takes the mask, and it does not take the opacity
unsigned int psd_read_pixels(const PsdReadCfg *args);
// The mask of `layer_read`, a group, on the alpha of the pixels of `raster`, which has the place `place_read` in the
// image. The room is as for the pixels. A group with no mask that is on changes nothing
unsigned int psd_read_masked(const PsdReadCfg *args);

struct PsdReadCfg
{
    const unsigned char *bytes;
    unsigned long long size;
    PsdReadFile *file;
    const PsdReadFile *file_read;
    PsdReadLayer *layers;
    const PsdReadLayer *layer_read;
    const PsdReadRect *place_read;
    Raster *raster;
    unsigned char *room;
    unsigned long long room_bytes;
};

typedef struct
{
    unsigned int (*opened)(const PsdReadCfg *args);
    unsigned int (*layers)(const PsdReadCfg *args);
    unsigned long long (*room)(const PsdReadCfg *args);
    unsigned int (*pixels)(const PsdReadCfg *args);
    unsigned int (*masked)(const PsdReadCfg *args);
} PsdReadNs;
EMBED_TABLE_LAYOUT(PsdReadNs, opened, layers, room, pixels, masked);
EMBED_TABLE_STORAGE PsdReadNs psd_read EMBED_UNUSED = {
    .opened = psd_read_opened,
    .layers = psd_read_layers,
    .room = psd_read_room,
    .pixels = psd_read_pixels,
    .masked = psd_read_masked,
};

#endif
