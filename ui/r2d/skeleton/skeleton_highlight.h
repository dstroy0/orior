// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_highlight.h: Highlight attachments of Spine. The edges of the images under the pointer and of the selected
// images go onto one layer. The calls hold no state (skeleton_highlight.c)
#ifndef R2D_SKELETON_HIGHLIGHT_H
#define R2D_SKELETON_HIGHLIGHT_H
#include "../../../includes/reddo/reddo2d/bake.h"
#include "../../../includes/reddo/reddo2d/sheet.h"
#include "skeleton_ghost.h"

// the words of a set with a bit for each `slot`
#define R2D_SKELETON_HIGHLIGHT_WORDS (REDDO2D_SLOTS / 64u)

typedef struct R2dSkeletonHighlightCfg R2dSkeletonHighlightCfg;

// 1 where the place `x`, `y` is in the box of an image, and thus an image can be under it
int r2d_skeleton_highlight_near(const R2dSkeletonHighlightCfg *args);
// A bit into `slots_out` for each `slot` that shows an image and is `lead`, `hovered` or in `picks_read`. The answer is
// 1 where there is one
int r2d_skeleton_highlight_chosen(const R2dSkeletonHighlightCfg *args);
// The rectangle that holds the images of `slots_read`, inside a frame of `width` by `height`, into `layer_out`. The
// pixels of the layer stay as they are
void r2d_skeleton_highlight_laid(const R2dSkeletonHighlightCfg *args);
// The edge of the image of each `slot` of `slots_read` drawn onto the clear layer `layer`. The pose bake of `sheet`
// paints each image alone, from `pose`. The pose is the same after the call. 1, or 0 where the pool gives no cell or
// the paint refuses
int r2d_skeleton_highlight_drawn(const R2dSkeletonHighlightCfg *args);

// The calls go over the `count` outlines at `outlines_read`, with their places at `places_read`. `picks_read` is
// EMBED_NULL for no selection, and `lead` and `hovered` are REDDO2D_NONE for none
struct R2dSkeletonHighlightCfg
{
    const Reddo2dBakeOutline *outlines_read;
    unsigned int count;
    const float *places_read;
    float x;
    float y;
    unsigned int lead;
    unsigned int hovered;
    const unsigned long long *picks_read;
    const unsigned long long *slots_read;
    unsigned int width;
    unsigned int height;
    Reddo2dSheet *sheet;
    Reddo2dPose *pose;
    const R2dSkeletonGhostLayer *layer;
    const CellOwner *owner;
    unsigned long long *slots_out;
    R2dSkeletonGhostLayer *layer_out;
};

typedef struct
{
    int (*near)(const R2dSkeletonHighlightCfg *args);
    int (*chosen)(const R2dSkeletonHighlightCfg *args);
    void (*laid)(const R2dSkeletonHighlightCfg *args);
    int (*drawn)(const R2dSkeletonHighlightCfg *args);
} R2dSkeletonHighlightNs;
EMBED_TABLE_LAYOUT(R2dSkeletonHighlightNs, near, chosen, laid, drawn);
EMBED_TABLE_STORAGE R2dSkeletonHighlightNs r2d_skeleton_highlight EMBED_UNUSED = {
    .near = r2d_skeleton_highlight_near,
    .chosen = r2d_skeleton_highlight_chosen,
    .laid = r2d_skeleton_highlight_laid,
    .drawn = r2d_skeleton_highlight_drawn,
};

#endif
