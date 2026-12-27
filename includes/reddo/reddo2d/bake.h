// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake.h: the bake of a skeleton into the frames of an atlas. Each animation gives a frame at each step of the `fps` of
// the skeleton, and each frame is the size of the box of the head. The pose of a frame comes once (pose.h). Each
// `slot` in the draw order paints its attachment through the SVG paint into a layer. Then the blend row of the
// compositor tints the layer and blends it into the frame by the mode of the `slot`.
//
// A region of the art is a group of the SVG file, or a PNG part of the folder of the art. A region of inline shapes is
// a group of a small SVG document that the bake writes once. The trim cuts each frame to its covered pixels. The pack
// puts the frames on the skyline of the compositor, and gives each page to the caller. The atlas holds one region for
// each frame: the name of its animation and its index (bake.c, bake_art.c, bake_frame.c, bake_pack.c).
//
// An image of the art can have a companion: its normal map is the image `<path>_n`, and its mask is `<path>_m`. The
// bake then gives a page of normals and a page of masks for each of its pages, with the same places
// (bake_companion.c)
#ifndef REDDO2D_BAKE_H
#define REDDO2D_BAKE_H
#include "atlas.h"
#include "live.h"
#include "png_art.h"
#include "pose.h"
#include "skeleton.h"
#include "svg.h"

typedef struct Reddo2dBakeCfg Reddo2dBakeCfg;

// What a bake does with a region or a mesh whose image is in no art. It refuses, or it draws a picture at the size of
// the image. It takes red or black, as the setting `Missing images` of Spine gives them
#define REDDO2D_MISSING_REFUSED 0u
#define REDDO2D_MISSING_SHOWN 1u
#define REDDO2D_MISSING_BLACK 2u

// The side of a page where the caller gives none, as the texture packer of Spine takes it at most. Then the pixels
// between two frames of a page, as that packer pads them
#define REDDO2D_BAKE_SIDE 2048u
#define REDDO2D_BAKE_PADDING 2u
// The value of `setup` for a bake of the setup pose alone, with no frame of an animation
#define REDDO2D_BAKE_SETUP_ALONE 2u

// The call that takes the page `page` of a bake. Each pixel holds its colors multiplied by its alpha. The raster lasts
// until the call returns
typedef void (*Reddo2dBakePagePut)(void *context, unsigned int page, const Raster *raster);
// The kinds of a companion of a page: the normal map, then the mask
#define REDDO2D_COMPANION_NORMALS 0u
#define REDDO2D_COMPANION_MASK 1u
#define REDDO2D_COMPANIONS 2u
// The call that takes the companion `kind` of the page `page`, after the page itself. The bake multiplies no channel
// by an alpha. A normal map has an alpha of 255, and the alpha of a mask is a channel of its own. A pixel with no image
// has the flat normal, or white. The raster lasts until the call returns
typedef void (*Reddo2dBakeCompanionPut)(void *context, unsigned int kind, unsigned int page, const Raster *raster);
// The call that a bake makes before each frame, on the thread of the bake. 1 where the bake must stop there
typedef int (*Reddo2dBakeStopped)(void *context);

// A bone in a frame: the place of its origin, then the place of its tip one length along its matrix. Both are in the
// pixels of the frame before its trim, down from its top
typedef struct
{
    float x0;
    float y0;
    float x1;
    float y1;
} Reddo2dBakeBone;

// The outline of a `slot` in a frame, as the editor of Spine draws a path, a `boundingbox`, a clip, a mesh and a
// region. It holds the place of the `slot`, then the place of its attachment on show, REDDO2D_NONE where it shows no
// outline. Then come the type of the attachment, 1 for a closed path, and the color 0xRRGGBBAA of the attachment. Last
// come the place of its first vertex among the vertices of the frame, and the count of its vertices
typedef struct
{
    unsigned int slot;
    unsigned int attachment;
    unsigned int type;
    unsigned int closed;
    unsigned int color;
    unsigned int first;
    unsigned int count;
} Reddo2dBakeOutline;

