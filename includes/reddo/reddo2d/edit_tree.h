// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree.h: the edits of the selected nodes of the tree of Spine, any count of them and of any type. Each edit is
// one run of the text. Delete is in edit_tree_delete.c
#ifndef REDDO2D_EDIT_TREE_H
#define REDDO2D_EDIT_TREE_H

#include "edit.h"

typedef struct Reddo2dEditTreeCfg Reddo2dEditTreeCfg;

// The kinds of a node that no name of the table of names gives, after the kinds of skeleton.h. The index of an
// attachment is its place in the table of attachments. A placeholder is each attachment of one name in one `slot`, and
// its index is the place of one of them
#define REDDO2D_TREE_ATTACHMENT 7u
#define REDDO2D_TREE_PLACEHOLDER 8u

// The option of Delete of a skin that deletes the skin placeholders that no other skin fills. Without it, each of them
// stays as a statement `placeholder`
#define REDDO2D_TREE_PLACEHOLDERS 1u

// What a delete takes away besides the nodes that it names, for the message of the editor
typedef struct
{
    unsigned int constraints;
    unsigned int linked_meshes;
    unsigned int attachment_keys;
} Reddo2dEditTreeGone;

// Delete of Spine for the `nodes` nodes at `nodes_read`, each a REDDO2D_SKELETON_PLACE. What names them goes too:
// - the bones, the slots and the attachments under a bone, and the attachments of a `slot`
// - a constraint whose target goes, and one whose last bone goes. Another constraint loses the bone from its `bones`
// - the linked meshes of a mesh
// - each key of what goes, and each `time` that has no key after that
// - the names in the skins, in the `slot` records and in the clips
// - the weights of a bone, which go to the other bones of each vertex. The deform keys follow the new weights
//
// The keys of the draw order keep the order of the slots that stay. An animation whose `start` is past its last key
// loses its `start`.
//
// The change goes onto `out` as one run of the `length` bytes at `text`. The first line goes into `places_out`, and
// then the line after the last, 0 for the end of the text. `pose_read` is the setup pose in the world, and `gone_out`
// can be NULL. 1, or 0 where the nodes give no change, where they name the skin `default`, where `out` is full or where
// the pool of `owner` has no cell
int reddo2d_edit_tree_deleted(const Reddo2dEditTreeCfg *args);

struct Reddo2dEditTreeCfg
{
    const Reddo2dSkeleton *skeleton_read;
    const Reddo2dPose *pose_read;
    const char *text;
    unsigned int length;
    const unsigned int *nodes_read;
    unsigned int nodes;
    unsigned int options;
    VerbaLinea *out;
    unsigned int *places_out;
    Reddo2dEditTreeGone *gone_out;
    const CellOwner *owner;
};

typedef struct
{
    int (*deleted)(const Reddo2dEditTreeCfg *args);
} Reddo2dEditTreeNs;
EMBED_TABLE_LAYOUT(Reddo2dEditTreeNs, deleted);
EMBED_TABLE_STORAGE Reddo2dEditTreeNs reddo2d_edit_tree EMBED_UNUSED = {
    .deleted = reddo2d_edit_tree_deleted,
};

#endif
