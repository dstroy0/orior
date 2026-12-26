// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_text.h: the skeleton of the text of a view. The first use of a text reads it, and each later use takes that
// skeleton until the text changes. Only the thread of the window calls here. A use can need the records of the state
// machine, and it then gets the parameter of its call with the skeleton (skeleton_text.c)
#ifndef R2D_SKELETON_TEXT_H
#define R2D_SKELETON_TEXT_H
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_run.h"

typedef struct SkeletonTextCfg SkeletonTextCfg;

// a use of a skeleton with the parameter `call` of the call that it makes, and its own context
typedef struct
{
    void (*use)(const void *call, const Reddo2dSkeleton *skeleton, void *context);
    const void *call;
    void *context;
} SkeletonTextUse;

// `use` called with the skeleton of the text of the view `key` and with `context`. The run `run` takes the text and the
// owner first, NULL for a use with no run. A text that does not read makes no call. The skeleton and its text are the
// use's own until it returns
void skeleton_text_used(const SkeletonTextCfg *args);
// the same for the `length` bytes at `text`, which the document gave as the text of the view `key`
void skeleton_text_read(const SkeletonTextCfg *args);
// the use of a SkeletonTextUse at `context`, for a read that gives a skeleton and a context alone
void skeleton_text_use(const Reddo2dSkeleton *skeleton, void *context);

struct SkeletonTextCfg
{
    const char *key;
    void (*use)(const Reddo2dSkeleton *skeleton, void *context);
    void *context;
    R2dSkeletonRun *run;
    const char *text;
    unsigned long long length;
};

#endif
