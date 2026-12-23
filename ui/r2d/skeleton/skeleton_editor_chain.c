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

// The drag of the Pose tool. It keeps the chain of the edit and the line of the statement of each bone, from 0. It
// keeps the new values of each bone at the last move too
typedef struct
{
    Reddo2dEditChain chain;
    unsigned long long lines[REDDO2D_BONES];
    Reddo2dPoseValues values[REDDO2D_BONES];
} SkeletonChain;

static SkeletonChain s_skeleton_chain;

void skeleton_editor_chain_begun(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int bone)
{
    SkeletonChain *const held = &s_skeleton_chain;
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
               .chain = &held->chain);
    for (unsigned int place = 0u; place <= count; place += 1u)
    {
        // the lines of a skeleton count from 1, and the lines of the view from 0
        held->lines[place] = (unsigned long long)skeleton->bones[bones[place]].line - 1ULL;
    }
}

int skeleton_editor_chain_dragged(const char *key, float x, float y, unsigned int drag, int *written)
{
    SkeletonChain *const held = &s_skeleton_chain;
    const unsigned int count = held->chain.count;
    const unsigned int changed = EMBED_CALL(reddo2d_edit.chain_moved, Reddo2dEditCfg, .chain_read = &held->chain,
                                            .x = x, .y = y, .values_out = held->values);
    if (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        unsigned int bits[REDDO2D_BONES];
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            bits[at] = changed;
        }
        *written = skeleton_editor_chain_keyed(held->chain.bones, count, held->values, bits, drag);
        // the bones on show follow each move
        return 1;
    }
    // the first write begins the step of undo, where the drag has none, and each later write joins it
    unsigned int step = drag;
    int any = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int taken = skeleton_editor_line_written(key, held->lines[at], &held->values[at], changed, step);
        any = any || taken;
        step = taken ? VIEW_DRAG_MOVED : step;
    }
    *written = any;
    return any;
}
