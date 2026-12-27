// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exported.c: the records with `Export` off taken out of a skeleton. One walk gives each record that stays its new
// place. The keys go first, as they find their attachments in the whole table. Then each table closes its gaps in its
// own order, and so the tables stay sorted
#include "exported.h"

// the new places of the attachments, the skins and the animations, REDDO2D_NONE for a record that goes
typedef struct
{
    unsigned int attachments[REDDO2D_ATTACHMENTS];
    unsigned int skins[REDDO2D_SKINS];
    unsigned int animations[REDDO2D_ANIMATIONS];
} ExportedPlaces;

int reddo2d_exported_attachment(const Reddo2dExportedCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int at = args->at;
    int kept = 1;
    // the read refuses a ring of parents, and the count of the attachments ends the walk
    for (unsigned int step = 0u; kept && (at != REDDO2D_NONE) && (step < skeleton->count.attachments); step += 1u)
    {
        const Reddo2dAttachment *const own = &skeleton->attachments[at];
        const int skinned = args->skins && (own->skin != REDDO2D_NONE);
        kept =
            (own->value[REDDO2D_ATTACHMENT_EXPORT] != 0.0) && (!skinned || (skeleton->skins[own->skin].exported != 0u));
        at = (own->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? own->parent : REDDO2D_NONE;
    }
    return kept;
}

// 1 where a slider of `skeleton` applies the animation `animation`
static int exported_slid(const Reddo2dSkeleton *skeleton, unsigned int animation)
{
    int slid = 0;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        slid |= skeleton->constraints[at].target == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, animation);
    }
    return slid;
}

// the new place of each record of `skeleton` into `places`
static void exported_placed(const Reddo2dSkeleton *skeleton, ExportedPlaces *places)
{
    unsigned int next = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const int kept = EMBED_CALL(reddo2d_exported.attachment, Reddo2dExportedCfg, .skeleton_read = skeleton,
                                    .at = at, .skins = 1);
        places->attachments[at] = kept ? next : REDDO2D_NONE;
        next += kept ? 1u : 0u;
    }
    next = 0u;
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const int kept = skeleton->skins[at].exported != 0u;
        places->skins[at] = kept ? next : REDDO2D_NONE;
        next += kept ? 1u : 0u;
    }
    next = 0u;
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        // a slider applies its animation, and thus that animation goes out with it
        const int kept = (skeleton->animations[at].exported != 0u) || exported_slid(skeleton, at);
        places->animations[at] = kept ? next : REDDO2D_NONE;
        next += kept ? 1u : 0u;
    }
}

// 1 where the name `name` still names an attachment of the `slot` at `slot`. A name that no skin has stays as it is
static int exported_named(const Reddo2dSkeleton *skeleton, const ExportedPlaces *places, unsigned int slot,
                          const char *name)
{
    unsigned int found = 0u;
    unsigned int kept = 0u;
    for (unsigned int skin = 0u; skin < skeleton->count.skins; skin += 1u)
    {
        const unsigned int at = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                           .skin = skin, .slot = slot, .name = name);
        found += (at != REDDO2D_NONE) ? 1u : 0u;
        kept += ((at != REDDO2D_NONE) && (places->attachments[at] != REDDO2D_NONE)) ? 1u : 0u;
    }
    return (found == 0u) || (kept != 0u);
}

// 1 where the key `key` stays: the key of an attachment goes with it
static int exported_key(const Reddo2dSkeleton *skeleton, const ExportedPlaces *places, const Reddo2dKey *key)
{
    const unsigned int slot = REDDO2D_SKELETON_INDEX(key->target);
    if ((key->timeline == REDDO2D_TIMELINE_ATTACHMENT) && (key->name[0] != '\0'))
    {
        return exported_named(skeleton, places, slot, key->name);
    }
    if (!REDDO2D_TIMELINE_ATTACHED(key->timeline))
    {
        return 1;
    }
    const unsigned int at = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                       .skin = key->skin, .slot = slot, .name = key->name);
    return (at != REDDO2D_NONE) && (places->attachments[at] != REDDO2D_NONE);
}

