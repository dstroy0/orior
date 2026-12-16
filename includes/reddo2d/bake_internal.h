// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_internal.h: what the sources of the bake share. That is the measure of a bake, the state of one bake, the region
// of each attachment, and the record of each frame. Then it is the art of the bake, the draw of one frame, and the
// pack of the frames. The sources of the bake alone include this (bake.c, bake_art.c, bake_frame.c, bake_pack.c).
//
// The bake does each piece of work once. The art finds the kind of each region once, and paints each group of the art
// once. The setup pose comes once, and each frame starts from a copy of it. The layer, the frame and the cover start
// clear, and each use clears only the box that it covered
#ifndef REDDO2D_BAKE_INTERNAL_H
#define REDDO2D_BAKE_INTERNAL_H
#include "../codecs/blake3/blake3.h"
#include "../compositor/compositor.h"
#include "../platform/platform.h"
#include "bake.h"
#include "pose.h"
#include "svg_file.h"

// The parts of the cell of a bake. They are the bake, the frame, the layer and the cover. Then come the points of
// the clip, its crossings and their scratch, and its counts. Last come the regions and the frames
#define BAKE_PARTS 10u

// the kinds of a region: none, inline shapes, a PNG part, and a group of the SVG art
#define BAKE_NONE 0u
#define BAKE_SHAPES 1u
#define BAKE_PART 2u
#define BAKE_GROUP 3u

// The measure of a bake, which the bake takes once. It holds the side of a page, the size of a frame, the frames, and
// the points of the largest clip. Then it holds the bytes of each part of the cell, of the cell, of the text of the
// shapes, and of the whole bake
typedef struct
{
    unsigned int side;
    unsigned int width;
    unsigned int height;
    unsigned int frames;
    unsigned int points;
    unsigned long long parts[BAKE_PARTS];
    unsigned long long cell;
    unsigned long long text;
    unsigned long long whole;
} BakeMeasure;

// The region of an attachment. It holds its kind, and the place of its group in the art or of its part among the parts.
// It holds the document that draws it and the run of its shapes, NULL for an attachment that does not draw. Last comes
// the transform from the units of the run to the units of the bone, as the keys of the attachment place it
typedef struct
{
    unsigned int kind;
    unsigned int source;
    const Reddo2dSvgDocument *document;
    unsigned int first_shape;
    unsigned int shapes;
    VectorTransform local;
} BakeRegion;

// A frame. It holds its animation and its index, and the box of its covered pixels in the frame. It holds the place of
// its pixels in the text of the pixels, their digest, and the place of the root in the frame. It holds the box of its
// boundingbox attachments where it has one: left, top, right and bottom. Last come its page and its place on the page
typedef struct
{
    unsigned int animation;
    unsigned int index;
    unsigned int left;
    unsigned int top;
    unsigned int width;
    unsigned int height;
    unsigned long long pixels;
    unsigned char digest[BLAKE3_BYTES];
    float pivot_x;
    float pivot_y;
    unsigned int has_box;
    float box[4];
    unsigned int page;
    unsigned int x;
    unsigned int y;
} BakeFrame;

// A frame in the order of the pack: its height, its width and the digest of its pixels, then its place among the
// frames. After the pack it holds its page, REDDO2D_PAGES for a frame with the pixels of a frame before it
typedef struct
{
    unsigned int height;
    unsigned int width;
    unsigned char digest[BLAKE3_BYTES];
    unsigned int frame;
    unsigned int page;
} BakeOrder;

// The work of the clip of a frame: the outline of its polygon, and the room of the fill of its cover. The polygon has
// `points_room` points at most. The box of its cover holds its left, top, right and bottom in pixels of the frame
typedef struct
{
    VectorPoint *points;
    unsigned int ends[1];
    unsigned char closed[1];
    unsigned int points_room;
    VectorCrossing *crossings;
    VectorCrossing *scratch;
    unsigned char *counts;
    unsigned int box[4];
} BakeClip;

// A bake. It holds its call, its measure, its skeleton and the size of a frame. It holds the document of the inline
// shapes and of the PNG parts, with the raster of each of its shapes. It holds the region of each attachment, the setup
// pose, and the pose of a frame. It holds the frame and the layer of a `slot`, each multiplied by its alpha, and the
// cover of the clip with its work. Last come the frames and the text of the movable tier that holds their pixels
typedef struct
{
    const Reddo2dBakeCfg *args;
    const BakeMeasure *measure;
    const Reddo2dSkeleton *skeleton;
    unsigned int width;
    unsigned int height;
    Reddo2dSvgFile shapes;
    char *shapes_text;
    const GuiRaster **images;
    BakeRegion *regions;
    Reddo2dPose setup;
    Reddo2dPose pose;
    GuiRaster frame;
    GuiRaster layer;
    float *cover;
    BakeClip clip;
    BakeFrame *frames;
    unsigned int frames_count;
    PlatformText pixels;
} Bake;

// A place of a turn in degrees and a scale at x, y, as a transform. A point goes through the scale, the turn, then
// the move
VectorTransform bake_placed(float x, float y, float rotation, float scale_x, float scale_y);
// The box of the covered pixels of `raster` into `box`: left, top, width and height. The rows go through memor.run
// and memor.run_last. 1, or 0 where no pixel has a covered byte
unsigned int bake_covered(const GuiRaster *raster, unsigned int *box);
// the box `box` of `raster` made clear again, one row at a time
void bake_cleared(const GuiRaster *raster, const unsigned int *box);
// the bytes of the text of the document of the inline shapes and the PNG parts of `skeleton`, at most
unsigned long long bake_art_bytes(const Reddo2dSkeleton *skeleton);
// The kind of the region of each attachment, found once. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN for a
// region whose image no group and no part has, with the line of its attachment in `refused_out`
unsigned int bake_kinds_found(Bake *bake);
// The document of the inline shapes and of the PNG parts, and the region of each attachment (bake_art.c). The answer
// is REDDO2D_READ, or a refusal of the read of the document or of the paint of a group
unsigned int bake_art_made(Bake *bake);
// the cells of the art given back
void bake_art_ended(Bake *bake);
// The frame `index` of the animation `animation` at `time` in seconds drawn, trimmed, and put on the text of the
// pixels (bake_frame.c). The answer is REDDO2D_READ, or a refusal of a paint or of the text
unsigned int bake_frame_drawn(Bake *bake, unsigned int animation, unsigned int index, double time);
// The frames packed on pages, each page given to the caller, and the atlas made (bake_pack.c). The answer is
// REDDO2D_READ, REDDO2D_TABLE_FULL past REDDO2D_PAGES, REDDO2D_TEXT_LONG, or REDDO2D_NO_CELL
unsigned int bake_packed(Bake *bake);

#endif
