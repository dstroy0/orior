// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_media.h: the files under the nodes Images and Audio of the tree. The skeleton names a folder for each node
// (media_files.h). The lists stay read between two reads of the text while the paths stay the same. Refresh, and a
// change of a file beside the skeleton, read them again (skeleton_media.c)
#ifndef R2D_SKELETON_MEDIA_H
#define R2D_SKELETON_MEDIA_H
#include "../../../includes/reddo/reddo2d/media_files.h"

typedef struct R2dSkeletonMediaCfg R2dSkeletonMediaCfg;

// What the two nodes show, in the order of REDDO2D_MEDIA_*. First come the files, a bit for each file that the
// skeleton uses, and a bit for each file in the selection. Then come the path of the node as the text has it, and 1 for
// each node with Limit scanning on. Last are a bit for each attachment with no image, and one for each event with no
// sound. Each is EMBED_NULL where a list does not have each file of its folder
typedef struct
{
    const Reddo2dMediaFiles *files[REDDO2D_MEDIA_KINDS];
    const unsigned long long *used[REDDO2D_MEDIA_KINDS];
    const unsigned long long *lit[REDDO2D_MEDIA_KINDS];
    const char *paths[REDDO2D_MEDIA_KINDS];
    unsigned int limited[REDDO2D_MEDIA_KINDS];
    const unsigned long long *images_missing;
    const unsigned long long *sounds_missing;
    // the PSD files of the skeleton, with a bit for each one that is not at its path
    const Reddo2dPsd *psds;
    unsigned int psds_count;
    unsigned long long psds_missing;
    // a bit for each file under Images that the last import of one of them wrote
    const unsigned long long *psds_images;
} R2dSkeletonMediaShown;

// The lists as the text of `skeleton_read` has them. The folder of the skeleton file is `folder`. A list reads again
// where its path or `folder` is another one, or after a refresh. The look for each PSD file goes the same way. `owner`
// has the cells of the lists up to the end
void r2d_skeleton_media_followed(const R2dSkeletonMediaCfg *args);
// what the nodes show, into `shown_out`
void r2d_skeleton_media_shown(const R2dSkeletonMediaCfg *args);
// Limit scanning of the node `kind` turned. Its list reads again at the next call of `followed`
void r2d_skeleton_media_limited(const R2dSkeletonMediaCfg *args);
// The file `place` of the node `kind` put into the selection with `on`, or taken out of it. A new list has no selection
void r2d_skeleton_media_lit(const R2dSkeletonMediaCfg *args);
// each file of the two nodes out of the selection
void r2d_skeleton_media_unlit(const R2dSkeletonMediaCfg *args);
// each list read again at the next call of `followed`
void r2d_skeleton_media_refreshed(const R2dSkeletonMediaCfg *args);
// the lists given back, for a file that closes
void r2d_skeleton_media_ended(const R2dSkeletonMediaCfg *args);
// The path `path` of a folder into `path_out`, of REDDO2D_CHAIN_BYTES. A folder inside `folder` gives its path from
// there, and another folder its whole path. 1, or 0 for a path that a skeleton cannot name
int r2d_skeleton_media_relative(const R2dSkeletonMediaCfg *args);

struct R2dSkeletonMediaCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const char *folder;
    unsigned int kind;
    unsigned int place;
    int on;
    const char *path;
    char *path_out;
    R2dSkeletonMediaShown *shown_out;
    const CellOwner *owner;
};

typedef struct
{
    void (*followed)(const R2dSkeletonMediaCfg *args);
    void (*shown)(const R2dSkeletonMediaCfg *args);
    void (*limited)(const R2dSkeletonMediaCfg *args);
    void (*lit)(const R2dSkeletonMediaCfg *args);
    void (*unlit)(const R2dSkeletonMediaCfg *args);
    void (*refreshed)(const R2dSkeletonMediaCfg *args);
    void (*ended)(const R2dSkeletonMediaCfg *args);
    int (*relative)(const R2dSkeletonMediaCfg *args);
} R2dSkeletonMediaNs;
EMBED_TABLE_LAYOUT(R2dSkeletonMediaNs, followed, shown, limited, lit, unlit, refreshed, ended, relative);
EMBED_TABLE_STORAGE R2dSkeletonMediaNs r2d_skeleton_media EMBED_UNUSED = {
    .followed = r2d_skeleton_media_followed,
    .shown = r2d_skeleton_media_shown,
    .limited = r2d_skeleton_media_limited,
    .lit = r2d_skeleton_media_lit,
    .unlit = r2d_skeleton_media_unlit,
    .refreshed = r2d_skeleton_media_refreshed,
    .ended = r2d_skeleton_media_ended,
    .relative = r2d_skeleton_media_relative,
};

#endif