// the keys of the animations that stay, with no gap between them. The keys of the animations lie in their order
static void exported_keys_closed(Reddo2dSkeleton *skeleton, const ExportedPlaces *places)
{
    unsigned int next = 0u;
    for (unsigned int each = 0u; each < skeleton->count.animations; each += 1u)
    {
        Reddo2dAnimation *const animation = &skeleton->animations[each];
        const unsigned int first = next;
        for (unsigned int at = 0u; (places->animations[each] != REDDO2D_NONE) && (at < animation->keys); at += 1u)
        {
            const Reddo2dKey *const key = &skeleton->keys[animation->first_key + at];
            if (exported_key(skeleton, places, key))
            {
                skeleton->keys[next] = *key;
                skeleton->keys[next].skin =
                    REDDO2D_TIMELINE_ATTACHED(key->timeline) ? places->skins[key->skin] : key->skin;
                next += 1u;
            }
        }
        animation->first_key = first;
        animation->keys = next - first;
    }
    skeleton->count.keys = next;
}

// the attachments, the skins and the animations that stay, each at its new place
static void exported_records_closed(Reddo2dSkeleton *skeleton, const ExportedPlaces *places)
{
    Reddo2dSkeletonCounts count = skeleton->count;
    count.attachments = 0u;
    count.skins = 0u;
    count.animations = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        if (places->attachments[at] != REDDO2D_NONE)
        {
            Reddo2dAttachment *const own = &skeleton->attachments[places->attachments[at]];
            *own = skeleton->attachments[at];
            own->skin = (own->skin != REDDO2D_NONE) ? places->skins[own->skin] : REDDO2D_NONE;
            own->parent = (own->parent != REDDO2D_NONE) ? places->attachments[own->parent] : REDDO2D_NONE;
            count.attachments += 1u;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        if (places->skins[at] != REDDO2D_NONE)
        {
            skeleton->skins[places->skins[at]] = skeleton->skins[at];
            count.skins += 1u;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        if (places->animations[at] != REDDO2D_NONE)
        {
            skeleton->animations[places->animations[at]] = skeleton->animations[at];
            count.animations += 1u;
        }
    }
    skeleton->count = count;
}

// the names of the records that stay, each with the new place of its record
static void exported_names_closed(Reddo2dSkeleton *skeleton, const ExportedPlaces *places)
{
    unsigned int next = 0u;
    for (unsigned int at = 0u; at < skeleton->count.names; at += 1u)
    {
        const unsigned int place = skeleton->names[at].place;
        const unsigned int kind = REDDO2D_SKELETON_KIND(place);
        unsigned int own = REDDO2D_SKELETON_INDEX(place);
        own = (kind == REDDO2D_SKELETON_SKIN) ? places->skins[own] : own;
        own = (kind == REDDO2D_SKELETON_ANIMATION) ? places->animations[own] : own;
        if (own != REDDO2D_NONE)
        {
            skeleton->names[next] = skeleton->names[at];
            skeleton->names[next].place = REDDO2D_SKELETON_PLACE(kind, own);
            next += 1u;
        }
    }
    skeleton->count.names = next;
}

void reddo2d_exported_filtered(const Reddo2dExportedCfg *args)
{
    Reddo2dSkeleton *const skeleton = args->skeleton;
    ExportedPlaces places;
    exported_placed(skeleton, &places);
    exported_keys_closed(skeleton, &places);
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        char *const name = skeleton->slots[at].attachment;
        const int named = (name[0] == '\0') || exported_named(skeleton, &places, at, name);
        name[0] = named ? name[0] : '\0';
    }
    exported_records_closed(skeleton, &places);
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        Reddo2dConstraint *const own = &skeleton->constraints[at];
        const unsigned int target = REDDO2D_SKELETON_INDEX(own->target);
        own->target = (own->kind == REDDO2D_CONSTRAINT_SLIDER)
                          ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_ANIMATION, places.animations[target])
                          : own->target;
    }
    exported_names_closed(skeleton, &places);
}
