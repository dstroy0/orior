// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_skin.c: the skin bones and the skin constraints of a pose, as Skeleton.updateCache of the runtimes of Spine
// finds them. A bone with `skin true` is active only where the skin of the pose names it. The parents of a bone that
// the skin names are active with it, and each other bone is active.
//
// A constraint is active where the bone of its target is active. A constraint with `skin true` must also be in the
// skin of the pose. The world applies the active constraints alone, and a `slot` of a bone that is not active shows no
// attachment
#include "pose_internal.h"

#include "memoria_operor/memoria_operor.h"

// the bit of `place` put on in `bits`
static void skin_bit_put(unsigned long long *bits, unsigned int place)
{
    bits[place >> 6u] |= 1ULL << (place & 63u);
}

// The bone of the target of the constraint `constraint`: a bone, the bone of a `slot`, or else the first bone of the
// constraint. REDDO2D_NONE where the constraint has none
static unsigned int skin_target_bone(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *constraint)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(constraint->target);
    const unsigned int index = REDDO2D_SKELETON_INDEX(constraint->target);
    if ((constraint->target != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_BONE))
    {
        return index;
    }
    if ((constraint->target != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_SLOT))
    {
        return skeleton->slots[index].bone;
    }
    return (constraint->links != 0u) ? REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]) : REDDO2D_NONE;
}

// The bits of each bone and each constraint that the skin `skin` names put on. A bone puts its bit and the bits of its
// parents into the pose, and a constraint puts its bit into `named`
static void skin_named(Reddo2dPose *pose, const Reddo2dSkin *skin, unsigned long long *named)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    for (unsigned int at = 0u; at < skin->links; at += 1u)
    {
        const unsigned int place = skeleton->links[skin->first_link + at];
        const unsigned int index = REDDO2D_SKELETON_INDEX(place);
        if (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_CONSTRAINT)
        {
            skin_bit_put(named, index);
        }
        // the walk goes up the parents to a root, whose parent is REDDO2D_NONE
        for (unsigned int bone = (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_BONE) ? index : REDDO2D_NONE;
             bone != REDDO2D_NONE; bone = skeleton->bones[bone].parent)
        {
            skin_bit_put(pose->bones_active, bone);
        }
    }
}

void pose_skin_activated(Reddo2dPose *pose)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pose->bones_active, .val = 0, .bytes = sizeof(pose->bones_active));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pose->constraints_active, .val = 0,
               .bytes = sizeof(pose->constraints_active));
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        // a bone outside the skins is active, and its bit is 1
        const unsigned long long free = (skeleton->bones[at].value[REDDO2D_BONE_SKIN] == 0.0) ? 1ULL : 0ULL;
        pose->bones_active[at >> 6u] |= free << (at & 63u);
    }
    unsigned long long named[POSE_CONSTRAINT_WORDS] = {0ULL};
    if (pose->skin < skeleton->count.skins)
    {
        skin_named(pose, &skeleton->skins[pose->skin], named);
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const unsigned int bone = skin_target_bone(skeleton, constraint);
        const int target = (bone == REDDO2D_NONE) || pose_bit(pose->bones_active, bone);
        const int skin = (constraint->value[REDDO2D_CONSTRAINT_SKIN] == 0.0) || pose_bit(named, at);
        // an active constraint has the bit 1
        pose->constraints_active[at >> 6u] |= (unsigned long long)(target && skin) << (at & 63u);
    }
}
