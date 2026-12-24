// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_search.h: the text search of the tree, as Spine has it. The text matches a part of a name without case.
// `*` in it is any characters and `?` is any one character. `\` before one of them, before `/` or before itself takes
// the character itself. A text with `/` at both ends is a regular expression. A group and a row of Draw Order never
// match.
//
// Each call reads what its caller gives and holds no state (skeleton_tree_search.c)
#ifndef R2D_SKELETON_TREE_SEARCH_H
#define R2D_SKELETON_TREE_SEARCH_H
#include "../../../includes/platform/platform_pool.h"
#include "skeleton_tree_row.h"

typedef struct R2dSkeletonTreeSearchCfg R2dSkeletonTreeSearchCfg;

// the bytes of the text of a search at most, with its end
#define R2D_SKELETON_SEARCH_BYTES 256u

// 1 for each of the `rows` rows at `rows_read` that the `length` bytes at `text` match, and else 0, into `matched_out`.
// No text matches no row. 1, or 0 where the text is no regular expression or passes R2D_SKELETON_SEARCH_BYTES. Its
// cell comes from `owner`, and a pool with no room gives no match
int r2d_skeleton_tree_search_matched(const R2dSkeletonTreeSearchCfg *args);
// The next row with a match after the row `at`, or the one before it where `forward` is 0. The step goes round the
// tree and passes the rows that a filter leaves out. An `at` past the rows begins at an end of the tree. REDDO2D_NONE
// for no such row
unsigned int r2d_skeleton_tree_search_stepped(const R2dSkeletonTreeSearchCfg *args);

struct R2dSkeletonTreeSearchCfg
{
    const R2dSkeletonTreeRow *rows_read;
    unsigned int rows;
    const char *text;
    unsigned long long length;
    unsigned int at;
    int forward;
    unsigned int *matched_out;
    const CellOwner *owner;
};

typedef struct
{
    int (*matched)(const R2dSkeletonTreeSearchCfg *args);
    unsigned int (*stepped)(const R2dSkeletonTreeSearchCfg *args);
} R2dSkeletonTreeSearchNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeSearchNs, matched, stepped);
EMBED_TABLE_STORAGE R2dSkeletonTreeSearchNs r2d_skeleton_tree_search EMBED_UNUSED = {
    .matched = r2d_skeleton_tree_search_matched,
    .stepped = r2d_skeleton_tree_search_stepped,
};

#endif
