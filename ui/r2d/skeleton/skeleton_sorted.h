// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sorted.h: the sort of a table of the skeleton editor, and the binary search of it. The calls hold no state
// (skeleton_sorted.c)
#ifndef R2D_SKELETON_SORTED_H
#define R2D_SKELETON_SORTED_H
#include "../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../includes/platform/platform_pool.h"

typedef struct R2dSkeletonSortedCfg R2dSkeletonSortedCfg;

// The `count` records of `bytes` bytes at `dst` sorted by `order`, with the room of the sort from `owner`. The answer
// is their count, 0 where the pool has no room
unsigned int r2d_skeleton_sorted_made(const R2dSkeletonSortedCfg *args);
// The `count` lines at `dst` sorted, and each one once. The answer is the count that stays, 0 where the pool has no
// room
unsigned int r2d_skeleton_sorted_lines(const R2dSkeletonSortedCfg *args);
// The place of the first of the `count` records of `bytes` bytes at `src` that is no lower than `name`. A record starts
// with its name, an unsigned int, or an unsigned long long with `wide` at 1. A table with each record lower gives
// `count`
unsigned int r2d_skeleton_sorted_place(const R2dSkeletonSortedCfg *args);
// 1 where the table has a record with the name `name`, as the place finds it
int r2d_skeleton_sorted_held(const R2dSkeletonSortedCfg *args);
// the order of two records by their names, for the sort: an unsigned int, and an unsigned long long
int r2d_skeleton_sorted_line_order(const void *left, const void *right);
int r2d_skeleton_sorted_name_order(const void *left, const void *right);

struct R2dSkeletonSortedCfg
{
    void *dst;
    const void *src;
    unsigned int count;
    embed_word bytes;
    int (*order)(const void *left, const void *right);
    const CellOwner *owner;
    unsigned long long name;
    int wide;
};

typedef struct
{
    unsigned int (*made)(const R2dSkeletonSortedCfg *args);
    unsigned int (*lines)(const R2dSkeletonSortedCfg *args);
    unsigned int (*place)(const R2dSkeletonSortedCfg *args);
    int (*held)(const R2dSkeletonSortedCfg *args);
    int (*line_order)(const void *left, const void *right);
    int (*name_order)(const void *left, const void *right);
} R2dSkeletonSortedNs;
EMBED_TABLE_LAYOUT(R2dSkeletonSortedNs, made, lines, place, held, line_order, name_order);
EMBED_TABLE_STORAGE R2dSkeletonSortedNs r2d_skeleton_sorted EMBED_UNUSED = {
    .made = r2d_skeleton_sorted_made,
    .lines = r2d_skeleton_sorted_lines,
    .place = r2d_skeleton_sorted_place,
    .held = r2d_skeleton_sorted_held,
    .line_order = r2d_skeleton_sorted_line_order,
    .name_order = r2d_skeleton_sorted_name_order,
};

#endif
