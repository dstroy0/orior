// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_internal.h: what the sources of the bake share. That is the measure of a bake, the state of one bake, the region
// of each attachment, and the record of each frame. Then it is the art of the bake, the draw of one frame, and the
// pack of the frames. The sources of the bake alone include this (bake.c, bake_art.c, bake_frame.c, bake_pack.c).
//
// The bake does each piece of work once. The art finds the kind of each region once, and paints each group of the art
// once. The setup pose comes once, and each frame starts from a copy of it. The layer, the frame and the cover start
// clear, and each use clears only the box that it covered
#ifndef REDDO2D_BAKE_INTERNAL_H
#define REDDO2D_BAKE_INTERNAL_H
#include "../../codecs/blake3/blake3.h"
#include "../../compositor/compositor.h"
#include "../../platform/platform.h"
#include "bake.h"
#include "pose.h"
#include "svg_file.h"

// The parts of the cell of a bake. They are the bake, the frame, the layer and the cover. Then come the points of
// the clip, its crossings and their scratch, and its counts. Then come the regions and the frames. Last come the
// places of the vertices of a mesh, and the triangles of all the meshes
#define BAKE_PARTS 12u

// The kinds of a region: none, inline shapes, a PNG part, and a group of the SVG art. Then come the image of a mesh
// from a group of the SVG art, and from a PNG part
#define BAKE_NONE 0u
#define BAKE_SHAPES 1u
#define BAKE_PART 2u
#define BAKE_GROUP 3u
#define BAKE_MESH_GROUP 4u
#define BAKE_MESH_PART 5u

// The ints that the paint of the art keeps for each group. The first is 1 after the paint of the group, and its box
// follows. Then comes 1 where a mesh takes its pixels. Last is the place of its pixels in the text of the images of the
// meshes, in pixels
#define BAKE_GROUP_INTS 7u
#define BAKE_GROUP_MESH 5u
#define BAKE_GROUP_KEPT 6u

// the lanes of a bake at most, half of the regions of the temporary tier
#define BAKE_LANES 8u

// the point attachments of a frame that its record keeps, as two feet and two more. The frame leaves out the rest
#define BAKE_POINTS 4u

// the whole scale of a bake: its `scale`, 1 where it is 0
unsigned int bake_scale(const Reddo2dBakeCfg *args);

// The measure of a bake, which the bake takes once. It holds the side of a page, the size of a frame, the frames, and
// the points of the largest clip. Then it holds the vertices of the largest mesh, and the triangles of all the meshes.
// Last it holds the bytes of each part of the cell, of the cell, of the text of the shapes, and of the whole bake
typedef struct
{
    unsigned int side;
    unsigned int width;
    unsigned int height;
    unsigned int frames;
    unsigned int points;
    unsigned int vertices;
    unsigned int triangles;
    unsigned long long parts[BAKE_PARTS];
    unsigned long long cell;
    unsigned long long text;
    unsigned long long whole;
} BakeMeasure;

// The region of an attachment. It holds its kind, and the place of its group in the art or of its part among the parts.
// It holds the document that draws it and the run of its shapes, NULL for an attachment that does not draw. Then comes
// the transform from the units of the run to the units of the bone, as the keys of the attachment place it. The reach
// of a PNG part is half its width and half its height in the units of the run, and 0 for each other kind.
//
// A mesh holds its image instead, and the place of the pixels of a group in the text of the images. Then comes the
// place of its first triangle in the triangles of the bake. A linked mesh takes the triangles of its parent. Last come
// the first of the capsules of a live skeleton and their count
typedef struct
{
    unsigned int kind;
    unsigned int source;
    const Reddo2dSvgDocument *document;
    unsigned int first_shape;
    unsigned int shapes;
    VectorTransform local;
    float reach[2];
    Raster image;
    unsigned int image_place;
    unsigned int first_triangle;
    unsigned int first_capsule;
    unsigned int capsules;
} BakeRegion;

// A frame. It holds its animation and its index, and the box of its covered pixels in the frame. It holds the digest of
// those pixels, and the place of the root in the frame. It holds the box of its boundingbox attachments where it has
// one: left, top, right and bottom.
//
// Then come its point attachments, each with its slot and its place in the units of the skeleton. The place across of
// its root and of the root of the next frame follow. Then come its page and its place on the page. Last comes 1 where
// the frame takes the place of a frame with the same pixels, as the `alias` of the packer of Spine does
typedef struct
{
    unsigned int animation;
    unsigned int index;
    unsigned int left;
    unsigned int top;
    unsigned int width;
    unsigned int height;
    unsigned char digest[BLAKE3_BYTES];
    float pivot_x;
    float pivot_y;
    unsigned int has_box;
    float box[4];
    unsigned int points;
    unsigned int point_slot[BAKE_POINTS];
    float point_x[BAKE_POINTS];
    float point_y[BAKE_POINTS];
    unsigned int has_root;
    float root[2];
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int alias;
} BakeFrame;

