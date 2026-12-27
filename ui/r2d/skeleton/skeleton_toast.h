// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_toast.h: a toast of Spine, with its text and its time. The calls hold no state (skeleton_toast.c)
#ifndef R2D_SKELETON_TOAST_H
#define R2D_SKELETON_TOAST_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

typedef struct R2dSkeletonToastCfg R2dSkeletonToastCfg;

// the milliseconds that a toast shows, and the most bytes of its text
#define R2D_SKELETON_TOAST_MS 2000ULL
#define R2D_SKELETON_TOAST_BYTES 96u

// What a toast says: the action, and the two kinds of things that it took with their counts. The second kind can be
// EMBED_NULL
typedef struct
{
    const char *action;
    const char *things[2];
    unsigned int counts[2];
} R2dSkeletonToast;

// The toast on show: its text, empty for none, whether its time did not begin yet, and the time that it goes, 0 for
// none
typedef struct
{
    char text[R2D_SKELETON_TOAST_BYTES];
    int fresh;
    unsigned long long end_ms;
} R2dSkeletonToastShown;

// The toast `toast` put into `shown`, in the place of the one before. The first kind of thing shows with the count 0
// too. The next step begins its time
void r2d_skeleton_toast_put(const R2dSkeletonToastCfg *args);
// a step of `shown` at the time `now_ms`, which takes the toast away at its end. 1 where the view changes
int r2d_skeleton_toast_faded(const R2dSkeletonToastCfg *args);
// the time that a step has work for the toast of `shown_read`, 0 for none
unsigned long long r2d_skeleton_toast_deadline(const R2dSkeletonToastCfg *args);

struct R2dSkeletonToastCfg
{
    const R2dSkeletonToast *toast;
    R2dSkeletonToastShown *shown;
    const R2dSkeletonToastShown *shown_read;
    unsigned long long now_ms;
};

typedef struct
{
    void (*put)(const R2dSkeletonToastCfg *args);
    int (*faded)(const R2dSkeletonToastCfg *args);
    unsigned long long (*deadline)(const R2dSkeletonToastCfg *args);
} R2dSkeletonToastNs;
EMBED_TABLE_LAYOUT(R2dSkeletonToastNs, put, faded, deadline);
EMBED_TABLE_STORAGE R2dSkeletonToastNs r2d_skeleton_toast EMBED_UNUSED = {
    .put = r2d_skeleton_toast_put,
    .faded = r2d_skeleton_toast_faded,
    .deadline = r2d_skeleton_toast_deadline,
};

#endif
