// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton_internal.h: the state of the preview of a skeleton, which its two files share. The make of a sheet
// and the play are in preview_skeleton.c, and the items are in preview_skeleton_items.c
#ifndef CLI_PREVIEW_SKELETON_INTERNAL_H
#define CLI_PREVIEW_SKELETON_INTERNAL_H
#include "../../../../includes/reddo2d/sheet.h"
#include "preview_skeleton.h"

// the bytes of the text of a refusal at most: a path, a line, and a reason of the answers of reddo2d. Then no animation
#define PREVIEW_SKELETON_REFUSAL (CLI_PATH_MAX_LEN + 192u)
#define PREVIEW_SKELETON_NONE 0xffffffffu

// A frame of the sheet, from its region of the atlas: its page, and its place and size on the page. Then where the
// trim cut it from its frame, and the milliseconds that it shows for
typedef struct
{
    unsigned int page;
    unsigned int x;
    unsigned int y;
    unsigned int width;
    unsigned int height;
    embed_i32 offset_x;
    embed_i32 offset_y;
    unsigned int duration;
} PreviewSkeletonFrame;

// An animation of the sheet: its name, the lines of its head and its `end`, and its first frame and count of frames
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int line;
    unsigned int end_line;
    unsigned int first;
    unsigned int frames;
} PreviewSkeletonSpan;

// The preview of a skeleton. It holds the name of the skeleton, the size of its frames, and its pages, each in a
// movable cell with its name and size. A page that found no cell marks the sheet as lost. Then come the movable cells
// of the frames and of the animations, with the count of the animations. Last come the text of a refusal and its
// bytes.
//
// The play holds the width of the items, the line of the cursor, the animation that plays and its record, and its
// frame. It holds the time of the next frame and whether the play has one. Then it holds the box of the frame in
// unscaled pixels. Last come the item of the image of the frame, and the place of its source in the text cell
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int width;
    unsigned int height;
    char page_names[REDDO2D_PAGES][REDDO2D_CHAIN_BYTES];
    const CarcerMovableEntry *pages[REDDO2D_PAGES];
    unsigned int page_width[REDDO2D_PAGES];
    unsigned int page_height[REDDO2D_PAGES];
    unsigned int pages_count;
    int pages_lost;
    const CarcerMovableEntry *frames_cell;
    const CarcerMovableEntry *spans_cell;
    unsigned int spans;
    char refusal[PREVIEW_SKELETON_REFUSAL];
    unsigned int refusal_length;
    int width_px;
    unsigned long long line;
    int line_seen;
    unsigned int playing;
    PreviewSkeletonSpan span;
    unsigned int frame;
    unsigned long long next_ms;
    int timed;
    int box_x;
    int box_y;
    int box_width;
    int box_height;
    unsigned int image_item;
    unsigned int image_text;
} PreviewSkeleton;

extern PreviewSkeleton g_preview_skeleton;

// The frame `frame` of the animation that plays, read from its cell
PreviewSkeletonFrame preview_skeleton_frame_read(unsigned int frame);
// The image item of `frame` and its source, at the place in the box of the frame where the trim cut it
void preview_skeleton_frame_placed(const PreviewSkeletonFrame *frame, CliPreviewItem *item_out,
                                   CliPreviewImage *source_out);
// The items of the preview set out into `items`, and the last cells of `items` given back. 1, or 0 where the call
// cannot take a cell, with the items as they were
int preview_skeleton_items_built(CliPreviewItems *items);

#endif
