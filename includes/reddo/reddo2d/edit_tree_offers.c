// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_offers.c: the options that some nodes of the tree have a use for, and the name that Rename takes. The panes
// of Delete, Rename and Duplicate show these options alone
#include "edit_tree_internal.h"

// What Duplicate copies: a 1 for each bone under a node, and a 1 for each constraint that is a node
typedef struct
{
    unsigned char bone[REDDO2D_BONES];
    unsigned char constraint[REDDO2D_CONSTRAINTS];
} OffersCopies;

// 1 where the attachment `one` shows an image
static int offers_imaged(const Reddo2dAttachment *one)
{
    return ((one->type == REDDO2D_ATTACHMENT_REGION) && (one->shapes == 0u)) ||
           (one->type == REDDO2D_ATTACHMENT_MESH) || (one->type == REDDO2D_ATTACHMENT_LINKEDMESH);
}

// 1 where the attachment `one` is in the skin `default`
int tree_names_plain(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *one)
{
    return (one->skin != REDDO2D_NONE) && tree_names_same(skeleton->skins[one->skin].name, "default");
}

int tree_names_imaged(const Reddo2dAttachment *one)
{
    return ((one->type == REDDO2D_ATTACHMENT_REGION) && (one->shapes == 0u)) ||
           (one->type == REDDO2D_ATTACHMENT_MESH) || (one->type == REDDO2D_ATTACHMENT_LINKEDMESH);
}

const char *tree_names_own(const Reddo2dSkeleton *skeleton, unsigned int node)
{
    const unsigned int at = REDDO2D_SKELETON_INDEX(node);
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    const unsigned int counts[REDDO2D_NODE_PATH + 1u] = {
        0u,           count->bones,      count->slots,       count->constraints, count->events,
        count->skins, count->animations, count->attachments, count->attachments, count->attachments};
    if ((node == REDDO2D_NONE) || (kind > REDDO2D_NODE_PATH) || (at >= counts[kind]))
    {
        return EMBED_NULL;
    }
    embed_word front = 0u;
    const Reddo2dAttachment *one = EMBED_NULL;
    switch (kind)
    {
    case REDDO2D_SKELETON_BONE:
        front = (skeleton->bones[at].parent != REDDO2D_NONE)
                    ? (tree_names_length(skeleton->bones[skeleton->bones[at].parent].name) + 1u)
                    : 0u;
        return skeleton->bones[at].name + front;
    case REDDO2D_SKELETON_SLOT:
        return skeleton->slots[at].name + tree_names_length(skeleton->bones[skeleton->slots[at].bone].name) + 1u;
    case REDDO2D_SKELETON_CONSTRAINT:
        front =
            (tree_names_front(skeleton, skeleton->constraints[at].name,
                              (1u << REDDO2D_SKELETON_BONE) | (1u << REDDO2D_SKELETON_SLOT), 0, &front) != REDDO2D_NONE)
                ? (front + 1u)
                : 0u;
        return skeleton->constraints[at].name + front;
    case REDDO2D_SKELETON_EVENT:
        return skeleton->events[at].name;
    case REDDO2D_SKELETON_SKIN:
        return skeleton->skins[at].name;
    case REDDO2D_SKELETON_ANIMATION:
        return skeleton->animations[at].name;
    case REDDO2D_NODE_PATH:
        return skeleton->attachments[at].path;
    default:
        one = &skeleton->attachments[at];
        // an image of a skin but `default` has a name of its own in its `path`
        return ((kind == REDDO2D_NODE_ATTACHMENT) && tree_names_pathed(skeleton, at)) ? one->path : one->name;
    }
}

int tree_names_pathed(const Reddo2dSkeleton *skeleton, unsigned int attachment)
{
    const Reddo2dAttachment *const one = &skeleton->attachments[attachment];
    const int imaged = (one->type == REDDO2D_ATTACHMENT_REGION) || (one->type == REDDO2D_ATTACHMENT_MESH) ||
                       (one->type == REDDO2D_ATTACHMENT_LINKEDMESH);
    return imaged && (one->skin != REDDO2D_NONE) && !tree_names_plain(skeleton, one);
}

