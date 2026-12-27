// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_ghost.h: the ghosts of the `Ghosting` view of Spine. The calls list them, lay their images on one layer, and
// make the lines of Xray and Motion Vectors. They hold no state (skeleton_ghost.c)
#ifndef R2D_SKELETON_GHOST_H
#define R2D_SKELETON_GHOST_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/graphics/raster/raster.h"
#include "../../../includes/reddo/reddo2d/bake.h"
#include "../sheets/sheets.h"
#include "skeleton_sheet_key.h"

// The `Ghosting` view of Spine. Its sections are Frames, Keys and Motion Vectors. The checks of a section are Before,
// After and, for Frames alone, Current. Each section has a color for Before and one for After. Frames and Keys have two
// selects each: how a ghost shows its images, and how it shows its outline
#define R2D_SKELETON_GHOST_FRAMES 0u
#define R2D_SKELETON_GHOST_KEYS 1u
#define R2D_SKELETON_GHOST_MOTION 2u
#define R2D_SKELETON_GHOST_SECTIONS 3u
#define R2D_SKELETON_GHOST_BEFORE 0u
#define R2D_SKELETON_GHOST_AFTER 1u
#define R2D_SKELETON_GHOST_CURRENT 2u
#define R2D_SKELETON_GHOST_CHECKS 3u
#define R2D_SKELETON_GHOST_COLORS (2u * R2D_SKELETON_GHOST_SECTIONS)
#define R2D_SKELETON_GHOST_LOOKS 4u
// the ways of a select: none, then Images or Silhouette, then Solid or Xray
#define R2D_SKELETON_GHOST_NONE 0u
#define R2D_SKELETON_GHOST_IMAGES 1u
#define R2D_SKELETON_GHOST_SOLID 2u
#define R2D_SKELETON_GHOST_SILHOUETTE 1u
#define R2D_SKELETON_GHOST_XRAY 2u
#define R2D_SKELETON_GHOST_WAYS 3u
// The sliders: three for each section, which are the frames before, the frames after and the step. The third one of
// Motion Vectors is the threshold in pixels. Then come the X offset and the Y offset in pixels for each frame
#define R2D_SKELETON_GHOST_SECTION_SLIDERS 3u
#define R2D_SKELETON_GHOST_OFFSETS (R2D_SKELETON_GHOST_SECTION_SLIDERS * R2D_SKELETON_GHOST_SECTIONS)
#define R2D_SKELETON_GHOST_SLIDERS (R2D_SKELETON_GHOST_OFFSETS + 2u)
#define R2D_SKELETON_GHOST_FRAMES_MOST 30.0f
#define R2D_SKELETON_GHOST_OFFSET_MOST 100.0f
// the options, a bit for each, and the buttons of the bones
#define R2D_SKELETON_GHOST_ANCHOR 0u
#define R2D_SKELETON_GHOST_TOP 1u
#define R2D_SKELETON_GHOST_LOOP 2u
#define R2D_SKELETON_GHOST_OPTIONS 3u
#define R2D_SKELETON_GHOST_BONES 0u
#define R2D_SKELETON_GHOST_LOCK 1u
#define R2D_SKELETON_GHOST_REFRESH 2u
#define R2D_SKELETON_GHOST_BUTTONS 3u

// The numbers of `Ghosting`. First come a bit for each check of each section, the colors 0xRRGGBBAA and the ways of the
// selects. Then come the numbers of the sliders, and a bit for each option
typedef struct
{
    unsigned int checks[R2D_SKELETON_GHOST_SECTIONS];
    unsigned int colors[R2D_SKELETON_GHOST_COLORS];
    unsigned int looks[R2D_SKELETON_GHOST_LOOKS];
    float sliders[R2D_SKELETON_GHOST_SLIDERS];
    unsigned int options;
} R2dSkeletonGhostSettings;

// A ghost: its frame, how many frames it is from the frame on show, its color 0xRRGGBBAA, and its two ways. Then come
// whether a pose draws it, and its frame of the bake. A pose has a frame with the size of the whole frame
typedef struct
{
    float frame;
    float distance;
    unsigned int color;
    unsigned int images;
    unsigned int outline;
    int posed;
    R2dSheetFrame sheet;
} R2dSkeletonGhost;

// the outlines of a pose, their count, and their vertices
typedef struct
{
    const Reddo2dBakeOutline *outlines;
    unsigned int count;
    const float *places;
} R2dSkeletonGhostShape;

// The pixels of a ghost, each multiplied by its alpha, with the pixels from one row to the next. Then comes its
// rectangle in the frame, with y down
typedef struct
{
    const Color *pixels;
    embed_word pitch;
    int x;
    int y;
    unsigned int width;
    unsigned int height;
} R2dSkeletonGhostPixels;

// the layer of the images of the ghosts, and its rectangle in the frame, with y down
typedef struct
{
    Color *pixels;
    int x;
    int y;
    unsigned int width;
    unsigned int height;
} R2dSkeletonGhostLayer;

// a line of a ghost in the pixels of the frame before its trim, and its color 0xAARRGGBB
typedef struct
{
    float ends[4];
    unsigned int color;
} R2dSkeletonGhostLine;