// The image of an attachment: its name and its size in pixels. The name is the `path` of the attachment. A group of the
// art has the size of its covered pixels. The size is 0 by 0 for an attachment with no image. `box` is the box of the
// inline shapes of a region: x, y, width and height in the units of the attachment. It is all 0 for another attachment
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int width;
    unsigned int height;
    float box[4];
} Reddo2dBakeImage;

// The view of a pose bake. It holds the size of its frame in pixels, then the pixels of a unit. The place of the origin
// of the world in the frame comes last. An export draws a pose at any scale through it, and in any box
typedef struct
{
    unsigned int width;
    unsigned int height;
    float scale;
    float x;
    float y;
} Reddo2dBakeView;

// The frames of all the animations of `skeleton_read`: one for each step of its fps, and one at least for each. Where
// `setup` is 1, one more frame holds the setup pose
unsigned int reddo2d_bake_frames(const Reddo2dBakeCfg *args);
// The bytes of the cells that the bake of `skeleton_read` takes at most, for pages of `page_side`. They are the frame,
// its layer, its clip, and the records of the frames. Then they are a page, the text of the document of its shapes, the
// paint of the art, and the images of its meshes. An art with companions adds their raster and their frames.
//
// The tables of that document, and the cells of each paint, are not among them. The cells of the lanes are not among
// them too. A bake without those cells draws the same frames (bake_lane.c)
unsigned long long reddo2d_bake_bytes(const Reddo2dBakeCfg *args);
// The bake of `skeleton_read` in the skin `skin`, REDDO2D_NONE for the default skin alone. The art is the SVG document
// `art_read`, or the `parts_count` sorted PNG parts of `parts_read` with the raster of each file in `rasters`. Either
// can be EMBED_NULL. Each page goes to `page_put` with `context`, and `atlas` takes the pages and a region for each
// frame.
//
// Where `companion_put` is not EMBED_NULL, it takes the companions of each page with `context`. They are one page for
// each kind that an image of the skeleton has in the art. A normal turns with its image on the page.
//
// A pixel of one image has its texel whole, whatever the alpha of the color. A pixel of more than one has the mean of
// their texels by their shares of the color. The tint of a `slot` changes no companion. A skeleton that plays live and
// a pose bake give none.
//
// A frame draws at the whole scale `scale`, 1 where it is 0: each unit of the skeleton is that many pixels across and
// down. The places, the boxes and the pivots of the regions are in those pixels.
// The cells come from `owner` on the temporary tier and the movable tier, and each goes back before the bake returns.
//
// A `budget` of 0 sets no bound. The answer is REDDO2D_READ, or one of these refusals:
// - REDDO2D_RANGE for a skeleton with no size or no fps, or a size past a page.
// - REDDO2D_BUDGET where the bytes of the bake pass `budget`.
// - REDDO2D_NAME_UNKNOWN for a region whose image no group and no part has, at the line in `refused_out`.
// - REDDO2D_TABLE_FULL for frames past the room of the regions of the atlas. It is also for pages past the room of the
//   pages of the atlas, or past REDDO2D_PAGES.
// - REDDO2D_TEXT_LONG for the name of a region or of a page past REDDO2D_CHAIN_BYTES.
// - REDDO2D_NO_CELL where the pool has no cell, and the refusal of a paint at the line in `refused_out`.
// - REDDO2D_STOPPED where `stopped` is not EMBED_NULL and answered 1 with `context`. The bake then draws no more
// frames.
//
// Where `live` is not EMBED_NULL, the skeleton plays live, and `live` holds its tables at their counts (live.h). The
// bake then paints no frame. It fills the capsules and the joints of each frame instead. Each region still holds its
// pivot, its box, its root and its time, on a page of one clear pixel.
//
// Where `bones_out` is not EMBED_NULL, it takes each bone of each frame, the bones of a frame in the order of the
// skeleton. The frames are in the order of the bake, and the region of a frame holds its place in that order. Its room
// is the count of the frames times the count of the bones.
//
// Where `outlines_out` is not EMBED_NULL, it takes the outlines of each frame, and `places_out` takes their vertices.
// Each frame takes the count and the room of reddo2d_bake_outline_room, in the order of the bake.
//
// Where `images_out` is not EMBED_NULL, it takes the image of each attachment, in the order of the skeleton.
//
// Where `setup` is 1, the first frame of the bake is the setup pose, as the setup mode of Spine shows it. Its region
// has the name of the skeleton alone and the index 0. The constraints apply, and the physics moves nothing. Where
// `setup` is REDDO2D_BAKE_SETUP_ALONE, that frame is the only one
unsigned int reddo2d_bake_baked(const Reddo2dBakeCfg *args);
// The outlines of a frame of `skeleton_read`, in the order of the `slot` records. Each `slot` with a path, a
// `boundingbox`, a clip, a mesh or a region has one. The outline of a linked mesh is that of a mesh. The count of the
// outlines goes into `count_out`. The answer is the room of the vertices of a frame: for each of those `slot` records,
// the most vertices of its attachments (bake_outline.c)
unsigned int reddo2d_bake_outline_room(const Reddo2dBakeCfg *args);
// The outlines of the pose `pose_read` of `skeleton_read` into `outlines_out`, in the order and at the count that
// reddo2d_bake_outline_room gives. Their vertices go into `places_out` as x and y, after one another, at the whole
// scale `scale`. The room of `places_out` is twice the room of the vertices.
//
// The outline of a region is the corners of its image. A region that leaves out its size takes that of its image in
// `images_read`. Those are the `images` images of a bake, in the order of the skeleton. A region with no size has no
// corners (bake_outline.c)
void reddo2d_bake_outlined(const Reddo2dBakeCfg *args);

