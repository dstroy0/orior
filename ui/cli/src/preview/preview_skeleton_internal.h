// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_skeleton_internal.h: the state of the preview of a skeleton, which its two files share. The reads of the
// sheet and the play are in preview_skeleton.c, and the items are in preview_skeleton_items.c
#ifndef CLI_PREVIEW_SKELETON_INTERNAL_H
#define CLI_PREVIEW_SKELETON_INTERNAL_H
#include "../servers/sheets.h"
#include "preview_skeleton.h"

// no animation, and the setup pose in the place of an animation
#define PREVIEW_SKELETON_NONE 0xffffffffu
#define PREVIEW_SKELETON_SETUP 0xfffffffeu
// the words of the tool row: the tools first, then the axes
#define PREVIEW_SKELETON_TOOLS 4u
#define PREVIEW_SKELETON_WORDS 7u

// The preview of a skeleton. It holds the whole path of its file, which names its sheet in the store of the servers.
// It holds the head of the sheet that it last read, with puts of 0 where it read none. Then it holds the count of
// every put at that read.
//
// The play holds the width of the items and the line of the cursor. It holds the animation that plays or the setup
// pose, its record, and its frame. It holds the time of the next frame and whether the play has one. Then it holds
// the box of the frame in unscaled pixels. Then come the item of the image of the frame, and the place of its source
// in the text cell. Then come the item of the first bone, the count of the bones on show, and the bones of the frame
// on show.
//
// Last come the tool and the axes that the tool row picks. Then come the item of the first word of the row, the place
// of its text in the text cell, and its top. The count of the words on show is 0 where the row is not on show
typedef struct
{
    char path[CLI_PATH_MAX_LEN];
    CliSheetHead head;
    unsigned long long count;
    int width_px;
    unsigned long long line;
    int line_seen;
    unsigned int playing;
    CliSheetSpan span;
    unsigned int frame;
    unsigned long long next_ms;
    int timed;
    int box_x;
    int box_y;
    int box_width;
    int box_height;
    unsigned int image_item;
    unsigned int image_text;
    unsigned int bone_item;
    unsigned int bones_shown;
    Reddo2dBakeBone bones[REDDO2D_BONES];
    unsigned int tool;
    unsigned int axes;
    unsigned int word_item;
    unsigned int word_text;
    int word_y;
    unsigned int words_shown;
} PreviewSkeleton;

extern PreviewSkeleton g_preview_skeleton;

// The frame `frame` of the animation that plays, read from the store. A frame that does not read is all 0
CliSheetFrame preview_skeleton_frame_read(unsigned int frame);
// The bones of the frame `frame` of the animation that plays read from the store into the state. Bones that do not
// read are all 0
void preview_skeleton_bones_read(unsigned int frame);
// The item of the bone `at` of the state: a segment from its origin to its tip in the box of the frame. The bone whose
// statement holds the cursor takes the role of the place, and each other bone takes the role of a link
CliPreviewItem preview_skeleton_bone_placed(unsigned int at);
// The item of the word `at` of the tool row: a run of text after the words before it. The words of the tool and of the
// axes take the role of the place. Each other word takes the role of a link
CliPreviewItem preview_skeleton_word_placed(unsigned int at);
// The image item of `frame` and its source, at the place in the box of the frame where the trim cut it
void preview_skeleton_frame_placed(const CliSheetFrame *frame, CliPreviewItem *item_out, CliPreviewImage *source_out);
// The items of the preview set out into `items`, and the last cells of `items` given back. 1, or 0 where the call
// cannot take a cell, with the items as they were
int preview_skeleton_items_built(CliPreviewItems *items);

#endif
