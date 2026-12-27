// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// warning.c: the warnings of a skeleton, by the rules of Spine for skins, for physics constraints and for Chain Scale.
// Each set of records is a set of bits. One walk of the skins gives the sets of all of them
#include "warning.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the place of the word `chainScale` among the rotate modes of a path constraint
#define WARNING_CHAIN_SCALE 2.0

_Static_assert(REDDO2D_CONSTRAINTS <= 64u, "warning.c: a word has a bit for each constraint");

// 1 where the set `set` has the bone `bone`
static unsigned long long warning_has(const unsigned long long *set, unsigned int bone)
{
    return (set[(bone / 64u) % REDDO2D_WARNING_WORDS] >> (bone % 64u)) & 1ULL;
}

static void warning_put(unsigned long long *set, unsigned int bone, unsigned long long bit)
{
    set[(bone / 64u) % REDDO2D_WARNING_WORDS] |= bit << (bone % 64u);
}

// The skin bones that the skin `skin` names into the set `bones`. A named bone with `skin false` is active with each
// skin, and is not in the set. The answer has a bit for each constraint that the skin names
static unsigned long long warning_skin_read(const Reddo2dSkeleton *skeleton, unsigned int skin,
                                            unsigned long long *bones)
{
    unsigned long long constraints = 0ULL;
    const Reddo2dSkin *const record = &skeleton->skins[skin];
    for (unsigned int at = 0u; at < record->links; at += 1u)
    {
        const unsigned int place = skeleton->links[record->first_link + at];
        const unsigned int index = REDDO2D_SKELETON_INDEX(place);
        const unsigned long long bone = REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_BONE;
        const int own = (bone != 0ULL) && (skeleton->bones[index].value[REDDO2D_BONE_SKIN] != 0.0);
        warning_put(bones, index % REDDO2D_BONES, (unsigned long long)own);
        constraints |= (bone ^ 1ULL) << (index % 64u);
    }
    return constraints;
}

// the count of the bones that `constraint` moves by its links. The bone of a slider is one that it reads
static unsigned int warning_links(const Reddo2dConstraint *constraint)
{
    return (constraint->kind == REDDO2D_CONSTRAINT_SLIDER) ? 0u : constraint->links;
}

// The bone of the target of `constraint`, or the bone that a slider reads. REDDO2D_NONE for a physics constraint, and
// for a slider with no bone
static unsigned int warning_target(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *constraint)
{
    const unsigned int target = REDDO2D_SKELETON_INDEX(constraint->target);
    if (constraint->kind == REDDO2D_CONSTRAINT_PHYSICS)
    {
        return REDDO2D_NONE;
    }
    if (constraint->kind == REDDO2D_CONSTRAINT_SLIDER)
    {
        return (constraint->links != 0u) ? REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link])
                                         : REDDO2D_NONE;
    }
    return (constraint->kind == REDDO2D_CONSTRAINT_PATH) ? skeleton->slots[target].bone : target;
}

// 1 where the values of the path constraint or of the physics constraint `constraint` give it a warning
static unsigned long long warning_valued(const Reddo2dSkeleton *skeleton, const Reddo2dConstraint *constraint)
{
    const double *const value = constraint->value;
    if (constraint->links == 0u)
    {
        return 0ULL;
    }
    const unsigned int first = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]);
    if (constraint->kind == REDDO2D_CONSTRAINT_PHYSICS)
    {
        const int turns = (value[REDDO2D_PHYSICS_ROTATE] > 0.0) || (value[REDDO2D_PHYSICS_SCALE_X] > 0.0) ||
                          (value[REDDO2D_PHYSICS_SHEAR_X] > 0.0);
        const int moves = turns || (value[REDDO2D_PHYSICS_X] > 0.0) || (value[REDDO2D_PHYSICS_Y] > 0.0);
        const int length = skeleton->bones[first].value[REDDO2D_BONE_LENGTH] != 0.0;
        return (unsigned long long)(!moves || (turns && !length));
    }
    if ((constraint->kind != REDDO2D_CONSTRAINT_PATH) || (value[REDDO2D_PATH_ROTATE_MODE] != WARNING_CHAIN_SCALE))
    {
        return 0ULL;
    }
    int beside = 1;
    int under = 1;
    for (unsigned int at = 1u; at < constraint->links; at += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + at]);
        beside = beside && (skeleton->bones[bone].parent == skeleton->bones[first].parent);
        under = under && (skeleton->bones[bone].parent == first);
    }
    return (unsigned long long)(!beside && !under);
}