// A pose bake: a bake that stays open across calls, and draws one pose at a time. It holds the cell of the bake,
// EMBED_NULL where no pose bake is open. Then it holds the frame of the last pose, each pixel multiplied by its alpha.
// Last comes the box of the pixels with cover: left, top, width and height. The frame is the size of the box of the
// head at the scale, with no trim
typedef struct
{
    void *cell;
    Raster frame;
    unsigned int box[4];
} Reddo2dPoseBake;

// The pose bake `pose_bake` of `skeleton_read` begun, with its art and its scale as for a bake. The pose bake finds the
// kind of each region and reads the document of the inline shapes. It finds the box of each group of the art, and lays
// the images of the meshes. Each of these comes once, and stays until the end of the pose bake.
//
// Where `view_read` is not EMBED_NULL, the frame has the size of that view, and `scale` and the box of the head do
// nothing. Where `images_out` is not EMBED_NULL, it takes the image of each attachment, as for a bake.
//
// The cells come from `owner` on the persistent tier, as the pose bake outlasts the call. The skeleton and the art stay
// in place until the end of the pose bake. The answer is REDDO2D_READ, or a refusal as the bake gives it, at the line
// in `refused_out`. A refusal gives back each cell, and the pose bake stays closed
//
// Where `culled` is 1, the bake leaves out a region or a triangle of a mesh that shows its back.
//
// The images go by `smoothing`, a word of RASTER_SMOOTHED (raster_smooth.h), 0 for none. `samples` is the count of the
// samples of a pixel at the edges of a mesh: 2, 4, 8 or 16. Any other count is one sample
unsigned int reddo2d_bake_pose_begun(const Reddo2dBakeCfg *args);
// The pose `pose_read` drawn into the frame of the pose bake `pose_bake`, as a frame of a bake draws. The pose is a
// pose of the world of the skeleton of the pose bake, from the root of the frame (pose.h). The draw first clears the
// box of the last pose. Then the box takes the pixels with cover, 0 by 0 where no pixel has cover. Where `view_read` is
// not EMBED_NULL, the pose draws at the scale and the place of that view, and its size does nothing. The answer is
// REDDO2D_READ, or the refusal of a paint at the line in `refused_out`
unsigned int reddo2d_bake_posed(const Reddo2dBakeCfg *args);
// The image of the attachment `attachment` of the pose bake `pose_bake` into `image_out`. Its pixels stay until the end
// of the pose bake. An attachment that is no mesh gives an image with no pixels (bake_mesh.c)
void reddo2d_bake_image(const Reddo2dBakeCfg *args);
// The image of the attachment `attachment` of the pose bake `pose_bake` drawn alone into the raster `image_out` of the
// caller, whose pixels it clears first. The middle of the image is the middle of the raster. The image has the size
// that its attachment gives times `scale`, 1 where that is 0, and gets smaller until it fits.
//
// Each pixel holds its colors multiplied by its alpha. `box_out` takes the left, the top, the width and the height of
// the pixels with cover. They are 0 for an attachment with no image. The answer is REDDO2D_READ, REDDO2D_RANGE for a
// closed pose bake or no such attachment, or the refusal of the paint (bake_picture.c)
unsigned int reddo2d_bake_pictured(const Reddo2dBakeCfg *args);
// the cells of the pose bake `pose_bake` given back to `owner`, and the pose bake closed. A closed pose bake does
// nothing
void reddo2d_bake_pose_ended(const Reddo2dBakeCfg *args);

