// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_held.h: the keys that a press of the Dopesheet holds, and the edits of a drag of them. An edit changes the
// skeleton that r2d keeps and writes the lines that change into the text. No read and no write of another key comes.
// Only the thread of the window calls here (skeleton_held.c)
#ifndef R2D_SKELETON_HELD_H
#define R2D_SKELETON_HELD_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

typedef struct R2dSkeletonHeldCfg R2dSkeletonHeldCfg;

// A new hold on the keys of the animation `animation` in the text of the view `key`. It takes each key with a line of
// the `lines_count` sorted lines at `lines_read`. The fps of the skeleton goes into `fps_out`, and the least time of a
// key of the hold into `least_out`. The answer is the count of the keys, 0 where the text does not read
unsigned int r2d_skeleton_held_taken(const R2dSkeletonHeldCfg *args);
// The keys of the hold as they stood at the press, then changed by `write` of dopesheet.h. The change takes `shift`,
// `pivot`, `factor` and `shape`. The text of the view takes the lines that change. The first edit of a press begins a
// step of undo, and each later one joins it.
//
// The new line of each key of the hold goes into `lines_out`, in no order, and their count into `lines_count_out`. A
// key that the edit deletes gives none. The cursor of the view stays on its line. The answer is 1. It is 0 where the
// edit does not take the text, or where the text changed since the last edit, and nothing changes then
int r2d_skeleton_held_edited(const R2dSkeletonHeldCfg *args);
// the hold let go, with the text as the last edit left it
void r2d_skeleton_held_released(void);

struct R2dSkeletonHeldCfg
{
    const char *key;
    const char *animation;
    const unsigned int *lines_read;
    unsigned int lines_count;
    double *fps_out;
    double *least_out;
    unsigned int write;
    double shift;
    double pivot;
    double factor;
    unsigned int shape;
    unsigned int *lines_out;
    unsigned int *lines_count_out;
};

typedef struct
{
    unsigned int (*taken)(const R2dSkeletonHeldCfg *args);
    int (*edited)(const R2dSkeletonHeldCfg *args);
    void (*released)(void);
} R2dSkeletonHeldNs;
EMBED_TABLE_LAYOUT(R2dSkeletonHeldNs, taken, edited, released);
EMBED_TABLE_STORAGE R2dSkeletonHeldNs r2d_skeleton_held EMBED_UNUSED = {
    .taken = r2d_skeleton_held_taken,
    .edited = r2d_skeleton_held_edited,
    .released = r2d_skeleton_held_released,
};

#endif
