// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// psd.h: a stack of images written as the layers of a PSD file of Adobe Photoshop, 8 bits for each of red, green, blue
// and alpha. Each layer has the size of the file. The caller puts each layer, and holds one layer at a time.
//
// The order of a write:
// - The caller leaves psd_start bytes for the head and the records of the layers.
// - For each layer, from the lowest one up, it puts the channels, and the record goes to its own place.
// - The end and the merged image follow the last layer.
// - The head goes into its place last, as it holds the bytes of all layers (psd.c)
#ifndef PSD_H
#define PSD_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct PsdCfg PsdCfg;

// the most pixels of a side of a file, the most layers, and the most bytes of the name of a layer
#define PSD_SIDE_MAX 30000u
#define PSD_LAYERS_MAX 32767u
#define PSD_NAME_MAX 255u
// The bytes of the head, and the most bytes of the end. Then the most bytes of the record of a layer
#define PSD_HEAD_BYTES 44u
#define PSD_END_BYTES 5u
#define PSD_RECORD_BYTES 850u
// the channels of a layer: alpha, red, green and blue
#define PSD_CHANNELS 4u

// the encodings of a channel: its bytes with no code, the PackBits of each row, and one zlib stream
#define PSD_RAW 0u
#define PSD_RLE 1u
#define PSD_ZLIB 2u

// how a layer mixes with those under it
#define PSD_NORMAL 0u
#define PSD_ADDITIVE 1u
#define PSD_MULTIPLY 2u
#define PSD_SCREEN 3u

// The answers of a write. The first is a write that put its bytes. Then a value outside its range. Then bytes that do
// not fit the room, or a file past the 4 GiB of the format. Last, a pool with no cell for the deflate
#define PSD_WRITTEN 0u
#define PSD_RANGE 1u
#define PSD_LARGE 2u
#define PSD_NO_CELL 3u

// The bytes before the channels of the first layer, for `layers` layers whose names have `names` bytes at most. It is 0
// for a count or a length past its bound
unsigned long long psd_start(const PsdCfg *args);
// the place in the file of the record of the layer `layer`
unsigned long long psd_place(const PsdCfg *args);
// the room of the channels of one layer in the encoding `encoding`, and of the merged image. 0 is a size out of range
unsigned long long psd_layer_bound(const PsdCfg *args);
unsigned long long psd_merged_bound(const PsdCfg *args);
// The channels of `raster`, whose colors do not carry their alpha, put into `out`. The bytes of each channel go into
// `sizes`, and the bytes of them all into `size_out`. `level` is the level of the deflate, for PSD_ZLIB (deflate.h)
unsigned int psd_layer(const PsdCfg *args);
// The record of a layer put into `out`. `name` is its name, UTF-8, and `blend` how it mixes. `shown` is 1 for a layer
// that shows, and `sizes` has the bytes of its channels
unsigned int psd_record(const PsdCfg *args);
// The image that a reader with no layers shows, put into `out` from `raster`. Its rows have PackBits, or no code for
// the encoding PSD_RAW, as readers do not take a zlib stream there
unsigned int psd_merged(const PsdCfg *args);
// what goes between the last layer and the merged image, for `bytes` bytes of channels of all layers
unsigned int psd_end(const PsdCfg *args);
// the head, for the same `bytes`
unsigned int psd_head(const PsdCfg *args);

// Each write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal writes no count
struct PsdCfg
{
    unsigned int width;
    unsigned int height;
    unsigned int layers;
    unsigned int names;
    unsigned int encoding;
    unsigned int level;
    unsigned int layer;
    const char *name;
    unsigned int blend;
    unsigned int shown;
    unsigned int *sizes;
    const Raster *raster;
    unsigned long long bytes;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned long long (*start)(const PsdCfg *args);
    unsigned long long (*place)(const PsdCfg *args);
    unsigned long long (*layer_bound)(const PsdCfg *args);
    unsigned long long (*merged_bound)(const PsdCfg *args);
    unsigned int (*layer)(const PsdCfg *args);
    unsigned int (*record)(const PsdCfg *args);
    unsigned int (*merged)(const PsdCfg *args);
    unsigned int (*end)(const PsdCfg *args);
    unsigned int (*head)(const PsdCfg *args);
} PsdNs;
EMBED_TABLE_LAYOUT(PsdNs, start, place, layer_bound, merged_bound, layer, record, merged, end, head);
EMBED_TABLE_STORAGE PsdNs formats_psd EMBED_UNUSED = {
    .start = psd_start,
    .place = psd_place,
    .layer_bound = psd_layer_bound,
    .merged_bound = psd_merged_bound,
    .layer = psd_layer,
    .record = psd_record,
    .merged = psd_merged,
    .end = psd_end,
    .head = psd_head,
};

#endif