struct Reddo2dBakeCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dSvgDocument *art_read;
    const Reddo2dPngPart *parts_read;
    unsigned int parts_count;
    const Raster *const *rasters;
    unsigned int skin;
    unsigned int page_side;
    unsigned int scale;
    unsigned long long budget;
    Reddo2dAtlas *atlas;
    Reddo2dBakePagePut page_put;
    Reddo2dBakeCompanionPut companion_put;
    Reddo2dBakeStopped stopped;
    void *context;
    const CellOwner *owner;
    unsigned int *refused_out;
    Reddo2dLive *live;
    Reddo2dBakeBone *bones_out;
    Reddo2dBakeOutline *outlines_out;
    float *places_out;
    Reddo2dBakeImage *images_out;
    const Reddo2dBakeImage *images_read;
    unsigned int images;
    unsigned int *count_out;
    unsigned int setup;
    Reddo2dPoseBake *pose_bake;
    const Reddo2dBakeView *view_read;
    const Reddo2dPose *pose_read;
    unsigned int attachment;
    Raster *image_out;
    unsigned int *box_out;
    unsigned int smoothing;
    unsigned int samples;
    unsigned int missing;
    unsigned int culled;
};

typedef struct
{
    unsigned int (*frames)(const Reddo2dBakeCfg *args);
    unsigned long long (*bytes)(const Reddo2dBakeCfg *args);
    unsigned int (*baked)(const Reddo2dBakeCfg *args);
    unsigned int (*pose_begun)(const Reddo2dBakeCfg *args);
    unsigned int (*posed)(const Reddo2dBakeCfg *args);
    void (*pose_ended)(const Reddo2dBakeCfg *args);
    unsigned int (*outline_room)(const Reddo2dBakeCfg *args);
    void (*outlined)(const Reddo2dBakeCfg *args);
    void (*image)(const Reddo2dBakeCfg *args);
    unsigned int (*pictured)(const Reddo2dBakeCfg *args);
} Reddo2dBakeNs;
EMBED_TABLE_LAYOUT(Reddo2dBakeNs, frames, bytes, baked, pose_begun, posed, pose_ended, outline_room, outlined, image,
                   pictured);
EMBED_TABLE_STORAGE Reddo2dBakeNs reddo2d_bake EMBED_UNUSED = {
    .frames = reddo2d_bake_frames,
    .bytes = reddo2d_bake_bytes,
    .baked = reddo2d_bake_baked,
    .pose_begun = reddo2d_bake_pose_begun,
    .posed = reddo2d_bake_posed,
    .pose_ended = reddo2d_bake_pose_ended,
    .outline_room = reddo2d_bake_outline_room,
    .outlined = reddo2d_bake_outlined,
    .image = reddo2d_bake_image,
    .pictured = reddo2d_bake_pictured,
};

#endif
