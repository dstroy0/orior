// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_weight_act.c: the actions of the Weights view on the weights of one attachment
#include "skeleton_weight_act.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The bones that Bind holds bound to the attachment of `weigh`. The first bones take the weights of Auto
static int act_bound(const R2dSkeletonWeightActCfg *args, const Reddo2dWeightsCfg *weigh)
{
    unsigned int bones[REDDO2D_BONES];
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < args->pose_read->skeleton->count.bones; bone += 1u)
    {
        bones[count] = bone;
        // a bit adds 1 or 0
        count += (unsigned int)((args->bound_read[bone / 64u] >> (bone % 64u)) & 1ULL);
    }
    Reddo2dWeightsCfg bound = *weigh;
    bound.bones = bones;
    bound.count = count;
    return (count != 0u) && reddo2d_weights.bound(&bound);
}

// Weld: the weights of `weigh` from those of the other attachment
static int act_welded(const R2dSkeletonWeightActCfg *args, const Reddo2dWeightsCfg *weigh)
{
    Reddo2dWeightsCfg weld = *weigh;
    weld.weights_read = args->other_read;
    weld.mesh_read = args->other_mesh_read;
    weld.options = args->weld;
    const unsigned int welds = reddo2d_weights.welded(&weld);
    *args->welds_out += welds;
    return welds != 0u;
}

// the bone of the skeleton that has the name of the copied bone `bone`, REDDO2D_NONE for none
static unsigned int copied_bone(const R2dSkeletonWeightActCfg *args, unsigned int bone)
{
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->bones[at].name, .other = args->names[bone],
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : found;
    }
    return found;
}

// The copied bones bound to the attachment of `weigh` after those of its list. A bone that the skeleton does not have
// stays out. 1 where the list has a new bone
static int act_bones_pasted(const R2dSkeletonWeightActCfg *args, const Reddo2dWeightsCfg *weigh)
{
    unsigned int bones[REDDO2D_BOUND_BONES];
    unsigned int count = 0u;
    for (unsigned int bone = 0u; bone < args->other_read->bones; bone += 1u)
    {
        bones[count] = copied_bone(args, bone);
        count += (bones[count] != REDDO2D_NONE) ? 1u : 0u;
    }
    const unsigned int before = weigh->weights->bones;
    Reddo2dWeightsCfg bound = *weigh;
    bound.bones = bones;
    bound.count = count;
    return (count != 0u) && reddo2d_weights.bound(&bound) && (weigh->weights->bones != before);
}

// The copied weights put on the selected vertices of `weigh`. Each copied bone is the bone of its name in the skeleton,
// and a name that the skeleton does not have pastes nothing
static int act_pasted(const R2dSkeletonWeightActCfg *args, const Reddo2dWeightsCfg *weigh)
{
    Reddo2dEditWeights *const copied = args->room_out;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = copied, .src = args->other_read,
               .bytes = EMBED_SIZEOF(Reddo2dEditWeights));
    for (unsigned int bone = 0u; bone < copied->bones; bone += 1u)
    {
        const unsigned int found = copied_bone(args, bone);
        if (found == REDDO2D_NONE)
        {
            return 0;
        }
        copied->bone[bone] = found;
    }
    Reddo2dWeightsCfg paste = *weigh;
    paste.weights_read = copied;
    paste.picks_read = args->copied_picks_read;
    return reddo2d_weights.pasted(&paste);
}

// the action done on the table of `weigh`. 1 where the table changed
static int act_done(const R2dSkeletonWeightActCfg *args, const Reddo2dWeightsCfg *weigh)
{
    switch (args->work_read->action)
    {
    case R2D_SKELETON_WEIGHTS_BIND:
        return act_bound(args, weigh);
    case R2D_SKELETON_WEIGHTS_REMOVE:
        reddo2d_weights.removed(weigh);
        return weigh->bone_picks != 0ULL;
    case R2D_SKELETON_WEIGHTS_AUTO:
        return (weigh->weights->bones != 0u) && reddo2d_weights.automatic(weigh);
    case R2D_SKELETON_WEIGHTS_SMOOTH:
        reddo2d_weights.smoothed(weigh);
        return weigh->weights->bones != 0u;
    case R2D_SKELETON_WEIGHTS_PRUNE:
        return reddo2d_weights.pruned(weigh) != 0u;
    case R2D_SKELETON_WEIGHTS_WELD:
        return act_welded(args, weigh);
    case R2D_SKELETON_WEIGHTS_SWAP:
        return reddo2d_weights.swapped(weigh);
    case R2D_SKELETON_WEIGHTS_UPDATE:
        reddo2d_weights.updated(weigh);
        return weigh->weights->bones != 0u;
    case R2D_SKELETON_WEIGHTS_STROKE:
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = weigh->weights->weight, .src = args->other_read->weight,
                   .bytes = EMBED_SIZEOF(args->other_read->weight));
        return 1;
    case R2D_SKELETON_WEIGHTS_PASTE:
        return act_pasted(args, weigh);
    case R2D_SKELETON_WEIGHTS_BONES_PASTE:
        return act_bones_pasted(args, weigh);
    default:
        reddo2d_weights.ordered(weigh);
        return 1;
    }
}

int r2d_skeleton_weight_act_changed(const R2dSkeletonWeightActCfg *args)
{
    Reddo2dWeightsCfg weigh = {.pose_read = args->pose_read,
                               .vertices_read = args->vertices_read,
                               .vertices_out = args->vertices_out,
                               .mesh_read = args->mesh_read,
                               .mesh_out = args->mesh_out,
                               .weights = args->made_out,
                               .bone_picks = args->bone_picks,
                               .vertex_picks = args->vertex_picks,
                               .count = args->most,
                               .value = args->least,
                               .from = args->work_read->from,
                               .to = args->work_read->to,
                               .owner = args->owner};
    if (!reddo2d_weights.taken(&weigh))
    {
        return 0;
    }
    args->made_out->locked = args->locked;
    if (!act_done(args, &weigh))
    {
        return 0;
    }
    weigh.weights_read = args->made_out;
    return reddo2d_weights.put(&weigh);
}

int r2d_skeleton_weight_act_kept(const R2dSkeletonWeightActCfg *args)
{
    unsigned int bones[REDDO2D_BOUND_BONES];
    Reddo2dWeightsCfg weigh = {.pose_read = args->pose_read,
                               .vertices_read = &args->mesh_read->set,
                               .weights = args->room_out,
                               .owner = args->owner};
    if (!reddo2d_weights.taken(&weigh))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bones, .src = args->room_out->bone, .bytes = EMBED_SIZEOF(bones));
    weigh.vertices_read = &args->mesh_out->set;
    weigh.mesh_read = args->mesh_out;
    weigh.mesh_out = args->mesh_room;
    weigh.weights = args->made_out;
    weigh.weights_read = args->made_out;
    weigh.bones = bones;
    weigh.count = args->room_out->bones;
    if (!reddo2d_weights.taken(&weigh) || !reddo2d_weights.bound(&weigh) || !reddo2d_weights.put(&weigh))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->mesh_out, .src = args->mesh_room,
               .bytes = EMBED_SIZEOF(Reddo2dEditMesh));
    return 1;
}
