// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_chain.c: the drag of the Pose tool of Spine on a chain of bones. A press on a bone begins the chain.
// The chain is each selected bone above the bone, from the root down, then the bone. With no selected bone above it,
// the chain is the bone alone, and it turns to point at the pointer.
//
// Each move turns the chain until the tip of its last bone reaches the pointer (edit_chain.c). In setup mode the
// statement of each bone takes its new turn, and the writes of one drag undo as one step. In animate mode the turns are
// changes that no key holds, and Auto Key keys them in one write (skeleton_editor_pose.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/edit.h"

// the chain of the drag of the Pose tool
static Reddo2dEditChain s_skeleton_chain;

void skeleton_editor_chain_begun(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int bone)
{
    unsigned int above[REDDO2D_BONES];
    unsigned int count = 0u;
    // The walk goes up from the parent of the bone to its root. Each bone takes the next place, and a selected bone
    // keeps it. A skeleton has no loop of parents, and the bound ends the walk at the most bones
    unsigned int at = skeleton->bones[bone].parent;
    for (unsigned int step = 0u; (at != REDDO2D_NONE) && (step + 1u < REDDO2D_BONES); step += 1u)
    {
        above[count] = at;
        count += skeleton_editor_bone_picked(at) ? 1u : 0u;
        at = skeleton->bones[at].parent;
    }
    unsigned int bones[REDDO2D_BONES];
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        bones[place] = above[count - 1u - place];
    }
    bones[count] = bone;
    EMBED_CALL(reddo2d_edit.chain_begun, Reddo2dEditCfg, .pose_read = pose, .bones = bones, .count = count + 1u,
               .chain = &s_skeleton_chain);
}

void skeleton_editor_chain_dragged(float x, float y, SkeletonEditorBones *set)
{
    const Reddo2dEditChain *const chain = &s_skeleton_chain;
    const unsigned int changed = EMBED_CALL(reddo2d_edit.chain_moved, Reddo2dEditCfg, .chain_read = chain, .x = x,
                                            .y = y, .values_out = set->values);
    set->count = chain->count;
    // the last bone of the chain is the bone of the press
    set->lit = chain->bones[chain->count - 1u];
    for (unsigned int at = 0u; at < chain->count; at += 1u)
    {
        set->bones[at] = chain->bones[at];
        set->from[at] = chain->local[at];
        set->changed[at] = changed;
    }
}
