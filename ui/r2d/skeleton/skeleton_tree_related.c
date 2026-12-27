// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_tree_related.c: the nodes that a node of the tree belongs to or uses
#include "skeleton_tree_related.h"

_Static_assert((R2D_SKELETON_RELATED_CONSTRAINT + REDDO2D_CONSTRAINT_KINDS) == R2D_SKELETON_RELATED_SKIN,
               "skeleton_tree_related.c: each kind of constraint has a type of related nodes");

static void related_put(R2dSkeletonTreeRelated *read, unsigned int type, unsigned int node)
{
    read->types |= 1u << type;
    int known = (type != read->type) || (read->count >= read->room);
    for (unsigned int at = 0u; !known && (at < read->count); at += 1u)
    {
        known = read->nodes[at] == node;
    }
    if (!known)
    {
        read->nodes[read->count] = node;
        read->count += 1u;
    }
}

// the constraints that move the bone `node` or have it or the `slot` `node` as the target, and the skins that name it
static void related_users_put(const Reddo2dSkeleton *skeleton, unsigned int node, R2dSkeletonTreeRelated *read)
{
    const int bone = REDDO2D_SKELETON_KIND(node) == REDDO2D_SKELETON_BONE;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        // the target of a path constraint is a `slot`, that of a slider is an animation, and that of the others is a
        // bone
        const int fits = (constraint->kind == REDDO2D_CONSTRAINT_PATH) != bone;
        int uses = fits && (constraint->kind < REDDO2D_CONSTRAINT_PHYSICS) &&
                   (REDDO2D_SKELETON_INDEX(constraint->target) == REDDO2D_SKELETON_INDEX(node));
        for (unsigned int link = 0u; bone && (link < constraint->links); link += 1u)
        {
            uses |=
                REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]) == REDDO2D_SKELETON_INDEX(node);
        }
        if (uses)
        {
            related_put(read, R2D_SKELETON_RELATED_CONSTRAINT + constraint->kind,
                        REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at));
        }
    }
}

static void related_skins_put(const Reddo2dSkeleton *skeleton, unsigned int node, R2dSkeletonTreeRelated *read)
{
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const Reddo2dSkin *const skin = &skeleton->skins[at];
        int names = 0;
        for (unsigned int link = 0u; link < skin->links; link += 1u)
        {
            names |= skeleton->links[skin->first_link + link] == node;
        }
        if (names)
        {
            related_put(read, R2D_SKELETON_RELATED_SKIN, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, at));
        }
    }
}

// the sliders that apply the animation `node`
static void related_sliders_put(const Reddo2dSkeleton *skeleton, unsigned int node, R2dSkeletonTreeRelated *read)
{
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        if ((constraint->kind == REDDO2D_CONSTRAINT_SLIDER) &&
            (REDDO2D_SKELETON_INDEX(constraint->target) == REDDO2D_SKELETON_INDEX(node)))
        {
            related_put(read, R2D_SKELETON_RELATED_CONSTRAINT + REDDO2D_CONSTRAINT_SLIDER,
                        REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at));
        }
    }
}

// the bones that the constraint `at` moves or reads, and its target
static void related_constraint_put(const Reddo2dSkeleton *skeleton, unsigned int at, R2dSkeletonTreeRelated *read)
{
    const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
    for (unsigned int link = 0u; link < constraint->links; link += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]);
        related_put(read, R2D_SKELETON_RELATED_BONE, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, bone));
    }
    // a physics constraint has no target, and that of a slider is an animation
    if (constraint->kind >= REDDO2D_CONSTRAINT_PHYSICS)
    {
        return;
    }
    const int pathed = constraint->kind == REDDO2D_CONSTRAINT_PATH;
    const unsigned int target = REDDO2D_SKELETON_INDEX(constraint->target);
    related_put(read, pathed ? R2D_SKELETON_RELATED_SLOT : R2D_SKELETON_RELATED_BONE,
                REDDO2D_SKELETON_PLACE(pathed ? REDDO2D_SKELETON_SLOT : REDDO2D_SKELETON_BONE, target));
}

// the `slot` of the attachment `at`, and the source of a linked mesh or the linked meshes of a mesh
static void related_attachment_put(const Reddo2dSkeleton *skeleton, unsigned int at, int meshes,
                                   R2dSkeletonTreeRelated *read)
{
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    related_put(read, R2D_SKELETON_RELATED_SLOT, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, attachment->slot));
    if (meshes && (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) &&
        (attachment->parent < skeleton->count.attachments))
    {
        related_put(read, R2D_SKELETON_RELATED_MESH,
                    REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, attachment->parent));
    }
    const int sources = meshes && (attachment->type == REDDO2D_ATTACHMENT_MESH);
    for (unsigned int other = 0u; sources && (other < skeleton->count.attachments); other += 1u)
    {
        if ((skeleton->attachments[other].type == REDDO2D_ATTACHMENT_LINKEDMESH) &&
            (skeleton->attachments[other].parent == at))
        {
            related_put(read, R2D_SKELETON_RELATED_MESH, REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, other));
        }
    }
}

// the nodes that the node `node` of `skeleton` belongs to or uses, into `read`
static void related_node_put(const Reddo2dSkeleton *skeleton, unsigned int node, R2dSkeletonTreeRelated *read)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    const unsigned int at = REDDO2D_SKELETON_INDEX(node);
    if ((kind == REDDO2D_SKELETON_BONE) && (at < skeleton->count.bones))
    {
        related_users_put(skeleton, node, read);
        related_skins_put(skeleton, node, read);
    }
    else if ((kind == REDDO2D_SKELETON_SLOT) && (at < skeleton->count.slots))
    {
        related_put(read, R2D_SKELETON_RELATED_BONE,
                    REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, skeleton->slots[at].bone));
        related_users_put(skeleton, node, read);
    }
    else if ((kind == REDDO2D_SKELETON_CONSTRAINT) && (at < skeleton->count.constraints))
    {
        related_constraint_put(skeleton, at, read);
        related_skins_put(skeleton, node, read);
    }
    else if ((kind == REDDO2D_SKELETON_ANIMATION) && (at < skeleton->count.animations))
    {
        related_sliders_put(skeleton, node, read);
    }
    else if (((kind == REDDO2D_NODE_ATTACHMENT) || (kind == REDDO2D_NODE_PLACEHOLDER)) &&
             (at < skeleton->count.attachments))
    {
        related_attachment_put(skeleton, at, kind == REDDO2D_NODE_ATTACHMENT, read);
    }
}

void r2d_skeleton_tree_related_found(const Reddo2dSkeleton *skeleton, void *context)
{
    R2dSkeletonTreeRelated *const read = (R2dSkeletonTreeRelated *)context;
    for (unsigned int at = 0u; at < read->from_count; at += 1u)
    {
        related_node_put(skeleton, read->from[at], read);
    }
}
