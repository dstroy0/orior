// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_related.h: the nodes that a node of the tree belongs to or uses, for the select buttons of Spine. The
// call is a use of a skeleton (skeleton_run.h), and it holds no state (skeleton_tree_related.c)
#ifndef R2D_SKELETON_TREE_RELATED_H
#define R2D_SKELETON_TREE_RELATED_H
#include "../../../includes/reddo/reddo2d/edit_tree.h"

// The types of the nodes that a selected node belongs to or uses. First come the `slot` and the bones.
// The four kinds of constraints follow, in the order of REDDO2D_CONSTRAINT_*. Last come the skins, and the source or
// the linked meshes of a mesh
#define R2D_SKELETON_RELATED_SLOT 0u
#define R2D_SKELETON_RELATED_BONE 1u
#define R2D_SKELETON_RELATED_CONSTRAINT 2u
#define R2D_SKELETON_RELATED_SKIN 6u
#define R2D_SKELETON_RELATED_MESH 7u
#define R2D_SKELETON_RELATED_TYPES 8u

// The find of the nodes that the `from_count` nodes at `from` belong to or use, and a bit for each type of them. The
// nodes of the type `type` go into `nodes`, which has room for `room` of them. REDDO2D_NONE collects no node
typedef struct
{
    const unsigned int *from;
    unsigned int from_count;
    unsigned int type;
    unsigned int types;
    unsigned int *nodes;
    unsigned int count;
    unsigned int room;
} R2dSkeletonTreeRelated;

// the find of the R2dSkeletonTreeRelated `context`
void r2d_skeleton_tree_related_found(const Reddo2dSkeleton *skeleton, void *context);

typedef struct
{
    void (*found)(const Reddo2dSkeleton *skeleton, void *context);
} R2dSkeletonTreeRelatedNs;
EMBED_TABLE_LAYOUT(R2dSkeletonTreeRelatedNs, found);
EMBED_TABLE_STORAGE R2dSkeletonTreeRelatedNs r2d_skeleton_tree_related EMBED_UNUSED = {
    .found = r2d_skeleton_tree_related_found,
};

#endif
