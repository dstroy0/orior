// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_skin_link.h: Add to Skin and Remove of Spine, as the statements that a press writes for a bone or a
// constraint of a skin. The calls hold no state (skeleton_skin_link.c)
#ifndef R2D_SKELETON_SKIN_LINK_H
#define R2D_SKELETON_SKIN_LINK_H
#include <stddef.h>

#include "../../../includes/reddo/reddo2d/skeleton.h"

// the bytes of a new statement at most: the longest statement, a blank, a key and a chain
#define R2D_SKELETON_SKIN_LINK_BYTES (REDDO2D_STATEMENT + REDDO2D_CHAIN_BYTES + 16u)
// the statements that one press writes at most: each skin, then the bone or the constraint
#define R2D_SKELETON_SKIN_LINK_LINES (REDDO2D_SKINS + 1u)

// A statement that the press writes: its line from 0, its new text in the cell and its length, and the units of its
// old text. `written` is 1 where it takes the new text
typedef struct
{
    unsigned long long line;
    const char *put;
    size_t length;
    unsigned long long units;
    int written;
} R2dSkeletonSkinLinkLine;

// The read of a press: the kind of the record, REDDO2D_TREE_BONE or REDDO2D_TREE_CONSTRAINT, and its place. Then
// come the active skin, REDDO2D_NONE for none, and whether the press adds. The skins that a removal takes it out of
// have a bit for each place. Then come the text of the view, the cell of the new statements with a room for `room` of
// them, the statements and their count
typedef struct
{
    unsigned int kind;
    unsigned int place;
    unsigned int skin;
    int adds;
    unsigned long long removes;
    const char *text;
    unsigned int length;
    char *cell;
    unsigned int room;
    R2dSkeletonSkinLinkLine lines[R2D_SKELETON_SKIN_LINK_LINES];
    unsigned int count;
} R2dSkeletonSkinLink;

// The most statements that the press of `read` writes: one for each skin that it changes, and one for the record
unsigned int r2d_skeleton_skin_link_room(const R2dSkeletonSkinLink *read);
// The new statements of the press of a R2dSkeletonSkinLink on `skeleton`: each skin, then the record where its key
// `skin` changes. An add writes the active skin, and a removal each skin of `removes` that names the record
void r2d_skeleton_skin_link_made(const Reddo2dSkeleton *skeleton, void *context);

#endif
