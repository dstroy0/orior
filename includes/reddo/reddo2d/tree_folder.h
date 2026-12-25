// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree_folder.h: the folders in the names of a skeleton, as Spine writes them. The name `attacks/reload` is `reload` in
// the folder `attacks`. A folder can stand in a folder, and each one ends at a slash.
//
// A slash with no name before it or after it ends no folder. Thus each folder and each record in it has a name.
#ifndef REDDO2D_TREE_FOLDER_H
#define REDDO2D_TREE_FOLDER_H
#include "skeleton.h"

typedef struct Reddo2dTreeFolderCfg Reddo2dTreeFolderCfg;

// the most names of one kind that a tree puts into folders
#define REDDO2D_TREE_FOLDER_NAMES REDDO2D_EVENTS

// The bytes of `name` up to the end of the folder that starts at the byte `from`, with its slash. 0 where no folder
// starts there
unsigned int reddo2d_tree_folder_next(const Reddo2dTreeFolderCfg *args);
// The bytes of `name` before the name of the record itself, with the last slash. 0 for a record in no folder
unsigned int reddo2d_tree_folder_path(const Reddo2dTreeFolderCfg *args);
// the count of the folders over the record of `name`
unsigned int reddo2d_tree_folder_depth(const Reddo2dTreeFolderCfg *args);
// the bytes of the folders that `name` and `other` have in common, with the last slash
unsigned int reddo2d_tree_folder_shared(const Reddo2dTreeFolderCfg *args);
// The places of the `count` names at `names_read` into `order_out`, each folder with its records in one run. A folder
// stands at its first record, and the rest keeps the order of the names
void reddo2d_tree_folder_grouped(const Reddo2dTreeFolderCfg *args);

struct Reddo2dTreeFolderCfg
{
    const char *name;
    const char *other;
    unsigned int from;
    const char *const *names_read;
    unsigned int count;
    unsigned int *order_out;
};

typedef struct
{
    unsigned int (*next)(const Reddo2dTreeFolderCfg *args);
    unsigned int (*path)(const Reddo2dTreeFolderCfg *args);
    unsigned int (*depth)(const Reddo2dTreeFolderCfg *args);
    unsigned int (*shared)(const Reddo2dTreeFolderCfg *args);
    void (*grouped)(const Reddo2dTreeFolderCfg *args);
} Reddo2dTreeFolderNs;
EMBED_TABLE_LAYOUT(Reddo2dTreeFolderNs, next, path, depth, shared, grouped);
EMBED_TABLE_STORAGE Reddo2dTreeFolderNs reddo2d_tree_folder EMBED_UNUSED = {
    .next = reddo2d_tree_folder_next,
    .path = reddo2d_tree_folder_path,
    .depth = reddo2d_tree_folder_depth,
    .shared = reddo2d_tree_folder_shared,
    .grouped = reddo2d_tree_folder_grouped,
};

#endif