unsigned int tree_names_slot_same(const Reddo2dSkeleton *skeleton, unsigned int bone)
{
    const char *const name = tree_names_own(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, bone));
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < skeleton->count.slots); at += 1u)
    {
        const int same =
            (skeleton->slots[at].bone == bone) &&
            tree_names_same(tree_names_own(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, at)), name);
        found = same ? at : found;
    }
    return found;
}

unsigned int tree_names_attachment_same(const Reddo2dSkeleton *skeleton, unsigned int slot)
{
    const char *const name = tree_names_own(skeleton, REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, slot));
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        found = ((one->slot == slot) && tree_names_same(one->name, name)) ? at : found;
    }
    return found;
}

// 1 where Rename of the attachments named as `at` in its `slot` changes an image of the skin `default`
static int offers_kept(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    int kept = 0;
    for (unsigned int other = 0u; !kept && (other < skeleton->count.attachments); other += 1u)
    {
        const Reddo2dAttachment *const has = &skeleton->attachments[other];
        kept = (has->slot == one->slot) && offers_imaged(has) && tree_names_plain(skeleton, has) &&
               tree_names_same(has->name, one->name);
    }
    return kept;
}

// the options of Rename of the `slot` `slot`: that of the attachment with its name, and that of the image of it
static unsigned int offers_slot_renamed(const Reddo2dEditTreeCfg *args, unsigned int slot)
{
    const unsigned int at = tree_names_attachment_same(args->skeleton_read, slot);
    const int follows = (args->options & REDDO2D_RENAME_ATTACHMENT) != 0u;
    return (at == REDDO2D_NONE) ? 0u
                                : (REDDO2D_RENAME_ATTACHMENT |
                                   ((follows && offers_kept(args->skeleton_read, at)) ? REDDO2D_RENAME_KEEP_PATH : 0u));
}

// the options of Rename of the node `node`
static unsigned int offers_renamed(const Reddo2dEditTreeCfg *args, unsigned int node)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int at = REDDO2D_SKELETON_INDEX(node);
    switch (REDDO2D_SKELETON_KIND(node))
    {
    case REDDO2D_SKELETON_BONE: {
        const unsigned int slot = tree_names_slot_same(skeleton, at);
        const int follows = (args->options & REDDO2D_RENAME_SLOT) != 0u;
        return (slot == REDDO2D_NONE) ? 0u : (REDDO2D_RENAME_SLOT | (follows ? offers_slot_renamed(args, slot) : 0u));
    }
    case REDDO2D_SKELETON_SLOT:
        return offers_slot_renamed(args, at);
    case REDDO2D_NODE_ATTACHMENT:
        return (!tree_names_pathed(skeleton, at) && offers_kept(skeleton, at)) ? REDDO2D_RENAME_KEEP_PATH : 0u;
    case REDDO2D_NODE_PLACEHOLDER:
        return offers_kept(skeleton, at) ? REDDO2D_RENAME_KEEP_PATH : 0u;
    default:
        return 0u;
    }
}

// the option of Delete of the skin `skin`, where it fills a placeholder that no other skin fills
static unsigned int offers_deleted(const Reddo2dSkeleton *skeleton, unsigned int skin)
{
    int alone = 0;
    for (unsigned int at = 0u; !alone && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        int others = one->skin != skin;
        for (unsigned int other = 0u; !others && (other < skeleton->count.attachments); other += 1u)
        {
            const Reddo2dAttachment *const has = &skeleton->attachments[other];
            others = (has->skin != skin) && (has->skin != REDDO2D_NONE) && (has->slot == one->slot) &&
                     tree_names_same(has->name, one->name);
        }
        alone = !others;
    }
    return alone ? REDDO2D_DELETE_PLACEHOLDERS : 0u;
}

// The option of Delete of the placeholder of the attachment `attachment`, where the skin `skin` has an attachment for
// it and is not `default`
static unsigned int offers_current(const Reddo2dSkeleton *skeleton, unsigned int attachment, unsigned int skin)
{
    const int skinned = (skin < skeleton->count.skins) && !tree_names_same(skeleton->skins[skin].name, "default");
    const Reddo2dAttachment *const one = &skeleton->attachments[attachment];
    const int current =
        skinned && (EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                               .name = one->name, .skin = skin, .slot = one->slot) != REDDO2D_NONE);
    return current ? REDDO2D_DELETE_KEEP : 0u;
}

