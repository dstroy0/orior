// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_chain.c: the Pose tool of Spine on a chain of bones. A drag on one bone turns it to point at the pointer. A
// drag on the last bone of a chain turns each bone of the chain until the tip of the last bone reaches the pointer.
//
// The turns come from cyclic coordinate descent. Each round turns each bone round its origin, the last bone first.
// After its turn, the line from its origin to the tip points at the pointer. The turn of a bone carries each bone after
// it. The rounds end where the tip reaches the pointer, or after EDIT_CHAIN_ROUNDS rounds.
//
// The value of each bone then comes from its turned matrix under its turned parent, as the pose gives it
// (pose_internal.h). Thus a parent that scales or reflects gives the right turn of the statement
#include "edit_internal.h"

// the rounds of the descent at most, and the square of the reach at which the tip is at the pointer
#define EDIT_CHAIN_ROUNDS 32u
#define EDIT_CHAIN_REACH 0.0001f
// the least length of an axis that the tip divides by
#define EDIT_CHAIN_SMALL 0.0001f

void reddo2d_edit_chain_begun(const Reddo2dEditCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    Reddo2dEditChain *const chain = args->chain;
    const unsigned int count = (args->count < REDDO2D_BONES) ? args->count : REDDO2D_BONES;
    chain->count = count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int bone = args->bones[at];
        const Reddo2dPoseBone *const held = &pose->bones[bone];
        const PoseMatrix parent = pose_parent(pose, bone);
        chain->bones[at] = bone;
        chain->parent[at] = (Reddo2dEditMatrix){parent.a, parent.b, parent.c, parent.d, parent.x, parent.y};
        chain->world[at] = (Reddo2dEditMatrix){held->a, held->b, held->c, held->d, held->world_x, held->world_y};
        chain->local[at] = held->local;
        chain->root[at] = (pose->skeleton->bones[bone].parent == REDDO2D_NONE) ? 1u : 0u;
    }
    if (count == 0u)
    {
        return;
    }
    const Reddo2dEditMatrix last = chain->world[count - 1u];
    // the length of a bone is far inside the range of a float
    const float length = (float)pose->skeleton->bones[chain->bones[count - 1u]].value[REDDO2D_BONE_LENGTH];
    const float axis = arith_max_f32(arith_hypot_f32(last.a, last.c), EDIT_CHAIN_SMALL);
    // a bone with no length points along its axis, one unit long
    const float reach = (length > EDIT_CHAIN_SMALL) ? length : (1.0f / axis);
    chain->tip_x = last.x + (last.a * reach);
    chain->tip_y = last.y + (last.c * reach);
}

// the matrix `matrix` turned by `degrees` round its origin, the place kept
static PoseMatrix edit_chain_turned(Reddo2dEditMatrix matrix, float degrees)
{
    const float cosine = pose_cos(degrees);
    const float sine = pose_sin(degrees);
    return (PoseMatrix){.a = (cosine * matrix.a) - (sine * matrix.c),
                        .b = (cosine * matrix.b) - (sine * matrix.d),
                        .c = (sine * matrix.a) + (cosine * matrix.c),
                        .d = (sine * matrix.b) + (cosine * matrix.d),
                        .x = matrix.x,
                        .y = matrix.y};
}

unsigned int reddo2d_edit_chain_moved(const Reddo2dEditCfg *args)
{
    const Reddo2dEditChain *const chain = args->chain_read;
    const unsigned int count = chain->count;
    float place_x[REDDO2D_BONES];
    float place_y[REDDO2D_BONES];
    float turns[REDDO2D_BONES];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        place_x[at] = chain->world[at].x;
        place_y[at] = chain->world[at].y;
        turns[at] = 0.0f;
    }
    float tip_x = chain->tip_x;
    float tip_y = chain->tip_y;
    float far = ((tip_x - args->x) * (tip_x - args->x)) + ((tip_y - args->y) * (tip_y - args->y));
    for (unsigned int round = 0u; (round < EDIT_CHAIN_ROUNDS) && (far > EDIT_CHAIN_REACH); round += 1u)
    {
        for (unsigned int left = count; left > 0u; left -= 1u)
        {
            const unsigned int at = left - 1u;
            const float to = arith_atan2_f32(args->y - place_y[at], args->x - place_x[at]);
            const float from = arith_atan2_f32(tip_y - place_y[at], tip_x - place_x[at]);
            const float turn = pose_wrapped((to - from) * POSE_DEGREES);
            const float cosine = pose_cos(turn);
            const float sine = pose_sin(turn);
            // each place after the bone turns with it round its origin
            for (unsigned int after = at + 1u; after < count; after += 1u)
            {
                const float across = place_x[after] - place_x[at];
                const float down = place_y[after] - place_y[at];
                place_x[after] = place_x[at] + (cosine * across) - (sine * down);
                place_y[after] = place_y[at] + (sine * across) + (cosine * down);
            }
            const float across = tip_x - place_x[at];
            const float down = tip_y - place_y[at];
            tip_x = place_x[at] + (cosine * across) - (sine * down);
            tip_y = place_y[at] + (sine * across) + (cosine * down);
            turns[at] += turn;
        }
        far = ((tip_x - args->x) * (tip_x - args->x)) + ((tip_y - args->y) * (tip_y - args->y));
    }
    // each bone turns by the turns of the bones before it and its own, and its parent by the turns before it
    float before_turns = 0.0f;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const PoseMatrix parent = edit_chain_turned(chain->parent[at], 0.0f);
        const PoseMatrix world = edit_chain_turned(chain->world[at], 0.0f);
        const PoseMatrix parent_turned = edit_chain_turned(chain->parent[at], before_turns);
        const PoseMatrix world_turned = edit_chain_turned(chain->world[at], before_turns + turns[at]);
        Reddo2dPoseValues before = chain->local[at];
        Reddo2dPoseValues after = chain->local[at];
        pose_values_found(parent, world, (int)chain->root[at], &before);
        pose_values_found(parent_turned, world_turned, (int)chain->root[at], &after);
        args->values_out[at] = chain->local[at];
        args->values_out[at].rotation =
            edit_rounded(chain->local[at].rotation + pose_wrapped(after.rotation - before.rotation), EDIT_DRAG);
        before_turns += turns[at];
    }
    return REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION);
}