void reddo2d_warning_read(const Reddo2dWarningCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dWarnings *const warnings = args->warnings_out;
    *warnings = (Reddo2dWarnings){0};
    // the constraints that a skin names with one of their bones
    unsigned long long joined = 0ULL;
    for (unsigned int skin = 0u; skin < skeleton->count.skins; skin += 1u)
    {
        unsigned long long own[REDDO2D_WARNING_WORDS] = {0ULL};
        // the bones of the skin, and each bone under one of them
        unsigned long long under[REDDO2D_WARNING_WORDS] = {0ULL};
        const unsigned long long named = warning_skin_read(skeleton, skin, own);
        for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
        {
            const unsigned int parent = skeleton->bones[bone].parent;
            const unsigned long long over = (parent < bone) ? warning_has(under, parent) : 0ULL;
            const unsigned long long has = warning_has(own, bone);
            warning_put(under, bone, over | has);
            warning_put(warnings->bones, bone, over & (has ^ 1ULL));
            warning_put(warnings->skinned, bone, has);
        }
        for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
        {
            const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
            const unsigned long long has = (named >> at) & 1ULL;
            const unsigned int target = warning_target(skeleton, constraint);
            const unsigned long long aimed = (target != REDDO2D_NONE) ? warning_has(own, target) : 0ULL;
            unsigned long long moved = 0ULL;
            for (unsigned int link = 0u; link < warning_links(constraint); link += 1u)
            {
                moved |= warning_has(own, REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]));
            }
            warnings->constraints |= (aimed & (has ^ 1ULL)) << at;
            joined |= (moved & has) << at;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        unsigned long long every = (unsigned long long)(warning_links(constraint) != 0u);
        for (unsigned int link = 0u; link < warning_links(constraint); link += 1u)
        {
            every &=
                warning_has(warnings->skinned, REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]));
        }
        const unsigned long long apart = every & (((joined >> at) & 1ULL) ^ 1ULL);
        warnings->constraints |= (apart | warning_valued(skeleton, constraint)) << at;
    }
}

int reddo2d_warning_attached(const Reddo2dWarningCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const attachment = &skeleton->attachments[args->attachment];
    const Reddo2dAttachment *weights = attachment;
    // a linked mesh has the weights of its parent
    for (unsigned int step = 0u;
         (weights->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (weights->parent < skeleton->count.attachments) &&
         (step < skeleton->count.attachments);
         step += 1u)
    {
        weights = &skeleton->attachments[weights->parent];
    }
    // an attachment of the skin `default` is in no skin of Spine
    const int in_skin = (attachment->skin < skeleton->count.skins) &&
                        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->skins[attachment->skin].name,
                                    .other = "default", .cap = REDDO2D_CHAIN_BYTES);
    unsigned long long own[REDDO2D_WARNING_WORDS] = {0ULL};
    if (in_skin)
    {
        (void)warning_skin_read(skeleton, attachment->skin, own);
    }
    unsigned long long warned = 0ULL;
    for (unsigned int at = 0u; at < weights->links; at += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[weights->first_link + at]);
        const unsigned long long other =
            in_skin ? (warning_has(args->warnings_read->skinned, bone) & (warning_has(own, bone) ^ 1ULL)) : 0ULL;
        warned |= warning_has(args->warnings_read->bones, bone) | other;
    }
    return warned != 0ULL;
}
