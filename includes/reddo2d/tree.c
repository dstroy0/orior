// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tree.c: the rows of the tree of a skeleton. A counting sort puts the child bones and the slots of each bone in the
// order of the file, once. A walk with a stack then puts each bone, its slots and their attachments. The attachments
// of a `slot` in a skin are one run of the sorted attachments, which a binary search finds
#include "tree.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the titles of the groups, as Spine names them, and the words of the kinds
static const char *const s_groups[REDDO2D_TREE_GROUPS] = {"Skins", "Constraints", "Events", "Animations"};
static const char *const s_kinds[REDDO2D_TREE_KINDS] = {"bone", "slot",       "attachment", "group",
                                                        "skin", "constraint", "event",      "animation"};

// The rows as the walk puts them: the skeleton, the rows and their room and count, and the deepest depth. Then the
// child bones and the slots of each bone, each list from its first place, as the counting sort lays them
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    Reddo2dTreeRow *rows;
    unsigned int room;
    unsigned int count;
    unsigned int deepest;
    unsigned int child_first[REDDO2D_BONES + 1u];
    unsigned int child[REDDO2D_BONES];
    unsigned int slot_first[REDDO2D_BONES + 1u];
    unsigned int slot[REDDO2D_SLOTS];
} TreeWalk;

unsigned int reddo2d_tree_counted(const Reddo2dTreeCfg *args)
{
    const Reddo2dSkeletonCounts *const count = &args->skeleton_read->count;
    return REDDO2D_TREE_GROUPS + count->bones + count->slots + count->attachments + count->skins + count->constraints +
           count->events + count->animations;
}

// a row put where the room holds it, at its depth or the deepest
static void tree_put(TreeWalk *walk, unsigned int kind, unsigned int place, unsigned int depth, unsigned int line)
{
    if (walk->count < walk->room)
    {
        walk->rows[walk->count] = (Reddo2dTreeRow){kind, place, (depth < walk->deepest) ? depth : walk->deepest, line};
        walk->count += 1u;
    }
}

// The first place in the attachments at or past the skin `skin` and the `slot` `slot`, by a binary search over the
// order of skin and `slot`
static unsigned int tree_attachments_from(const Reddo2dSkeleton *skeleton, unsigned int skin, unsigned int slot)
{
    unsigned int low = 0u;
    unsigned int high = skeleton->count.attachments;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const Reddo2dAttachment *const one = &skeleton->attachments[middle];
        const int before = (one->skin < skin) || ((one->skin == skin) && (one->slot < slot));
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// the bone `bone` at `depth`, then each of its slots one deeper, and the attachments of each `slot` under it
static void tree_bone_put(TreeWalk *walk, unsigned int bone, unsigned int depth)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    tree_put(walk, REDDO2D_TREE_BONE, bone, depth, skeleton->bones[bone].line);
    for (unsigned int at = walk->slot_first[bone]; at < walk->slot_first[bone + 1u]; at += 1u)
    {
        const unsigned int slot = walk->slot[at]; // NOSONAR
        tree_put(walk, REDDO2D_TREE_SLOT, slot, depth + 1u, skeleton->slots[slot].line);
        for (unsigned int skin = 0u; skin < skeleton->count.skins; skin += 1u)
        {
            for (unsigned int one = tree_attachments_from(skeleton, skin, slot);
                 (one < skeleton->count.attachments) && (skeleton->attachments[one].skin == skin) &&
                 (skeleton->attachments[one].slot == slot);
                 one += 1u)
            {
                tree_put(walk, REDDO2D_TREE_ATTACHMENT, one, depth + 2u, skeleton->attachments[one].line);
            }
        }
    }
}

// The child bones and the slots of each bone laid by a counting sort. Each list keeps the order of the file. A root
// bone has no parent and is in no list
static void tree_lists_laid(TreeWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    const unsigned int bones = skeleton->count.bones;
    for (unsigned int at = 0u; at <= bones; at += 1u)
    {
        walk->child_first[at] = 0u;
        walk->slot_first[at] = 0u;
    }
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        if (parent < bones)
        {
            walk->child_first[parent + 1u] += 1u;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        walk->slot_first[skeleton->slots[at].bone + 1u] += 1u;
    }
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        walk->child_first[at + 1u] += walk->child_first[at];
        walk->slot_first[at + 1u] += walk->slot_first[at];
    }
    // each list fills from its first place, and the fill moves each first place to the end of its list
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        if (parent < bones)
        {
            walk->child[walk->child_first[parent]] = at;
            walk->child_first[parent] += 1u;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const unsigned int bone = skeleton->slots[at].bone;
        walk->slot[walk->slot_first[bone]] = at;
        walk->slot_first[bone] += 1u;
    }
    // the first place of each list is the end of the list before it
    for (unsigned int at = bones; at > 0u; at -= 1u)
    {
        walk->child_first[at] = walk->child_first[at - 1u];
        walk->slot_first[at] = walk->slot_first[at - 1u];
    }
    walk->child_first[0] = 0u;
    walk->slot_first[0] = 0u;
}

