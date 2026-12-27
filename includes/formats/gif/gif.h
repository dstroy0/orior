// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gif.h: rasters written as the frames of a GIF file. The caller puts the head, then each frame, then the end, and
// thus holds one frame at a time. Each frame has a palette of its own. A frame whose colors all fit in the palette
// keeps each color exactly.
//
// The raster takes premultiplied pixels, whose colors carry their alpha. A pixel of a GIF file is opaque or empty, and
// the ground says what a pixel between the two becomes (gif.c)
#ifndef GIF_H
#define GIF_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct GifCfg GifCfg;

// the most pixels of a side of a frame that the write takes
#define GIF_SIDE_MAX 16384u
// the fewest and the most colors of a palette, the empty one among them
#define GIF_COLORS_MIN 2u
#define GIF_COLORS_MAX 256u
// the full strength of a dither, and the longest delay in hundredths of a second
#define GIF_DITHER_FULL 100u
#define GIF_DELAY_MAX 65535u
// the room that the head takes at most, and the room of the end
#define GIF_HEAD_BYTES 32u
#define GIF_END_BYTES 1u

// The grounds of a frame:
// - GIF_GROUND_EMPTY keeps empty pixels. A translucent pixel is opaque or empty, by its alpha and the alpha dither.
// - GIF_GROUND_MATTE keeps empty pixels. A translucent pixel is opaque over the ground's color.
// - GIF_GROUND_FULL puts each pixel over the ground's color, and no pixel is empty.
#define GIF_GROUND_EMPTY 0u
#define GIF_GROUND_MATTE 1u
#define GIF_GROUND_FULL 2u

// The ways to dither the alpha. A diffusion shares the error of a pixel with the pixels after it. A pattern compares
// each pixel with its place in a square of 8 by 8. A noise compares each pixel with a number of its own
#define GIF_ALPHA_DIFFUSION 0u
#define GIF_ALPHA_PATTERN 1u
#define GIF_ALPHA_NOISE 2u
// The range of the alpha that a dither spreads. A compressed range is half as wide round the middle, and thus more of
// the translucent pixels go apart. An expanded range is twice as wide, and thus fewer do
#define GIF_ALPHA_NORMAL 0u
#define GIF_ALPHA_COMPRESS 1u
#define GIF_ALPHA_EXPAND 2u
// The most quality of a palette, and that of a call with 0. Below it the palette comes from a part of the pixels. Above
// it, each color of the palette moves to the mean of the pixels that are nearest to it
#define GIF_QUALITY_MOST 10u
#define GIF_QUALITY_DEFAULT 8u

// The answers of a write. The first is a write that put its bytes. Then a value outside its range, and bytes that do
// not fit the room. Last, a write with no cell for its work
#define GIF_WRITTEN 0u
#define GIF_RANGE 1u
#define GIF_LARGE 2u
#define GIF_NO_CELL 3u

// The head of a file of frames of `width` by `height` put into `out`. Where `forever` is 1, the frames repeat with no
// end. The answer is GIF_WRITTEN, GIF_RANGE for a side of 0 or past GIF_SIDE_MAX, or GIF_LARGE for a room below
// GIF_HEAD_BYTES
unsigned int gif_head(const GifCfg *args);
// the bytes that a frame of `width` by `height` takes at most, 0 where a side is 0 or past GIF_SIDE_MAX
unsigned long long gif_frame_bound(const GifCfg *args);
// The raster put into `out` as a frame that stays for `delay` hundredths of a second. Its size is `width` by `height`.
// The palette holds `colors` colors at most. The call takes its cell from `owner` and gives it back before it returns.
//
// An alpha below `alpha_threshold` makes the pixel empty before the ground. Each dither is a strength from 0 to
// GIF_DITHER_FULL. `alpha_type` and `alpha_option` are the way and the range of the alpha dither. `quality` is from 1
// to GIF_QUALITY_MOST, with 0 for the default.
//
// Where `shown` is not EMBED_NULL, each of its pixels takes the color that a reader of the file shows. It has the size
// of the frame, and it can be `raster`.
//
// The answer is GIF_WRITTEN, or why not:
// - GIF_RANGE for a value outside its range.
// - GIF_LARGE for a room below the bound of the frame.
// - GIF_NO_CELL where the pool has no cell for the work.
unsigned int gif_frame(const GifCfg *args);
// the end of the file put into `out`: GIF_WRITTEN, or GIF_LARGE for a room of 0
unsigned int gif_end(const GifCfg *args);

// Each write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal writes no count
struct GifCfg
{
    unsigned int width;
    unsigned int height;
    int forever;
    const Raster *raster;
    Raster *shown;
    unsigned int colors;
    unsigned int color_dither;
    unsigned int alpha_threshold;
    unsigned int alpha_dither;
    unsigned int alpha_type;
    unsigned int alpha_option;
    unsigned int quality;
    unsigned int ground_kind;
    Color ground;
    unsigned int delay;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*head)(const GifCfg *args);
    unsigned long long (*frame_bound)(const GifCfg *args);
    unsigned int (*frame)(const GifCfg *args);
    unsigned int (*end)(const GifCfg *args);
} GifNs;
EMBED_TABLE_LAYOUT(GifNs, head, frame_bound, frame, end);
EMBED_TABLE_STORAGE GifNs formats_gif EMBED_UNUSED = {
    .head = gif_head,
    .frame_bound = gif_frame_bound,
    .frame = gif_frame,
    .end = gif_end,
};

#endif
