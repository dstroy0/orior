// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_clipboard.h: the clipboard of the keys of an animation. A copy keeps the keys with their lines, and a paste
// makes new keys of them for a hold (skeleton_held.h). Only the thread of the window calls here (skeleton_clipboard.c)
#ifndef R2D_SKELETON_CLIPBOARD_H
#define R2D_SKELETON_CLIPBOARD_H
#include "../../../includes/platform/platform_pool.h"
#include "../../../includes/reddo/reddo2d/skeleton.h"

typedef struct R2dSkeletonClipboardCfg R2dSkeletonClipboardCfg;

// The clipboard: its keys as elements of Reddo2dDopesheetEntry, their count, their lines, and the time of the first
// key. The lines of each key are at the place `from` of its record. The keys and the lines are on the movable tier,
// since they outlast the copy that makes them. Last, 1 once the two have their owner
typedef struct
{
    PlatformArray keys;
    unsigned int count;
    PlatformText text;
    double first;
    int begun;
} R2dSkeletonClipboard;

// The keys of the animation `animation` with a line of the `lines_count` sorted lines at `lines_read` copied into the
// clipboard `clip`, from the text of the view `key`. 1, or 0 where no key is there, and the clipboard then stays as it
// was
int r2d_skeleton_clipboard_copied(const R2dSkeletonClipboardCfg *args);
// The keys of the clipboard `clip` made into new keys of the animation at the place `at` of `skeleton`, each at its
// time in the clipboard. They go into `keys_out`, and their lines after the bytes of `text_out`, as a hold takes new
// keys. `nodes_read` has the `nodes_count` sorted nodes of `skeleton` that the paste goes onto. A key of a bone goes
// onto a bone of them, and a key of a `slot` onto a `slot`. A deform key or a sequence key goes onto an attachment.
//
// Keys of one record go onto each of the nodes of their kind. Keys of several records go in the order of the skeleton,
// those of the first record onto the first node. Where each of the nodes gave keys, or there is none, each key goes
// onto its own record. The answer is the count of the new keys, 0 where the pool has no room
unsigned int r2d_skeleton_clipboard_pasted(const R2dSkeletonClipboardCfg *args);

struct R2dSkeletonClipboardCfg
{
    R2dSkeletonClipboard *clip;
    const char *key;
    const char *animation;
    const unsigned int *lines_read;
    unsigned int lines_count;
    const CellOwner *owner;
    const Reddo2dSkeleton *skeleton;
    unsigned int at;
    const unsigned int *nodes_read;
    unsigned int nodes_count;
    PlatformArray *keys_out;
    PlatformText *text_out;
};

typedef struct
{
    int (*copied)(const R2dSkeletonClipboardCfg *args);
    unsigned int (*pasted)(const R2dSkeletonClipboardCfg *args);
} R2dSkeletonClipboardNs;
EMBED_TABLE_LAYOUT(R2dSkeletonClipboardNs, copied, pasted);
EMBED_TABLE_STORAGE R2dSkeletonClipboardNs r2d_skeleton_clipboard EMBED_UNUSED = {
    .copied = r2d_skeleton_clipboard_copied,
    .pasted = r2d_skeleton_clipboard_pasted,
};

#endif
