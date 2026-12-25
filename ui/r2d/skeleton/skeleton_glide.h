// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_glide.h: Pan momentum of Spine. A fast pan goes on for a moment after its release and slows down to its end.
// The calls hold no state, and the caller has the glide (skeleton_glide.c)
#ifndef R2D_SKELETON_GLIDE_H
#define R2D_SKELETON_GLIDE_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"

typedef struct R2dSkeletonGlideCfg R2dSkeletonGlideCfg;

// the milliseconds that a glide goes on
#define R2D_SKELETON_GLIDE_MS 300ULL

// A pan and its glide. First come its camera, the zoom, and the last place at the middle of the view with its time.
// Then comes the speed in units of the frame each millisecond, and the place where the pan stands, which the glide goes
// on from. Last are the time that the glide began, 0 for none, and the time of its next step
typedef struct
{
    unsigned int at;
    float zoom;
    float place[2];
    unsigned long long last_ms;
    float speed[2];
    float stands[2];
    unsigned long long begun_ms;
    unsigned long long due_ms;
} R2dSkeletonGlide;

// the pan of the camera `at` moved to the place `x`, `y` at the time `now_ms`
void r2d_skeleton_glide_moved(const R2dSkeletonGlideCfg *args);
// The pan released at the time `now_ms`. 1 where the glide begins. A pan that is slow, or that rested before its
// release, has none
int r2d_skeleton_glide_begun(const R2dSkeletonGlideCfg *args);
// the place of the glide at the time `now_ms` into `place_out`. 1, or 0 where its next step is not due
int r2d_skeleton_glide_stepped(const R2dSkeletonGlideCfg *args);
// the time of the next step of the glide, 0 for none
unsigned long long r2d_skeleton_glide_deadline(const R2dSkeletonGlideCfg *args);
// the pan and its glide ended where they are
void r2d_skeleton_glide_ended(const R2dSkeletonGlideCfg *args);

struct R2dSkeletonGlideCfg
{
    R2dSkeletonGlide *glide;
    const R2dSkeletonGlide *glide_read;
    unsigned int at;
    float zoom;
    float x;
    float y;
    unsigned long long now_ms;
    float *place_out;
};

typedef struct
{
    void (*moved)(const R2dSkeletonGlideCfg *args);
    int (*begun)(const R2dSkeletonGlideCfg *args);
    int (*stepped)(const R2dSkeletonGlideCfg *args);
    unsigned long long (*deadline)(const R2dSkeletonGlideCfg *args);
    void (*ended)(const R2dSkeletonGlideCfg *args);
} R2dSkeletonGlideNs;
EMBED_TABLE_LAYOUT(R2dSkeletonGlideNs, moved, begun, stepped, deadline, ended);
EMBED_TABLE_STORAGE R2dSkeletonGlideNs r2d_skeleton_glide EMBED_UNUSED = {
    .moved = r2d_skeleton_glide_moved,
    .begun = r2d_skeleton_glide_begun,
    .stepped = r2d_skeleton_glide_stepped,
    .deadline = r2d_skeleton_glide_deadline,
    .ended = r2d_skeleton_glide_ended,
};

#endif
