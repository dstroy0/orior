// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_edit.h: Delete, Rename and Duplicate of the selected nodes of the tree. A read gives what the pane of
// an edit shows, and the run of the edit. The calls hold no state (skeleton_tree_edit.c)
#ifndef R2D_SKELETON_TREE_EDIT_H
#define R2D_SKELETON_TREE_EDIT_H
#include "../../../includes/reddo/reddo2d/skeleton.h"
#include "skeleton_run.h"

// The edits of the selected nodes of the tree, in the order of their buttons in the Inspector. Then come the options of
// their panes: Delete placeholders, Rename slot, Rename attachment and Keep image path. Duplicate keys, Duplicate
// constraints and Duplicate bones and targets follow. The last one is Keep current attachment, of Delete
#define R2D_SKELETON_TREE_NONE 0u
#define R2D_SKELETON_TREE_DUPLICATE 1u
#define R2D_SKELETON_TREE_RENAME 2u
#define R2D_SKELETON_TREE_DELETE 3u
#define R2D_SKELETON_TREE_ACTIONS 4u
#define R2D_SKELETON_TREE_OPTIONS 8u
// the bytes of the line that says what else a delete takes away
#define R2D_SKELETON_TREE_NOTE 96u

// A read of an edit of the tree. First comes the run of the text. Each edit takes the lines that it
// needs from the run, and the run has no text. Then come the edit, the node that Rename asks for, the options that are
// on, the skin `default` and the active skin, REDDO2D_NONE for none. The name of the node and its typed name
// follow. Then come the nodes with their count, and the names of the copies, a row for each node.
//
// Delete with Keep current attachment has two rows of `names` for each node. They are the chain of the `slot` and the
// name of the attachment that stays, both empty for none. The skin of those attachments goes into `skin`.
//
// A read gives the rest. The options that the pane shows come first, then its title and the line of Delete. Then come
// the `slot` and the skin of an attachment that takes a copy. The selection after the edit follows: the kind and the
// place of its first node, and the count of the copies at `nodes`. Then comes the count of the attachment keys that
// go with a Delete, and whether the edit has something to do.
//
// `folder` is the path of the folder whose records take a copy, with its last slash, and EMBED_NULL for none. The path
// of the folder of the copies goes into `folder_made`
typedef struct
{
    R2dSkeletonRun run;
    unsigned int action;
    unsigned int at;
    unsigned int options;
    unsigned int plain;
    unsigned int current;
    const char *name;
    const char *typed;
    unsigned int *nodes;
    unsigned int count;
    char (*names)[REDDO2D_CHAIN_BYTES];
    unsigned int offers;
    char title[REDDO2D_CHAIN_BYTES];
    char note[R2D_SKELETON_TREE_NOTE];
    char slot[REDDO2D_CHAIN_BYTES];
    char skin[REDDO2D_CHAIN_BYTES];
    unsigned int kind;
    unsigned int place;
    unsigned int copies;
    unsigned int gone_keys;
    int ready;
    const char *folder;
    char folder_made[REDDO2D_CHAIN_BYTES];
} R2dSkeletonTreeEditRead;

// An attachment that Keep current attachment keeps, after the Delete of its placeholder. First comes the run of its
// move. Then come the chain of its `slot`, its name and the name of its skin. `skins` is 1 where the run makes the skin
// `default`, and the move then takes one more run
typedef struct
{
    R2dSkeletonRun run;
    const char *slot;
    const char *name;
    const char *skin;
    int skins;
} R2dSkeletonTreeKept;

// the bit in edit_tree.h of the option in the row `row` of the panes, 0 for no such row
unsigned int r2d_skeleton_tree_edit_option(unsigned int row);
// a bit for each row of the panes whose option is in `options`
unsigned int r2d_skeleton_tree_edit_rows(unsigned int options);

// Each of the calls below is a use of a R2dSkeletonTreeEditRead for skeleton_run.h. The nodes that the edit does not
// take leave its nodes first. The first root bone and the skin `default` take no Delete, and a root bone and a skin
// take no Duplicate
//
// what the pane of the edit shows: the title, the options, and for Delete the line of what else goes
void r2d_skeleton_tree_edit_opened(const Reddo2dSkeleton *skeleton, void *context);
// the options that the pane shows, for the options that are on
void r2d_skeleton_tree_edit_offered(const Reddo2dSkeleton *skeleton, void *context);
// the run of the edit, with the names of the copies for Duplicate
void r2d_skeleton_tree_edit_put(const Reddo2dSkeleton *skeleton, void *context);
// the next run of the move of a R2dSkeletonTreeKept into the skin `default`
void r2d_skeleton_tree_edit_kept(const Reddo2dSkeleton *skeleton, void *context);
// the selection of the copies, in the skeleton that has them. Their nodes take the places of the nodes of the edit
void r2d_skeleton_tree_edit_copied(const Reddo2dSkeleton *skeleton, void *context);

#endif