// a frame in the order of the pack: its height, its width and the digest of its pixels, then its place among the frames
typedef struct
{
    unsigned int height;
    unsigned int width;
    unsigned char digest[BLAKE3_BYTES];
    unsigned int frame;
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

// A bake. It holds its call, its measure, its skeleton, the size of a frame and its scale. It holds the document of the
// inline shapes and of the PNG parts, with the raster of each of its shapes. It holds the region of each attachment,
// the setup pose, and the pose of a frame. It holds the frame and the layer of a `slot`, each multiplied by its alpha,
// and the cover of the clip with its work.
//
// Then come the records of the frames. The bake keeps no pixels of a frame. The pack draws each frame again onto its
// page (bake.c).
//
// Then come the meshes. The paint of the art puts the pixels of each group that a mesh takes onto a text of the movable
// tier. After the paint, one cell of the temporary tier takes them whole. The places of the vertices of a mesh and the
// triangles of all the meshes are parts of the cell of the bake.
//
// Then come the lanes of the bake, which draw its frames at the same time (bake_lane.c). `whole` is the bake that a
// lane is a copy of, and the bake itself for the first lane. `room` is the room of the paint of a lane (svg.h), NULL
// where the paint takes its own cells. `reach` is the left, the top, the right and the bottom of what the blends of
// the frame wrote, and a right of 0 is nothing.
//
// A pose bake outlasts the call that began it. Thus its bake holds a copy of that call and of its measure, and its call
// and its measure point to them. The refusal of a paint of a pose bake goes into its own line
typedef struct Bake Bake;
struct Bake
{
    const Reddo2dBakeCfg *args;
    const BakeMeasure *measure;
    Reddo2dBakeCfg held_args;
    BakeMeasure held_measure;
    unsigned int refused;
    const Reddo2dSkeleton *skeleton;
    unsigned int width;
    unsigned int height;
    float scale;
    Reddo2dSvgFile shapes;
    char *shapes_text;
    const Raster **images;
    BakeRegion *regions;
    Reddo2dPose setup;
    Reddo2dPose pose;
    Reddo2dPhysics physics;
    Reddo2dTrackEntry track;
    Raster frame;
    Raster layer;
    float *cover;
    BakeClip clip;
    BakeFrame *frames;
    unsigned int frames_count;
    unsigned int outlines;
    unsigned int outline_room;
    PlatformText mesh_text;
    Color *mesh_pixels;
    float *positions;
    embed_u32 *triangles;
    const Bake *whole;
    Bake *lanes[BAKE_LANES];
    unsigned int lanes_count;
    void *lanes_cell;
    void *room;
    unsigned int reach[4];
};

// The place of a lane among the `count` lanes of a pass. Then come the page that the pass fills and its raster, and the
// word of the end of the pass (bake_lane.c)
typedef struct
{
    unsigned int at;
    unsigned int count;
    unsigned int page;
    Raster *page_raster;
    void *ends;
} BakeLane;

// A place of a turn in degrees and a scale at x, y, as a transform. A point goes through the scale, the turn, then
// the move
VectorTransform bake_placed(float x, float y, float rotation, float scale_x, float scale_y);
// The box of the covered pixels of `raster` into `box`: left, top, width and height. No pixel outside the box `within`
// has cover, and NULL is the whole raster. The rows go through memor.run and memor.run_last. 1, or 0 where no pixel
// has a covered byte
unsigned int bake_covered(const Raster *raster, const unsigned int *within, unsigned int *box);
// the box `box` of `raster` made clear again, one row at a time
void bake_cleared(const Raster *raster, const unsigned int *box);
// the bytes of the text of the document of the inline shapes and the PNG parts of `skeleton`, at most
unsigned long long bake_art_bytes(const Reddo2dSkeleton *skeleton);
// The kind of the region of each attachment, found once. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN for a
// region whose image no group and no part has, with the line of its attachment in `refused_out`
unsigned int bake_kinds_found(Bake *bake);
// The document of the inline shapes and of the PNG parts, and the region of each attachment (bake_art.c). The answer
// is REDDO2D_READ, or a refusal of the read of the document or of the paint of a group
unsigned int bake_art_made(Bake *bake);
// the image of each attachment into `images_out` of the call of the bake, after bake_art_made (bake_art.c)
void bake_images_put(const Bake *bake);
// the cells of the art given back
void bake_art_ended(Bake *bake);
// The vertices of the largest mesh of `skeleton`, and the triangles of all its meshes into `triangles_out`
// (bake_mesh.c)
unsigned int bake_mesh_vertices(const Reddo2dSkeleton *skeleton, unsigned int *triangles_out);
// the bytes of the images of the meshes of `args` at most, and of the one copy of them
unsigned long long bake_mesh_image_bytes(const Reddo2dBakeCfg *args);
// The kind and the image of the region of each mesh and each linked mesh. The answer is REDDO2D_READ, or
// REDDO2D_NAME_UNKNOWN for a mesh whose image no group and no part has, with the line of its attachment in
// `refused_out`
unsigned int bake_mesh_kinds_found(Bake *bake);
// The box `box` of the group of the art in `raster` put on the text of the images of the meshes. Its place in pixels
// goes into `place_out`. The answer is REDDO2D_READ, or REDDO2D_NO_CELL where the text cannot grow
unsigned int bake_mesh_kept(Bake *bake, const Raster *raster, const unsigned int *box, unsigned int *place_out);
// The triangles of the meshes as places of vertices, and the image of each mesh of a group from the text of the images.
// The answer is REDDO2D_READ, or REDDO2D_NO_CELL
unsigned int bake_meshes_made(Bake *bake);
// the cells of the meshes given back
void bake_meshes_ended(Bake *bake);
// The pose of the bake at the time `time` in seconds since the start of the animation `animation` (bake_frame.c). The
// track of the bake steps to that time, with its physics. The animation REDDO2D_NONE gives the setup pose with no
// physics
void bake_pose_stepped(Bake *bake, unsigned int animation, double time);
// The frame `index` of the animation `animation` drawn at the time `time`, and trimmed into its record. The digest of
// its pixels goes on the record, and the frame then goes clear. The answer is REDDO2D_READ, or a refusal of a paint
unsigned int bake_frame_drawn(Bake *bake, unsigned int animation, unsigned int index, double time);
// The pose of the bake drawn again for the record `frame`. The box of the record then goes onto `page` at the place of
// the record, and the frame goes clear. The answer is REDDO2D_READ, or a refusal of a paint
unsigned int bake_frame_placed(Bake *bake, const BakeFrame *frame, Raster *page);
// The frames of the page `page` drawn again onto `page_raster` (bake.c). Each animation with a frame on the page runs
// again from its start to its last frame on the page. The answer is REDDO2D_READ, or a refusal of a paint
unsigned int bake_page_drawn(Bake *bake, unsigned int page, Raster *page_raster);
// The lanes of the bake begun: a lane for each processor, BAKE_LANES at most. A live bake, a bake of one frame, and a
// bake whose lanes find no cell have one lane (bake_lane.c)
void bake_lanes_begun(Bake *bake);
// `run` run on each lane at the same time, for the page `page` onto `page_raster` where the pass fills a page. The
// count of the frames of a lane is the place of its next frame. The answer is REDDO2D_READ, or the refusal of the first
// frame that refused. Where the lanes find no cell for their paints, one lane runs the pass again
unsigned int bake_lanes_ran(Bake *bake, unsigned int (*run)(Bake *bake, const BakeLane *lane), unsigned int page,
                            Raster *page_raster);
// REDDO2D_STOPPED where the lane must not draw its next frame: the caller stops the bake, or a frame before it refused.
// Else REDDO2D_READ
unsigned int bake_lane_asked(const Bake *bake, const BakeLane *lane);
// the cell of the lanes given back
void bake_lanes_ended(Bake *bake);
// The pose of the bake drawn into its frame, with no trim (bake_frame.c). The box of its pixels with cover goes into
// `box`, 0 by 0 where no pixel has cover. The answer is REDDO2D_READ, or the refusal of a paint
unsigned int bake_frame_posed(Bake *bake, unsigned int *box);
// A cell of `bytes` from the owner of the call. A pose bake outlasts the call, and takes the persistent tier. Each
// other bake takes the temporary tier (bake.c)
void *bake_cell_taken(const Reddo2dBakeCfg *args, size_t bytes);
// The light color of the `slot` `slot` and its attachment, BGRA multiplied by its alpha (bake_frame.c)
embed_u32 bake_light(const Reddo2dPoseSlot *slot, const Reddo2dAttachment *attachment);
// The capsules of each attachment of a live skeleton, through the place of its keys (bake_live.c)
void bake_live_made(Bake *bake);
// The joint of each `slot` of the pose of a live skeleton, and the draw order, into the frame `frame` of its tables
void bake_live_posed(Bake *bake, unsigned int frame);
// The frames packed on pages, each page given to the caller, and the atlas made (bake_pack.c). The answer is
// REDDO2D_READ, REDDO2D_TABLE_FULL past REDDO2D_PAGES, REDDO2D_TEXT_LONG, or REDDO2D_NO_CELL
unsigned int bake_packed(Bake *bake);

#endif
