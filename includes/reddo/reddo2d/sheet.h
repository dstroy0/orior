// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sheet.h: the sheet of a skeleton, the one road from the text of a `.skeleton` to its baked atlas. The text reads
// into a skeleton at its counts (skeleton.h). The art that `images` names reads from the folder of the file (art.h).
// Then the bake gives each page to the caller and fills the atlas (bake.h). A preview, a Build job and
// a command line each make a sheet through this one call, and each step is here once (sheet.c).
//
// A pose bake of a sheet reads the text and the art once. It then draws one pose at a time while it stays open. The
// skeleton editor draws a pose that no key holds through it
#ifndef REDDO2D_SHEET_H
#define REDDO2D_SHEET_H
#include "art.h"
#include "bake.h"
#include "verba_scribo/verba_linea.h"

typedef struct Reddo2dSheetCfg Reddo2dSheetCfg;

// The steps of a sheet that a refusal comes from: the read of the skeleton, the read of its art, and the bake. A line
// of the read or of the bake is a line of the skeleton. A line of the art is a line of the SVG file of `images`
#define REDDO2D_SHEET_SKELETON 0u
#define REDDO2D_SHEET_ART 1u
#define REDDO2D_SHEET_BAKE 2u

// A sheet as the make gives it: the skeleton and its cell, and the art. Then comes the atlas, with the cell of its
// regions and its pages.
//
// Then come the live limbs with their cell, EMBED_NULL where the skeleton does not play live (live.h). Then come the
// bones of each frame in a cell of their own, EMBED_NULL where the caller asks for none (bake.h). The outlines of each
// frame and their vertices come next, in one cell. The count of the outlines of a frame and the room of its vertices
// follow them. Then comes the image of each attachment in a cell of its own, EMBED_NULL where the sheet has no bones.
//
// Last comes the pose bake of the bake, and then its view with its Smoothing. The view is a
// pose bake of the same skeleton and art, whose frame has the size of a viewport
typedef struct
{
    Reddo2dSkeleton skeleton;
    void *skeleton_cell;
    Reddo2dArt art;
    Reddo2dAtlas atlas;
    void *atlas_cell;
    Reddo2dLive live;
    void *live_cell;
    Reddo2dBakeBone *bones;
    void *outlines_cell;
    Reddo2dBakeOutline *outlines;
    float *places;
    unsigned int outline_count;
    unsigned int outline_room;
    Reddo2dBakeImage *images;
    Reddo2dPoseBake pose_bake;
    Reddo2dPoseBake view_bake;
    unsigned int view_smoothing;
} Reddo2dSheet;

