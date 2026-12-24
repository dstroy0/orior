// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_find.c: the nodes that Find and replace of Spine looks at. One walk goes over the tables of the skeleton in
// the order of the tree. The bones, the slots and the attachments come first, then the constraints, the events, the
// skins and the animations. Each node of a type of the call goes into the list, as a node of Rename
// (edit_tree_rename.c)
#include "edit_tree_internal.h"

// 1 where a key has the thing `place` of the table of names as its target
static int find_keyed(const Reddo2dSkeleton *skeleton, unsigned int place)
{
    int keyed = 0;
    for (unsigned int at = 0u; !keyed && (at < skeleton->count.keys); at += 1u)
    {
        keyed = skeleton->keys[at].target == place;
    }
    return keyed;
}

// 1 where the setup pose or a key uses the attachment `at`. A key of an attachment names each skin, and one of `deform`
// or of `sequence` names one skin
static int find_attachment_used(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    const unsigned int slot = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, one->slot);
    int used = tree_names_same(skeleton->slots[one->slot].attachment, one->name);
    for (unsigned int key = 0u; !used && (key < skeleton->count.keys); key += 1u)
    {
        const Reddo2dKey *const has = &skeleton->keys[key];
        const int whole = has->timeline == REDDO2D_TIMELINE_ATTACHMENT;
        const int own = ((has->timeline == REDDO2D_TIMELINE_DEFORM) || (has->timeline == REDDO2D_TIMELINE_SEQUENCE)) &&
                        (has->skin == one->skin);
        used = (has->target == slot) && (whole || own) && tree_names_same(has->name, one->name);
    }
    return used;
}

// 1 where the skin `skin` has the attachment of the node, or names its bone or its constraint
static int find_skinned(const Reddo2dSkeleton *skeleton, unsigned int skin, unsigned int node)
{
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    if (kind >= REDDO2D_NODE_ATTACHMENT)
    {
        return skeleton->attachments[REDDO2D_SKELETON_INDEX(node)].skin == skin;
    }
    const Reddo2dSkin *const one = &skeleton->skins[skin];
    int has = node == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SKIN, skin);
    for (unsigned int at = 0u; !has && (at < one->links); at += 1u)
    {
        has = skeleton->links[one->first_link + at] == node;
    }
    return has;
}

// The node `node` of the type `type` put into the list where the call takes it. `used` tells whether a key uses it. The
// answer is the new count, which goes on past the room
static unsigned int find_put(const Reddo2dEditTreeCfg *args, unsigned int count, unsigned int node, unsigned int type,
                             int used)
{
    const int wanted = ((args->types >> type) & 1u) != 0u;
    const int skinned = (args->skin == REDDO2D_NONE) || find_skinned(args->skeleton_read, args->skin, node);
    if (!wanted || !skinned || (args->unused && used))
    {
        return count;
    }
    if (count < args->room)
    {
        args->nodes_out[count] = node;
    }
    return count + 1u;
}

// 1 where no attachment before `at` has its `slot` and its name in a skin but `default`
static int find_placeholder_first(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    int first = 1;
    for (unsigned int before = 0u; first && (before < at); before += 1u)
    {
        const Reddo2dAttachment *const has = &skeleton->attachments[before];
        first = (has->slot != one->slot) || !tree_names_same(has->name, one->name) || tree_names_plain(skeleton, has);
    }
    return first;
}

// The nodes of the attachment `at` put into the list. Its `path` is a node alone where the call looks at paths. An
// attachment of a skin stands under a placeholder, which is a node of its own
static unsigned int find_attachment_put(const Reddo2dEditTreeCfg *args, unsigned int count, unsigned int at)
{
    // the type of a node for each type of attachment, in the order of REDDO2D_ATTACHMENT_REGION
    static const unsigned int s_types[REDDO2D_ATTACHMENT_PLACEHOLDER + 1u] = {
        [REDDO2D_ATTACHMENT_REGION] = REDDO2D_FIND_REGION,
        [REDDO2D_ATTACHMENT_BOUNDINGBOX] = REDDO2D_FIND_BOUNDINGBOX,
        [REDDO2D_ATTACHMENT_POINT] = REDDO2D_FIND_POINT,
        [REDDO2D_ATTACHMENT_CLIPPING] = REDDO2D_FIND_CLIPPING,
        [REDDO2D_ATTACHMENT_MESH] = REDDO2D_FIND_MESH,
        [REDDO2D_ATTACHMENT_LINKEDMESH] = REDDO2D_FIND_MESH,
        [REDDO2D_ATTACHMENT_PATH] = REDDO2D_FIND_PATH,
        [REDDO2D_ATTACHMENT_PLACEHOLDER] = REDDO2D_FIND_PLACEHOLDERS};
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    if (one->type > REDDO2D_ATTACHMENT_PLACEHOLDER)
    {
        return count;
    }
    const unsigned int type = s_types[one->type];
    // a walk of the keys runs for a call that asks for it
    const int used = args->unused && find_attachment_used(skeleton, at);
    if (args->paths)
    {
        return tree_names_imaged(one) ? find_put(args, count, REDDO2D_SKELETON_PLACE(REDDO2D_NODE_PATH, at), type, used)
                                      : count;
    }
    if (tree_names_plain(skeleton, one))
    {
        return find_put(args, count, REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, at), type, used);
    }
    if (find_placeholder_first(skeleton, at))
    {
        count = find_put(args, count, REDDO2D_SKELETON_PLACE(REDDO2D_NODE_PLACEHOLDER, at), REDDO2D_FIND_PLACEHOLDERS,
                         used);
    }
    return tree_names_pathed(skeleton, at)
               ? find_put(args, count, REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, at), type, used)
               : count;
}

unsigned int reddo2d_edit_tree_listed(const Reddo2dEditTreeCfg *args)
{
    const Reddo2dSkeletonCounts *const counts = &args->skeleton_read->count;
    // the kinds before the attachments, and those after them. A skin and an animation have no key of their own, and
    // they count as things that a key uses
    static const unsigned int s_kinds[6] = {REDDO2D_SKELETON_BONE,  REDDO2D_SKELETON_SLOT, REDDO2D_SKELETON_CONSTRAINT,
                                            REDDO2D_SKELETON_EVENT, REDDO2D_SKELETON_SKIN, REDDO2D_SKELETON_ANIMATION};
    static const unsigned int s_types[6] = {REDDO2D_FIND_BONES,  REDDO2D_FIND_SLOTS, REDDO2D_FIND_CONSTRAINTS,
                                            REDDO2D_FIND_EVENTS, REDDO2D_FIND_SKINS, REDDO2D_FIND_ANIMATIONS};
    const unsigned int rooms[6] = {counts->bones,  counts->slots, counts->constraints,
                                   counts->events, counts->skins, counts->animations};
    unsigned int count = 0u;
    for (unsigned int kind = 0u; kind < 6u; kind += 1u)
    {
        for (unsigned int at = 0u; (kind == 2u) && (at < counts->attachments); at += 1u)
        {
            count = find_attachment_put(args, count, at);
        }
        for (unsigned int at = 0u; !args->paths && (at < rooms[kind]); at += 1u)
        {
            const unsigned int node = REDDO2D_SKELETON_PLACE(s_kinds[kind], at);
            const int used = args->unused && ((kind >= 4u) || find_keyed(args->skeleton_read, node));
            count = find_put(args, count, node, s_types[kind], used);
        }
    }
    return count;
}