// 1 where each bone of the constraint `constraint` has a copy
static int offers_joined(const Reddo2dSkeleton *skeleton, const OffersCopies *copies, unsigned int constraint)
{
    const Reddo2dConstraint *const one = &skeleton->constraints[constraint];
    // a slider with no bone joins no copy
    int joined = one->links != 0u;
    for (unsigned int link = 0u; link < one->links; link += 1u)
    {
        joined = joined && copies->bone[REDDO2D_SKELETON_INDEX(skeleton->links[one->first_link + link])];
    }
    return joined;
}

// 1 where the key `key` of an attachment belongs to the attachment node `node`
static int offers_keyed(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, unsigned int node)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    if ((kind < REDDO2D_NODE_ATTACHMENT) || !REDDO2D_TIMELINE_ATTACHED(key->timeline))
    {
        return 0;
    }
    const Reddo2dAttachment *const one = &skeleton->attachments[REDDO2D_SKELETON_INDEX(node)];
    return (REDDO2D_SKELETON_INDEX(key->target) == one->slot) && tree_names_same(key->name, one->name) &&
           ((kind == REDDO2D_NODE_PLACEHOLDER) || (key->skin == one->skin));
}

// the options of Duplicate of the nodes of the arguments
static unsigned int offers_duplicated(const Reddo2dEditTreeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    OffersCopies copies = {.bone = {0u}, .constraint = {0u}};
    unsigned int offers = 0u;
    for (unsigned int node = 0u; node < args->nodes; node += 1u)
    {
        const unsigned int kind = REDDO2D_SKELETON_KIND(args->nodes_read[node]);
        const unsigned int at = REDDO2D_SKELETON_INDEX(args->nodes_read[node]);
        if (kind == REDDO2D_SKELETON_BONE)
        {
            copies.bone[at] = 1u;
        }
        else if (kind == REDDO2D_SKELETON_CONSTRAINT)
        {
            copies.constraint[at] = 1u;
        }
    }
    // a bone comes after its parent, and thus the parent has its mark
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        copies.bone[at] |= (parent != REDDO2D_NONE) ? copies.bone[parent] : 0u;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const int joined = offers_joined(skeleton, &copies, at);
        offers |= (copies.constraint[at] && !joined) ? REDDO2D_DUPLICATE_BONES : 0u;
        offers |= (!copies.constraint[at] && joined) ? REDDO2D_DUPLICATE_CONSTRAINTS : 0u;
        copies.constraint[at] |= (joined && ((args->options & REDDO2D_DUPLICATE_CONSTRAINTS) != 0u)) ? 1u : 0u;
    }
    for (unsigned int at = 0u; ((offers & REDDO2D_DUPLICATE_KEYS) == 0u) && (at < skeleton->count.keys); at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        int keyed = (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_CONSTRAINT) &&
                    (copies.constraint[REDDO2D_SKELETON_INDEX(key->target)] != 0u);
        for (unsigned int node = 0u; !keyed && (node < args->nodes); node += 1u)
        {
            keyed = offers_keyed(skeleton, key, args->nodes_read[node]);
        }
        offers |= keyed ? REDDO2D_DUPLICATE_KEYS : 0u;
    }
    return offers;
}

const char *reddo2d_edit_tree_named(const Reddo2dEditTreeCfg *args)
{
    return (args->nodes != 0u) ? tree_names_own(args->skeleton_read, args->nodes_read[0]) : EMBED_NULL;
}

unsigned int reddo2d_edit_tree_offered(const Reddo2dEditTreeCfg *args)
{
    unsigned int offers = 0u;
    for (unsigned int node = 0u; node < args->nodes; node += 1u)
    {
        const unsigned int place = args->nodes_read[node];
        // a node that is not in its table has no name and no option
        if (tree_names_own(args->skeleton_read, place) == EMBED_NULL)
        {
            return 0u;
        }
        offers |= offers_renamed(args, place);
        offers |= (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_SKIN)
                      ? offers_deleted(args->skeleton_read, REDDO2D_SKELETON_INDEX(place))
                      : 0u;
        offers |= (REDDO2D_SKELETON_KIND(place) == REDDO2D_NODE_PLACEHOLDER)
                      ? offers_current(args->skeleton_read, REDDO2D_SKELETON_INDEX(place), args->skin)
                      : 0u;
    }
    return offers | offers_duplicated(args);
}