typedef struct R2dSkeletonGhostCfg R2dSkeletonGhostCfg;

// 1 where the check `check` of the section `section` is on
int r2d_skeleton_ghost_checked(const R2dSkeletonGhostCfg *args);
// The ghosts round the frame `at` of an animation of `frames` frames into `ghosts_out`, the farthest one first. That of
// Current comes last and stands over the others. With `loops` at 1, a ghost past an end of the animation wraps. `keys`
// has the keys of the overview, in the order of their frames. `spare` has the same room as `ghosts_out`. The answer is
// the count of the ghosts, at most `room`
unsigned int r2d_skeleton_ghost_listed(const R2dSkeletonGhostCfg *args);
// The rectangle that holds the images of each of the `count` ghosts, into `layer_out`. The frame has the height
// `height`. The answer is the most pixels of one ghost, 0 where no ghost shows pixels
embed_word r2d_skeleton_ghost_laid(const R2dSkeletonGhostCfg *args);
// The images of `ghost` from `pixels` put over the layer: its colors by the tint, or one color, and then its edge.
// `rows` has two rows of `room` pixels, the second one clear
void r2d_skeleton_ghost_put(const R2dSkeletonGhostCfg *args);
// Xray: the edge of each image of `shape` as lines, with the move of `ghost`. `hulls` has the hull of each attachment.
// The lines go into `lines_out` after its first `count` lines. The answer is the new count, at most `room`
unsigned int r2d_skeleton_ghost_rayed(const R2dSkeletonGhostCfg *args);
// the frame that Motion Vectors compares with the frame `at`, on the side `check` of it
float r2d_skeleton_ghost_side(const R2dSkeletonGhostCfg *args);
// Motion Vectors: a line from each vertex of an image of `shape` to its place in `other`, on the side `check`. A line
// shorter than the threshold does not show, and an image that changed between the two has no line. The lines go out as
// those of Xray do
unsigned int r2d_skeleton_ghost_vectors(const R2dSkeletonGhostCfg *args);
// the hull of each mesh of `skeleton` into `hulls_out`, 0 for another attachment
void r2d_skeleton_ghost_hulls(const R2dSkeletonGhostCfg *args);
// the number that a drag at the share `number` of the slider `slider` gives, before its ends
float r2d_skeleton_ghost_slid(const R2dSkeletonGhostCfg *args);
// the number `number` inside the ends of the slider `slider`
float r2d_skeleton_ghost_ended(const R2dSkeletonGhostCfg *args);

struct R2dSkeletonGhostCfg
{
    const R2dSkeletonGhostSettings *settings;
    unsigned int section;
    unsigned int check;
    float at;
    unsigned int frames;
    int loops;
    const R2dSkeletonSheetKey *keys;
    unsigned int key_count;
    const R2dSkeletonGhost *ghosts;
    const R2dSkeletonGhost *ghost;
    unsigned int count;
    unsigned int height;
    const R2dSkeletonGhostPixels *pixels;
    const R2dSkeletonGhostLayer *layer;
    Color *rows;
    R2dSkeletonGhostShape shape;
    R2dSkeletonGhostShape other;
    const unsigned int *hulls;
    const Reddo2dSkeleton *skeleton;
    unsigned int slider;
    float number;
    unsigned int room;
    R2dSkeletonGhost *ghosts_out;
    R2dSkeletonGhost *spare;
    R2dSkeletonGhostLayer *layer_out;
    R2dSkeletonGhostLine *lines_out;
    unsigned int *hulls_out;
};

typedef struct
{
    int (*checked)(const R2dSkeletonGhostCfg *args);
    unsigned int (*listed)(const R2dSkeletonGhostCfg *args);
    embed_word (*laid)(const R2dSkeletonGhostCfg *args);
    void (*put)(const R2dSkeletonGhostCfg *args);
    unsigned int (*rayed)(const R2dSkeletonGhostCfg *args);
    float (*side)(const R2dSkeletonGhostCfg *args);
    unsigned int (*vectors)(const R2dSkeletonGhostCfg *args);
    void (*hulls)(const R2dSkeletonGhostCfg *args);
    float (*slid)(const R2dSkeletonGhostCfg *args);
    float (*ended)(const R2dSkeletonGhostCfg *args);
} R2dSkeletonGhostNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGhostNs, checked, listed, laid, put, rayed, side, vectors, hulls, slid, ended);
EMBED_TABLE_STORAGE R2dSkeletonGhostNs r2d_skeleton_ghost EMBED_UNUSED = {
    .checked = r2d_skeleton_ghost_checked,
    .listed = r2d_skeleton_ghost_listed,
    .laid = r2d_skeleton_ghost_laid,
    .put = r2d_skeleton_ghost_put,
    .rayed = r2d_skeleton_ghost_rayed,
    .side = r2d_skeleton_ghost_side,
    .vectors = r2d_skeleton_ghost_vectors,
    .hulls = r2d_skeleton_ghost_hulls,
    .slid = r2d_skeleton_ghost_slid,
    .ended = r2d_skeleton_ghost_ended,
};

#endif