// Each root bone and the bones under it, depth first, by a stack of each bone and the next of its children
static void tree_bones_put(TreeWalk *walk)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    unsigned int stack[REDDO2D_BONES];
    unsigned int next[REDDO2D_BONES];
    for (unsigned int root = 0u; root < skeleton->count.bones; root += 1u)
    {
        if (skeleton->bones[root].parent < skeleton->count.bones)
        {
            continue;
        }
        tree_bone_put(walk, root, 0u);
        stack[0] = root;
        next[0] = walk->child_first[root];
        unsigned int top = 1u;
        while (top > 0u)
        {
            const unsigned int bone = stack[top - 1u];
            if (next[top - 1u] >= walk->child_first[bone + 1u])
            {
                top -= 1u;
                continue;
            }
            const unsigned int child = walk->child[next[top - 1u]];
            next[top - 1u] += 1u;
            tree_bone_put(walk, child, top);
            // A parent comes before its child. Thus the depth of a chain stays under the count of the bones
            stack[top] = child;
            next[top] = walk->child_first[child];
            top += 1u;
        }
    }
}

// the line of the record `place` of the kind `kind`, a skin, a constraint, an event or an animation
static unsigned int tree_record_line(const Reddo2dSkeleton *skeleton, unsigned int kind, unsigned int place)
{
    switch (kind)
    {
    case REDDO2D_TREE_SKIN:
        return skeleton->skins[place].line;
    case REDDO2D_TREE_CONSTRAINT:
        return skeleton->constraints[place].line;
    case REDDO2D_TREE_EVENT:
        return skeleton->events[place].line;
    default:
        return skeleton->animations[place].line;
    }
}

// the group `group` with its `count` records of the kind `kind` under it
static void tree_group_put(TreeWalk *walk, unsigned int group, unsigned int kind, unsigned int count)
{
    tree_put(walk, REDDO2D_TREE_GROUP, group, 0u, (count > 0u) ? tree_record_line(walk->skeleton, kind, 0u) : 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        tree_put(walk, kind, at, 1u, tree_record_line(walk->skeleton, kind, at));
    }
}

unsigned int reddo2d_tree_rows(const Reddo2dTreeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    TreeWalk walk;
    walk.skeleton = skeleton;
    walk.rows = args->rows_out;
    walk.room = args->room;
    walk.count = 0u;
    walk.deepest = args->deepest;
    tree_lists_laid(&walk);
    tree_bones_put(&walk);
    tree_group_put(&walk, REDDO2D_TREE_SKINS, REDDO2D_TREE_SKIN, skeleton->count.skins);
    tree_group_put(&walk, REDDO2D_TREE_CONSTRAINTS, REDDO2D_TREE_CONSTRAINT, skeleton->count.constraints);
    tree_group_put(&walk, REDDO2D_TREE_EVENTS, REDDO2D_TREE_EVENT, skeleton->count.events);
    tree_group_put(&walk, REDDO2D_TREE_ANIMATIONS, REDDO2D_TREE_ANIMATION, skeleton->count.animations);
    return walk.count;
}

// the last link of the chain `chain`, the whole chain where it has no dot
static const char *tree_link_last(const char *chain)
{
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = chain, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    return (dot != NULL) ? (dot + 1) : chain;
}

const char *reddo2d_tree_name(const Reddo2dTreeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dTreeRow *const row = args->row;
    switch (row->kind)
    {
    case REDDO2D_TREE_BONE:
        return tree_link_last(skeleton->bones[row->place].name);
    case REDDO2D_TREE_SLOT:
        return tree_link_last(skeleton->slots[row->place].name);
    case REDDO2D_TREE_ATTACHMENT:
        return skeleton->attachments[row->place].name;
    case REDDO2D_TREE_GROUP:
        return s_groups[(row->place < REDDO2D_TREE_GROUPS) ? row->place : 0u];
    case REDDO2D_TREE_SKIN:
        return skeleton->skins[row->place].name;
    case REDDO2D_TREE_CONSTRAINT:
        return skeleton->constraints[row->place].name;
    case REDDO2D_TREE_EVENT:
        return skeleton->events[row->place].name;
    default:
        return skeleton->animations[row->place].name;
    }
}

const char *reddo2d_tree_kind(const Reddo2dTreeCfg *args)
{
    return s_kinds[(args->row->kind < REDDO2D_TREE_KINDS) ? args->row->kind : REDDO2D_TREE_GROUP];
}
