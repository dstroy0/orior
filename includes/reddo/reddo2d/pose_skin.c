// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_skin.c: the skin bones and the skin constraints of a pose, as Skeleton.updateCache of the runtimes of Spine
// finds them. A bone with `skin true` is active only where the skin of the pose names it. The parents of a bone that
// the skin names are active with it, and each other bone is active.
//
// A constraint is active where the bone of its target is active. A constraint with `skin true` must also be in the
// skin of the pose. The world applies the active constraints alone, and a `slot` of a bone that is not active shows no
// attachment. Where each bone is active, as in Spine with Hide viewport skin bones off, the skin chooses the
// constraints alone.
//
// A pose can have more skins than one, as the pinned skins of Spine give it. What one of them names is active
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
// parents into `bones`, and a constraint puts its bit into `named`
static void skin_named(const Reddo2dSkeleton *skeleton, const Reddo2dSkin *skin, unsigned long long *bones,
                       unsigned long long *named)
{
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
            skin_bit_put(bones, bone);
        }
    }
}

unsigned int pose_skins_put(const Reddo2dPoseCfg *args, unsigned int *skins_out)
{
    const unsigned int skins = args->skeleton_read->count.skins;
    const unsigned int pins = (args->pins < REDDO2D_SKINS) ? args->pins : REDDO2D_SKINS;
    int pinned = 0;
    for (unsigned int at = 0u; at < pins; at += 1u)
    {
        pinned = pinned || (args->pins_read[at] == args->skin);
    }
    unsigned int count = 0u;
    if (!pinned && (args->skin < skins))
    {
        skins_out[0] = args->skin;
        count = 1u;
    }
    for (unsigned int at = 0u; (at < pins) && (count < REDDO2D_SKINS); at += 1u)
    {
        // a pin past the table of the skins goes under the next one
        skins_out[count] = args->pins_read[at];
        count += (args->pins_read[at] < skins) ? 1u : 0u;
    }
    return count;
}

// The bits of the bones and the constraints of `skeleton` that are active in the `count` skins at `skins` into `bones`
// and `constraints`. `every` makes each bone active
static void skin_bits_put(const Reddo2dSkeleton *skeleton, const unsigned int *skins, unsigned int count, int every,
                          unsigned long long *bones, unsigned long long *constraints)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bones, .val = 0,
               .bytes = REDDO2D_POSE_BONE_WORDS * EMBED_SIZEOF(unsigned long long));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = constraints, .val = 0,
               .bytes = REDDO2D_POSE_CONSTRAINT_WORDS * EMBED_SIZEOF(unsigned long long));
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        // a bone outside the skins is active, and its bit is 1
        const unsigned long long free = (every || (skeleton->bones[at].value[REDDO2D_BONE_SKIN] == 0.0)) ? 1ULL : 0ULL;
        bones[at >> 6u] |= free << (at & 63u);
    }
    unsigned long long named[POSE_CONSTRAINT_WORDS] = {0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        skin_named(skeleton, &skeleton->skins[skins[at]], bones, named);
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const unsigned int bone = skin_target_bone(skeleton, constraint);
        const int target = (bone == REDDO2D_NONE) || pose_bit(bones, bone);
        const int skinned = (constraint->value[REDDO2D_CONSTRAINT_SKIN] == 0.0) || pose_bit(named, at);
        // an active constraint has the bit 1
        constraints[at >> 6u] |= (unsigned long long)(target && skinned) << (at & 63u);
    }
}

void pose_skin_activated(Reddo2dPose *pose, int every)
{
    skin_bits_put(pose->skeleton, pose->skins, pose->skins_count, every, pose->bones_active, pose->constraints_active);
}

void reddo2d_pose_active(const Reddo2dPoseCfg *args)
{
    unsigned int skins[REDDO2D_SKINS];
    const unsigned int count = pose_skins_put(args, skins);
    skin_bits_put(args->skeleton_read, skins, count, args->every_bone != 0u, args->bones_out, args->constraints_out);
}