// The `length` bytes at `text`, the text of a skeleton in the folder `folder`, made into `sheet`. Where `skeleton_read`
// is not EMBED_NULL, the sheet takes a copy of that skeleton, and no text. The bake gives each page of `page_side` to
// `page_put` with `context`, at the whole scale `scale` (bake.h). It refuses a bake past `budget` bytes, 0 for no
// bound. Where `stopped` is not EMBED_NULL, the bake asks it before each frame whether to stop. Where `companion_put`
// is not EMBED_NULL, it takes the normals and the masks of each page after the page (bake.h).
//
// Where `live` is 1 and the skeleton is of strokes alone, the bake fills the live limbs of the sheet in place of
// pixels. Where `bones` is 1, the bake fills the bones, the outlines and the images of the sheet. Where `setup` is 1,
// the first frame of the bake is the setup pose (bake.h). The cells come from `owner` on the temporary tier. They last
// until reddo2d_sheet_ended, which the caller calls before it returns.
//
// The answer is REDDO2D_READ, or the refusal of a step at the line in `line_out`, with the step in `step_out`. A
// refusal gives back each cell that the make took. `missing` is a REDDO2D_MISSING_* of bake.h. With one that draws, art
// that is not on the disk is art with no images. `culled` is that of bake.h
unsigned int reddo2d_sheet_made(const Reddo2dSheetCfg *args);
// The skeleton of the `length` bytes at `text` read into `sheet`, with no art and no bake. The text and the cells are
// as for reddo2d_sheet_made, and the art of the sheet is for the caller to read. The answer is REDDO2D_READ, or the
// refusal of the read at the line in `line_out`
unsigned int reddo2d_sheet_read(const Reddo2dSheetCfg *args);
// The pose bake of the `length` bytes at `text`, the text of a skeleton in the folder `folder`, begun into `sheet` at
// the whole scale `scale`. Where `skeleton_read` is not EMBED_NULL, the sheet
// takes a copy of that skeleton, and no text. The skeleton and its art read once, and the
// pose bake of the bake begins (bake.h). The cells come from `owner` on the persistent tier, as the pose bake outlasts
// the call. They last until reddo2d_sheet_pose_ended.
//
// The answer is REDDO2D_READ, or the refusal of a step at the line in `line_out`, with the step in `step_out`. A
// refusal gives back each cell that the pose bake took
unsigned int reddo2d_sheet_pose_begun(const Reddo2dSheetCfg *args);
// The pose `pose_read` of the skeleton of `sheet` drawn into the frame of the pose bake of the sheet (bake.h). The
// answer is REDDO2D_READ, or the refusal of a paint at the line in `line_out`
unsigned int reddo2d_sheet_posed(const Reddo2dSheetCfg *args);
// The pose `pose_read` drawn at the scale and the place of the view `view_read` into the frame of the view of `sheet`,
// whose pose bake is open. An image between its pixels goes by `smoothing`, a word of RASTER_SMOOTHED
// (raster_smooth.h). The view begins with its first draw, and again where the size of the view or `smoothing` changes.
// It ends with the pose bake. The answer is REDDO2D_READ, or a refusal of a begin or a paint at the line in `line_out`
unsigned int reddo2d_sheet_viewed(const Reddo2dSheetCfg *args);
// the pose bake of `sheet` ended, each of its cells given back to `owner`. A sheet with no pose bake open does nothing
void reddo2d_sheet_pose_ended(const Reddo2dSheetCfg *args);
// The cells of `sheet` given back to `owner`, in the reverse order of their takes. The tables then hold no records.
// The name and the head of the skeleton, and the pages of the atlas, stay for the caller to name
void reddo2d_sheet_ended(const Reddo2dSheetCfg *args);
// The sheet of the `length` bytes at `text` made and written into the folder `out`, which is there. Each page is a PNG
// of its name, as the bake gives it. Where the art has normals or masks, the page `<name>.png` has them in
// `<name>_n.png` and `<name>_m.png` beside it, as a game reads them (scene.h).
//
// The atlas is `<skeleton>.atlas` after the last page. The cells of the sheet go back before the call returns. The
// answer is REDDO2D_READ, the refusal of the make, or REDDO2D_UNWRITTEN for a file that does not write, with the step
// REDDO2D_SHEET_BAKE (sheet_write.c)
unsigned int reddo2d_sheet_written(const Reddo2dSheetCfg *args);
// The refusal `answer` at `line` of the step `step` put on `text_out`, as a compiler gives a fault: the path, the line
// where it is not 0, and the reason. The path is `path`, the path of the skeleton. A refusal of the art takes the
// path of the art from the folder of `path`, as the skeleton of `sheet` names it
void reddo2d_sheet_refusal_put(const Reddo2dSheetCfg *args);

struct Reddo2dSheetCfg
{
    const char *text;
    unsigned int length;
    const Reddo2dSkeleton *skeleton_read;
    const char *folder;
    unsigned int page_side;
    unsigned int scale;
    unsigned long long budget;
    unsigned int live;
    unsigned int bones;
    unsigned int setup;
    Reddo2dBakePagePut page_put;
    Reddo2dBakeCompanionPut companion_put;
    Reddo2dBakeStopped stopped;
    void *context;
    Reddo2dSheet *sheet;
    const CellOwner *owner;
    unsigned int *line_out;
    unsigned int *step_out;
    const char *out;
    const char *path;
    unsigned int answer;
    unsigned int line;
    unsigned int step;
    VerbaLinea *text_out;
    const Reddo2dPose *pose_read;
    unsigned int missing;
    unsigned int culled;
    const Reddo2dBakeView *view_read;
    unsigned int smoothing;
};

typedef struct
{
    unsigned int (*made)(const Reddo2dSheetCfg *args);
    unsigned int (*read)(const Reddo2dSheetCfg *args);
    unsigned int (*pose_begun)(const Reddo2dSheetCfg *args);
    unsigned int (*posed)(const Reddo2dSheetCfg *args);
    unsigned int (*viewed)(const Reddo2dSheetCfg *args);
    void (*pose_ended)(const Reddo2dSheetCfg *args);
    void (*ended)(const Reddo2dSheetCfg *args);
    unsigned int (*written)(const Reddo2dSheetCfg *args);
    void (*refusal_put)(const Reddo2dSheetCfg *args);
} Reddo2dSheetNs;
EMBED_TABLE_LAYOUT(Reddo2dSheetNs, made, read, pose_begun, posed, viewed, pose_ended, ended, written, refusal_put);
EMBED_TABLE_STORAGE Reddo2dSheetNs reddo2d_sheet EMBED_UNUSED = {
    .made = reddo2d_sheet_made,
    .read = reddo2d_sheet_read,
    .pose_begun = reddo2d_sheet_pose_begun,
    .posed = reddo2d_sheet_posed,
    .viewed = reddo2d_sheet_viewed,
    .pose_ended = reddo2d_sheet_pose_ended,
    .ended = reddo2d_sheet_ended,
    .written = reddo2d_sheet_written,
    .refusal_put = reddo2d_sheet_refusal_put,
};

#endif
