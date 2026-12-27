// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_delete.c: Delete of the tree of Spine. First, the nodes to delete spread to what stands under them and to
// what cannot stand without them. Then each line of the text that changes takes a record, and the records go by their
// lines. One walk of the text writes each change, as one run from the first line that changes to the last.
//
// A line of a block that goes has no record of its own, as the block has one
#include "dopesheet.h"
#include "draw_order.h"
#include "edit_mesh_internal.h"
#include "edit_tree_internal.h"
#include "edit_weights_internal.h"
#include "skeleton_internal.h"

#include "memoria_operor/memoria_operor.h"

// The states of an attachment that goes. The name of one of a skin can stay as a placeholder, but not where its `slot`
// or its placeholder goes. A node marks its attachment before the skin says which of the two it is
#define TREE_LOST 1u
#define TREE_LEAVES 2u
#define TREE_MARKED 3u

// the kinds of a change of a line
#define TREE_LINE 0u
#define TREE_ATTACHMENT 1u
#define TREE_SKIN 2u
#define TREE_ANIMATION 3u
#define TREE_KEY 4u
#define TREE_SKIN_WORDS 5u
#define TREE_CONSTRAINT_WORDS 6u
#define TREE_PAIR 7u
#define TREE_WEIGHTS 8u
#define TREE_DEFORM 9u
#define TREE_ORDER 10u
#define TREE_SKIN_FRONT 11u
#define TREE_FOLDER 12u

// Each thing of the skeleton with 1 where it goes. `slot_lost` has 1 for each `slot` that loses an attachment
typedef struct
{
    unsigned char bone[REDDO2D_BONES];
    unsigned char slot[REDDO2D_SLOTS];
    unsigned char slot_lost[REDDO2D_SLOTS];
    unsigned char skin[REDDO2D_SKINS];
    unsigned char constraint[REDDO2D_CONSTRAINTS];
    unsigned char attachment[REDDO2D_ATTACHMENTS];
    unsigned char event[REDDO2D_EVENTS];
    unsigned char animation[REDDO2D_ANIMATIONS];
} TreeGone;

// A change of the line `line`: its kind, and the place of its record. That is the place of an attachment, a skin, an
// animation, a constraint, a key or an entry of the weights
typedef struct
{
    unsigned int line;
    unsigned int kind;
    unsigned int place;
    unsigned int weights;
    const char *pair;
} TreeChange;

// an attachment that loses a bone of its weights: its vertices before the delete, and its mesh or its vertices after
typedef struct
{
    unsigned int attachment;
    Reddo2dEditVertices from;
    Reddo2dEditMesh to;
} TreeWeights;

// The delete. First come its arguments, and the arguments of the writes that it uses. Then come what goes, the changes
// with their count, and the weights with their count. Then come the byte of the text that `out` has, whether a change
// began, and whether each write went. Then come the piece of the run on
// show and the span of the text that the walk is in. Last are the arguments with the text of that span
typedef struct
{
    const Reddo2dEditTreeCfg *args;
    Reddo2dEditCfg edit;
    TreeGone gone;
    TreeChange *changes;
    unsigned int count;
    TreeWeights *weights;
    unsigned int weighted;
    unsigned int put;
    int begun;
    int fits;
    Reddo2dSkeletonPiece piece;
    TreeSpan span;
    Reddo2dEditTreeCfg own;
} TreeDelete;

static int tree_name_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = REDDO2D_CHAIN_BYTES) !=
           EMBED_FALSE;
}

// 1 where the name `name` in the `slot` `slot` names an attachment that goes and none that stays. A name that a
// placeholder keeps stays
static int tree_name_lost(const TreeDelete *tree, unsigned int slot, const char *name)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    const int keeps = (tree->args->options & REDDO2D_DELETE_PLACEHOLDERS) == 0u;
    int lost = 0;
    int stays = tree->gone.slot_lost[slot] == 0u;
    for (unsigned int at = 0u; !stays && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        if ((one->slot == slot) && tree_name_same(one->name, name))
        {
            const unsigned int state = tree->gone.attachment[at];
            stays = (state == 0u) || (keeps && (state == TREE_LEAVES));
            lost = 1;
        }
    }
    return lost && !stays;
}

// The nodes of the arguments marked. 1, or 0 where a node is not in its table or names the skin `default`
static int tree_nodes_marked(TreeDelete *tree)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    TreeGone *const gone = &tree->gone;
    int fits = tree->args->nodes != 0u;
    for (unsigned int node = 0u; fits && (node < tree->args->nodes); node += 1u)
    {
        const unsigned int at = REDDO2D_SKELETON_INDEX(tree->args->nodes_read[node]);
        const unsigned int kind = REDDO2D_SKELETON_KIND(tree->args->nodes_read[node]);
        const unsigned int counts[REDDO2D_NODE_PLACEHOLDER + 1u] = {
            0u,           count->bones,      count->slots,       count->constraints, count->events,
            count->skins, count->animations, count->attachments, count->attachments};
        fits = (kind <= REDDO2D_NODE_PLACEHOLDER) && (at < counts[kind]) &&
               ((kind != REDDO2D_SKELETON_SKIN) || !tree_name_same(skeleton->skins[at].name, "default"));
        if (!fits)
        {
            return 0;
        }
        unsigned char *const marks[REDDO2D_NODE_PLACEHOLDER + 1u] = {
            EMBED_NULL, gone->bone,      gone->slot,       gone->constraint, gone->event,
            gone->skin, gone->animation, gone->attachment, gone->attachment};
        marks[kind][at] = (kind == REDDO2D_NODE_ATTACHMENT) ? TREE_MARKED : TREE_LOST;
        for (unsigned int other = 0u; (kind == REDDO2D_NODE_PLACEHOLDER) && (other < count->attachments); other += 1u)
        {
            const Reddo2dAttachment *const one = &skeleton->attachments[other];
            const int same = (one->slot == skeleton->attachments[at].slot) &&
                             tree_name_same(one->name, skeleton->attachments[at].name);
            const int keeps = ((tree->args->options & REDDO2D_DELETE_KEEP) != 0u) && (one->skin != REDDO2D_NONE) &&
                              (one->skin == tree->args->skin);
            // the constants of the states fit a byte
            gone->attachment[other] = same ? (unsigned char)(keeps ? 0u : TREE_LOST) : gone->attachment[other];
        }
    }
    return fits;
}

// 1 where the constraint `constraint` cannot stand: its target goes, or each of its bones goes
static int tree_constraint_lost(const TreeDelete *tree, const Reddo2dConstraint *constraint)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    int bones = 0;
    for (unsigned int at = 0u; at < constraint->links; at += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + at]);
        bones = bones || (tree->gone.bone[bone] == 0u);
    }
    // a physics constraint has no target, and the target of a slider is its animation
    const unsigned int target = constraint->target;
    const unsigned int index = (target != REDDO2D_NONE) ? REDDO2D_SKELETON_INDEX(target) : 0u;
    if (constraint->kind == REDDO2D_CONSTRAINT_SLIDER)
    {
        return (tree->gone.animation[index] != 0u) || ((constraint->links != 0u) && !bones);
    }
    const int slotted = REDDO2D_SKELETON_KIND(target) == REDDO2D_SKELETON_SLOT;
    const int lost = (target != REDDO2D_NONE) && ((slotted ? tree->gone.slot[index] : tree->gone.bone[index]) != 0u);
    return lost || !bones;
}

// The state of the attachment `one`, which goes by itself, with its skin or with its source mesh
static unsigned char tree_attachment_state(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *one)
{
    const int skinned = (one->skin != REDDO2D_NONE) && !tree_name_same(skeleton->skins[one->skin].name, "default");
    return skinned ? TREE_LEAVES : TREE_LOST;
}

// The marks spread to what stands under the marked things and to what cannot stand without them
static void tree_spread(TreeDelete *tree)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    TreeGone *const gone = &tree->gone;
    Reddo2dEditTreeGone other = {0u, 0u, 0u};
    // a bone comes after its parent
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        gone->bone[at] |= (parent != REDDO2D_NONE) ? gone->bone[parent] : 0u;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        gone->slot[at] |= gone->bone[skeleton->slots[at].bone];
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const int lost = (gone->constraint[at] == 0u) && tree_constraint_lost(tree, &skeleton->constraints[at]);
        gone->constraint[at] = lost ? 1u : gone->constraint[at];
        other.constraints += lost ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        const int with_skin = (one->skin != REDDO2D_NONE) && (gone->skin[one->skin] != 0u);
        const int goes = (gone->attachment[at] == TREE_MARKED) || (with_skin && (gone->attachment[at] == 0u));
        gone->attachment[at] = goes ? tree_attachment_state(skeleton, one) : gone->attachment[at];
        gone->attachment[at] = (gone->slot[one->slot] != 0u) ? TREE_LOST : gone->attachment[at];
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        const int lost = (one->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (gone->attachment[at] == 0u) &&
                         (gone->attachment[one->parent] != 0u);
        gone->attachment[at] = lost ? tree_attachment_state(skeleton, one) : gone->attachment[at];
        other.linked_meshes += lost ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        gone->slot_lost[skeleton->attachments[at].slot] |= (gone->attachment[at] != 0u) ? 1u : 0u;
    }
    if (tree->args->gone_out != EMBED_NULL)
    {
        *tree->args->gone_out = other;
    }
}

// 1 where the attachment `at` goes and leaves its name as a placeholder: no attachment has the name after the delete.
// Of several that go with one name, the first leaves it
static int tree_attachment_leaves(const TreeDelete *tree, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    int leaves =
        (tree->gone.attachment[at] == TREE_LEAVES) && ((tree->args->options & REDDO2D_DELETE_PLACEHOLDERS) == 0u);
    for (unsigned int other = 0u; leaves && (other < skeleton->count.attachments); other += 1u)
    {
        const Reddo2dAttachment *const has = &skeleton->attachments[other];
        const int same = (other != at) && (has->slot == one->slot) && tree_name_same(has->name, one->name);
        const unsigned int state = tree->gone.attachment[other];
        leaves = !same || ((state != 0u) && ((state != TREE_LEAVES) || (other > at)));
    }
    return leaves;
}

// 1 where the key `key` goes with its thing, or with the attachment that it names
static int tree_key_lost(const TreeDelete *tree, const Reddo2dKey *key)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    const TreeGone *const gone = &tree->gone;
    const unsigned int at = REDDO2D_SKELETON_INDEX(key->target);
    const unsigned int kind = REDDO2D_SKELETON_KIND(key->target);
    if (kind == REDDO2D_SKELETON_EVERY)
    {
        // a key of each global constraint stays, as in Spine
        return 0;
    }
    if (kind != REDDO2D_SKELETON_SLOT)
    {
        const unsigned char *const marks = (kind == REDDO2D_SKELETON_BONE)
                                               ? gone->bone
                                               : ((kind == REDDO2D_SKELETON_EVENT) ? gone->event : gone->constraint);
        return marks[at] != 0u;
    }
    if (gone->slot[at] != 0u)
    {
        return 1;
    }
    if (REDDO2D_TIMELINE_ATTACHED(key->timeline))
    {
        const unsigned int found =
            EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = key->name,
                       .skin = key->skin, .slot = at);
        return (found != REDDO2D_NONE) && (gone->attachment[found] != 0u);
    }
    return (key->timeline == REDDO2D_TIMELINE_ATTACHMENT) && tree_name_lost(tree, at, key->name);
}

// the change `change` after the others, or its count alone where the changes have no cell yet
static void tree_change_put(TreeDelete *tree, TreeChange change)
{
    if (tree->changes != EMBED_NULL)
    {
        tree->changes[tree->count] = change;
    }
    tree->count += 1u;
}

// The place of the attachment `attachment` among the weights that change, REDDO2D_NONE where its weights stay
static unsigned int tree_weights_found(const TreeDelete *tree, unsigned int attachment)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; (found == REDDO2D_NONE) && (at < tree->weighted); at += 1u)
    {
        found = (tree->weights[at].attachment == attachment) ? at : REDDO2D_NONE;
    }
    return found;
}

// The changes of the lines of the bones, the `slot` records, the constraints, the events and the skins
static void tree_things_changed(TreeDelete *tree)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    const TreeGone *const gone = &tree->gone;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        if (gone->bone[at] != 0u)
        {
            tree_change_put(tree, (TreeChange){.line = skeleton->bones[at].line, .kind = TREE_LINE});
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const Reddo2dSlot *const slot = &skeleton->slots[at];
        if (gone->slot[at] != 0u)
        {
            tree_change_put(tree, (TreeChange){.line = slot->line, .kind = TREE_LINE});
        }
        else if ((slot->attachment[0] != '\0') && tree_name_lost(tree, at, slot->attachment))
        {
            tree_change_put(tree, (TreeChange){.line = slot->line, .kind = TREE_PAIR, .pair = "attachment"});
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        unsigned int lost = 0u;
        for (unsigned int link = 0u; link < constraint->links; link += 1u)
        {
            lost |= gone->bone[REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link])];
        }
        if ((gone->constraint[at] != 0u) || (lost != 0u))
        {
            const unsigned int kind = (gone->constraint[at] != 0u) ? TREE_LINE : TREE_CONSTRAINT_WORDS;
            tree_change_put(tree, (TreeChange){.line = constraint->line, .kind = kind, .place = at});
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.events; at += 1u)
    {
        if (gone->event[at] != 0u)
        {
            tree_change_put(tree, (TreeChange){.line = skeleton->events[at].line, .kind = TREE_LINE});
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.skins; at += 1u)
    {
        const Reddo2dSkin *const skin = &skeleton->skins[at];
        unsigned int lost = 0u;
        for (unsigned int link = 0u; link < skin->links; link += 1u)
        {
            const unsigned int place = skeleton->links[skin->first_link + link];
            const unsigned char *const marks =
                (REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_BONE) ? gone->bone : gone->constraint;
            lost |= marks[REDDO2D_SKELETON_INDEX(place)];
        }
        int leaves = 0;
        for (unsigned int one = 0u; !leaves && (one < skeleton->count.attachments); one += 1u)
        {
            leaves = (skeleton->attachments[one].skin == at) && tree_attachment_leaves(tree, one);
        }
        if ((gone->skin[at] != 0u) || (lost != 0u) || leaves)
        {
            const unsigned int kind =
                (gone->skin[at] != 0u) ? TREE_SKIN : ((lost != 0u) ? TREE_SKIN_WORDS : TREE_SKIN_FRONT);
            tree_change_put(tree, (TreeChange){.line = skin->line, .kind = kind, .place = at});
        }
    }
}

// the changes of the lines of the attachments that are in no skin that goes
static void tree_attachments_changed(TreeDelete *tree)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        if ((one->skin != REDDO2D_NONE) && (tree->gone.skin[one->skin] != 0u))
        {
            continue;
        }
        const unsigned int weights = tree_weights_found(tree, at);
        if (tree->gone.attachment[at] != 0u)
        {
            const unsigned int kind = (one->skin == REDDO2D_NONE) ? TREE_LINE : TREE_ATTACHMENT;
            tree_change_put(tree, (TreeChange){.line = one->line, .kind = kind, .place = at});
        }
        else if (weights != REDDO2D_NONE)
        {
            tree_change_put(tree,
                            (TreeChange){.line = one->line, .kind = TREE_WEIGHTS, .place = at, .weights = weights});
        }
        else if ((one->type == REDDO2D_ATTACHMENT_CLIPPING) && (one->end_slot != REDDO2D_NONE) &&
                 (tree->gone.slot[one->end_slot] != 0u))
        {
            tree_change_put(tree, (TreeChange){.line = one->line, .kind = TREE_PAIR, .pair = "end"});
        }
    }
}

// The change of the keys of the draw order from `from` to `end`, which are one key of Spine. The first line of them
// takes the new statements, and the others go
static void tree_order_changed(TreeDelete *tree, unsigned int from, unsigned int end)
{
    const Reddo2dKey *const keys = tree->args->skeleton_read->keys;
    unsigned int first = from;
    for (unsigned int at = from; at < end; at += 1u)
    {
        first = (keys[at].line < keys[first].line) ? at : first;
    }
    for (unsigned int at = from; at < end; at += 1u)
    {
        const unsigned int kind = (at == first) ? TREE_ORDER : TREE_LINE;
        tree_change_put(tree, (TreeChange){.line = keys[at].line, .kind = kind, .place = from, .weights = end});
    }
}

// The slots of the key `key` of a folder that go: 0 for none of them, 1 for some, and 2 for each one
static unsigned int tree_folder_lost(const TreeDelete *tree, const Reddo2dKey *key)
{
    // the slots are bytes of the name of the key, each below REDDO2D_SLOTS
    const unsigned char *const slots = (const unsigned char *)key->name;
    const unsigned int count = (unsigned int)key->value[REDDO2D_FOLDER_COUNT];
    unsigned int lost = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        lost += tree->gone.slot[slots[at]];
    }
    return (lost == 0u) ? 0u : ((lost < count) ? 1u : 2u);
}

// The changes of the lines of the animations and of their keys
static void tree_animations_changed(TreeDelete *tree)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    unsigned int slots = 0u;
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        slots |= tree->gone.slot[at];
    }
    unsigned int shown = 0u;
    for (unsigned int each = 0u; each < skeleton->count.animations; each += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[each];
        if (tree->gone.animation[each] != 0u)
        {
            tree_change_put(tree, (TreeChange){.line = animation->line, .kind = TREE_ANIMATION, .place = each});
            continue;
        }
        double last = 0.0;
        const unsigned int end = animation->first_key + animation->keys;
        for (unsigned int at = animation->first_key; at < end;)
        {
            const Reddo2dKey *const key = &skeleton->keys[at];
            unsigned int next = at + 1u;
            if ((key->timeline == REDDO2D_TIMELINE_DRAWORDER) && (slots != 0u))
            {
                while ((next < end) && (skeleton->keys[next].timeline == REDDO2D_TIMELINE_DRAWORDER) &&
                       (skeleton->keys[next].time == key->time))
                {
                    next += 1u;
                }
                tree_order_changed(tree, at, next);
                last = arith_max(last, key->time);
                at = next;
                continue;
            }
            const int foldered = key->timeline == REDDO2D_TIMELINE_FOLDER;
            const unsigned int parted = foldered ? tree_folder_lost(tree, key) : 0u;
            const int gone = foldered ? (parted == 2u) : tree_key_lost(tree, key);
            const int lost = gone || ((tree->args->keys_read != EMBED_NULL) && (tree->args->keys_read[at] != 0u));
            if (!lost && (parted != 0u))
            {
                tree_change_put(tree, (TreeChange){.line = key->line, .kind = TREE_FOLDER, .place = at});
            }
            unsigned int weights = REDDO2D_NONE;
            for (unsigned int one = 0u; !lost && (key->timeline == REDDO2D_TIMELINE_DEFORM) && (one < tree->weighted);
                 one += 1u)
            {
                const unsigned int place = tree->weights[one].attachment;
                const unsigned int found =
                    EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                               .name = key->name, .skin = key->skin, .slot = REDDO2D_SKELETON_INDEX(key->target));
                const int linked = (found != REDDO2D_NONE) &&
                                   (skeleton->attachments[found].type == REDDO2D_ATTACHMENT_LINKEDMESH) &&
                                   (skeleton->attachments[found].parent == place);
                weights = ((found == place) || linked) ? one : weights;
            }
            if (lost || (weights != REDDO2D_NONE))
            {
                const unsigned int kind = lost ? TREE_KEY : TREE_DEFORM;
                tree_change_put(tree, (TreeChange){.line = key->line, .kind = kind, .place = at, .weights = weights});
            }
            shown += (lost && (key->timeline == REDDO2D_TIMELINE_ATTACHMENT) &&
                      (tree->gone.slot[REDDO2D_SKELETON_INDEX(key->target)] == 0u))
                         ? 1u
                         : 0u;
            last = lost ? last : arith_max(last, key->time);
            at = next;
        }
        if (animation->start > last)
        {
            tree_change_put(tree, (TreeChange){.line = animation->line, .kind = TREE_PAIR, .pair = "start"});
        }
    }
    if (tree->args->gone_out != EMBED_NULL)
    {
        tree->args->gone_out->attachment_keys = shown;
    }
}

static void tree_changed(TreeDelete *tree)
{
    tree->count = 0u;
    tree_things_changed(tree);
    tree_attachments_changed(tree);
    tree_animations_changed(tree);
}

static int tree_change_order(const void *left, const void *right)
{
    const unsigned int one = ((const TreeChange *)left)->line;
    const unsigned int other = ((const TreeChange *)right)->line;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// 1 where the attachment `attachment` stays and has a weight or a `bind` of a bone that goes
static int tree_attachment_loosed(const TreeDelete *tree, unsigned int attachment)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    const Reddo2dAttachment *const one = &skeleton->attachments[attachment];
    unsigned int lost = 0u;
    for (unsigned int at = 0u; (tree->gone.attachment[attachment] == 0u) && (at < one->links); at += 1u)
    {
        lost |= tree->gone.bone[REDDO2D_SKELETON_INDEX(skeleton->links[one->first_link + at])];
    }
    for (unsigned int at = 0u; (tree->gone.attachment[attachment] == 0u) && (at < one->binds); at += 1u)
    {
        lost |= tree->gone.bone[REDDO2D_SKELETON_INDEX(skeleton->links[one->first_bind_link + at])];
    }
    return lost != 0u;
}

// The weights of the attachment of `entry` without the bones that go, through the table `table`. 1, or 0 where the
// vertices pass a bound of an edit
static int tree_weights_loosed(const TreeDelete *tree, TreeWeights *entry, Reddo2dEditWeights *table)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    const Reddo2dPose *const pose = tree->args->pose_read;
    const Reddo2dAttachment *const attachment = &skeleton->attachments[entry->attachment];
    Reddo2dEditMesh *const mesh = &entry->to;
    if (!edit_vertices_read(skeleton, entry->attachment, &entry->from) ||
        (attachment->triangles > (3u * REDDO2D_MESH_TRIANGLES)))
    {
        return 0;
    }
    edit_weights_world_put(&entry->from, pose);
    if (!EMBED_CALL(reddo2d_weights.taken, Reddo2dWeightsCfg, .pose_read = pose, .vertices_read = &entry->from,
                    .weights = table))
    {
        return 0;
    }
    unsigned long long picks = 0ULL;
    for (unsigned int bone = 0u; bone < table->bones; bone += 1u)
    {
        picks |= ((tree->gone.bone[table->bone[bone]] != 0u) ? 1ULL : 0ULL) << bone;
    }
    EMBED_CALL(reddo2d_weights.removed, Reddo2dWeightsCfg, .pose_read = pose, .weights = table, .bone_picks = picks);
    if (!EMBED_CALL(reddo2d_weights.put, Reddo2dWeightsCfg, .pose_read = pose, .vertices_read = &entry->from,
                    .weights_read = table, .vertices_out = &mesh->set))
    {
        return 0;
    }
    // the count of the places of the triangles is whole threes, and each place is below the count of the vertices
    mesh->triangles = attachment->triangles / 3u;
    for (unsigned int at = 0u; at < attachment->triangles; at += 1u)
    {
        mesh->triangle[at] = (unsigned int)skeleton->numbers[attachment->first_triangle + at];
    }
    edit_mesh_ordered(mesh);
    return 1;
}

// The weights of each attachment that loses a bone. `count` is the count of them. 1, or 0 where the pool has no cell or
// the vertices of one pass a bound
static int tree_weights_put(TreeDelete *tree, unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    Reddo2dEditWeights *const table = (Reddo2dEditWeights *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)EMBED_SIZEOF(Reddo2dEditWeights), tree->args->owner);
    if (table == EMBED_NULL)
    {
        return 0;
    }
    int fits = 1;
    for (unsigned int at = 0u; fits && (tree->weighted < count) && (at < skeleton->count.attachments); at += 1u)
    {
        if (tree_attachment_loosed(tree, at))
        {
            tree->weights[tree->weighted].attachment = at;
            fits = tree_weights_loosed(tree, &tree->weights[tree->weighted], table);
            tree->weighted += 1u;
        }
    }
    g_platform_guard->buf_release(table, tree->args->owner);
    return fits;
}

// The run opened at the byte `at` of the line `line`. The text since the last change goes onto `out`, and the change
// takes the text up to the byte `to`, where the line `next` starts
static void tree_opened(TreeDelete *tree, unsigned int at, unsigned int line, unsigned int to, unsigned int next)
{
    const Reddo2dEditTreeCfg *const args = tree->args;
    if (tree->begun)
    {
        tree->fits = tree_piece_ended(args, &tree->piece) && tree->fits;
        // the pieces of a run of lines alone have no text between them
        edit_text_put(&tree->edit, (args->lines != EMBED_NULL) ? at : tree->put, at);
    }
    else
    {
        args->places_out[0] = line;
    }
    args->places_out[1] = (to < args->length) ? next : 0u;
    tree->begun = 1;
    tree->put = to;
    tree->piece = (Reddo2dSkeletonPiece){.line = line, .out = next - line, .from = statement_put_bytes(args->out)};
}

// 1 where the word `word` names a bone or a constraint that goes, in the scopes of the bits `scopes`
static int tree_word_lost(const TreeDelete *tree, StatementWord word, unsigned int scopes)
{
    char name[REDDO2D_CHAIN_BYTES];
    if (statement_name_set(name, word) != REDDO2D_READ)
    {
        return 0;
    }
    const unsigned int place = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                          .skeleton_read = tree->args->skeleton_read, .name = name, .scopes = scopes);
    const unsigned int kind = (place != REDDO2D_NONE) ? REDDO2D_SKELETON_KIND(place) : 0u;
    const unsigned int at = (place != REDDO2D_NONE) ? REDDO2D_SKELETON_INDEX(place) : 0u;
    return ((kind == REDDO2D_SKELETON_BONE) && (tree->gone.bone[at] != 0u)) ||
           ((kind == REDDO2D_SKELETON_CONSTRAINT) && (tree->gone.constraint[at] != 0u));
}

// The words of a skin that stay, a 1 for each. A key with no name left goes
static void tree_skin_kept(const TreeDelete *tree, const StatementWord *words, unsigned int count, unsigned char *kept)
{
    static const char *const s_keys[] = {"bones", "ik", "transform", "path", "physics", "slider"};
    unsigned int key = 0u;
    for (unsigned int at = 2u; at < count; at += 1u)
    {
        int keys = 0;
        for (unsigned int each = 0u; each < (unsigned int)(EMBED_SIZEOF(s_keys) / EMBED_SIZEOF(s_keys[0])); each += 1u)
        {
            keys = keys || statement_word_is(words[at], s_keys[each]);
        }
        key = keys ? at : key;
        const unsigned int kind = (key != 0u) ? skeleton_constraint_kind(words[key]) : REDDO2D_NONE;
        const unsigned int scope = (kind != REDDO2D_NONE) ? REDDO2D_SCOPE_CONSTRAINT(kind) : REDDO2D_SCOPE_CHAIN;
        kept[at] = (!keys && !tree_word_lost(tree, words[at], REDDO2D_SCOPE_BIT(scope))) ? 1u : 0u;
        // a name that stays keeps its key, and the key stands after the name of the skin
        kept[key] |= kept[at];
    }
}

// The words of the constraint `place` that stay, a 1 for each
static void tree_constraint_kept(const TreeDelete *tree, unsigned int place, const StatementWord *words,
                                 unsigned int count, unsigned char *kept)
{
    const unsigned int links = tree->args->skeleton_read->constraints[place].links;
    unsigned int list = 2u;
    // a constraint with a list of bones has the key of the list
    while ((list < count) && !statement_word_is(words[list], "bones") && !statement_word_is(words[list], "bone"))
    {
        list += 2u;
    }
    for (unsigned int at = list + 1u; (at < count) && (at <= (list + links)); at += 1u)
    {
        kept[at] = tree_word_lost(tree, words[at], REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN)) ? 0u : 1u;
    }
}

// The statement `line` of the change `change` onto `out` with the words that stay
static void tree_words_put(TreeDelete *tree, const TreeChange *change, StatementLine line)
{
    VerbaLinea *const out = tree->args->out;
    StatementWord words[REDDO2D_WORDS];
    unsigned char kept[REDDO2D_WORDS];
    unsigned int count = 0u;
    if (statement_words_split(line.text, line.length, words, &count) != REDDO2D_READ)
    {
        tree->fits = 0;
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = kept, .val = 1, .bytes = EMBED_SIZEOF(kept));
    if (change->kind == TREE_SKIN_WORDS)
    {
        tree_skin_kept(tree, words, count, kept);
    }
    else if (change->kind == TREE_CONSTRAINT_WORDS)
    {
        tree_constraint_kept(tree, change->place, words, count, kept);
    }
    else
    {
        // the keys of a `slot` go by twos from the third word, those of a clip from the fourth
        const unsigned int first = statement_word_is(words[0], "attachment") ? 3u : 2u;
        for (unsigned int at = first; (at + 1u) < count; at += 2u)
        {
            const int goes = statement_word_is(words[at], change->pair);
            kept[at] = goes ? 0u : 1u;
            kept[at + 1u] = goes ? 0u : 1u;
        }
    }
    const char *const front = tree->args->text + line.at;
    (void)mmgr_line_put_n(out, front, (embed_word)(line.text - front));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (kept[at] != 0u)
        {
            const char *const from = statement_word_from(line.text, words[at]);
            (void)mmgr_line_put_n(out, " ", (at != 0u) ? 1u : 0u);
            (void)mmgr_line_put_n(out, from,
                                  (embed_word)(statement_word_end(line.text + line.length, words[at]) - from));
        }
    }
    mmgr_line_ch(out, '\n');
}

// The placeholders that the attachments of the skin `skin` leave onto `out`. They stand before the skin, or in its
// place
static void tree_placeholders_put(const TreeDelete *tree, unsigned int skin)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        if ((one->skin == skin) && tree_attachment_leaves(tree, at))
        {
            char chain[2u * REDDO2D_CHAIN_BYTES];
            VerbaLinea made = mmgr_line_over(chain, EMBED_SIZEOF(chain));
            mmgr_line_put(&made, skeleton->slots[one->slot].name);
            mmgr_line_ch(&made, '.');
            mmgr_line_put(&made, one->name);
            (void)mmgr_line_finish(&made);
            mmgr_line_put(tree->args->out, "placeholder ");
            statement_name_put(tree->args->out, chain);
            mmgr_line_ch(tree->args->out, '\n');
        }
    }
}

// the byte past the skin whose statement is at the byte `at`, with the count of its lines into `lines`
static unsigned int tree_skin_end(const TreeDelete *tree, unsigned int at, unsigned int *lines)
{
    const Reddo2dEditTreeCfg *const args = tree->args;
    StatementLine line = statement_line(args->text, args->length, at);
    unsigned int next = edit_text_next(&tree->edit, &line);
    int ended = 0;
    *lines = 1u;
    while (!ended && (next < args->length))
    {
        line = statement_line(args->text, args->length, next);
        unsigned int passed = 1u;
        // an attachment goes to its own `end`, and the next `end` is that of the skin
        ended = statement_begins(line, "end");
        next = statement_begins(line, "attachment") ? edit_attachment_end(&tree->edit, next, &passed)
                                                    : edit_text_next(&tree->edit, &line);
        *lines += passed;
    }
    return next;
}

// The keys of the draw order of `change` onto `out`, with the order of the slots that stay
static void tree_order_put(const TreeDelete *tree, const TreeChange *change)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    long long places[REDDO2D_SLOTS];
    unsigned int order[REDDO2D_SLOTS];
    // the names of the slots that stay, and the place of each `slot` among them
    const char *slots[REDDO2D_SLOTS];
    unsigned int now[REDDO2D_SLOTS];
    unsigned int count = 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        places[slot] = DRAW_ORDER_UNMOVED;
        slots[count] = skeleton->slots[slot].name;
        now[slot] = count;
        count += (tree->gone.slot[slot] == 0u) ? 1u : 0u;
    }
    for (unsigned int at = change->place; at < change->weights; at += 1u)
    {
        const unsigned int slot = REDDO2D_SKELETON_INDEX(skeleton->keys[at].target);
        // a place in the draw order is a whole number far inside 32 bits
        places[slot] = (long long)slot + (long long)skeleton->keys[at].value[0];
    }
    draw_order_made(places, skeleton->count.slots, order);
    unsigned int put = 0u;
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const unsigned int slot = order[at];
        order[put] = now[slot];
        put += (tree->gone.slot[slot] == 0u) ? 1u : 0u;
    }
    unsigned int lines = 0u;
    draw_order_put(skeleton, order, slots, count, tree->args->out, &lines);
}

// the key of a folder of `change` onto `out`, with the slots that stay
static void tree_folder_put(const TreeDelete *tree, const TreeChange *change)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    const Reddo2dKey *const key = &skeleton->keys[change->place];
    const char *names[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        names[slot] = (tree->gone.slot[slot] == 0u) ? skeleton->slots[slot].name : EMBED_NULL;
    }
    draw_order_folder_written((const unsigned char *)key->name, (unsigned int)key->value[REDDO2D_FOLDER_COUNT], names,
                              tree->args->out);
}

// The change `change` at the byte `at`. The byte past the text that it takes goes into `to_out`. The answer is the
// count of the lines of that text
static unsigned int tree_change_written(TreeDelete *tree, const TreeChange *change, unsigned int at,
                                        unsigned int *to_out)
{
    const Reddo2dEditTreeCfg *const args = tree->args;
    const StatementLine line = statement_line(args->text, args->length, at);
    unsigned int lines = 1u;
    unsigned int to = edit_text_next(&tree->edit, &line);
    if (change->kind == TREE_ANIMATION)
    {
        const Reddo2dAnimation *const animation = &args->skeleton_read->animations[change->place];
        lines = animation->end_line - animation->line + 1u;
        // with no text, the span of an animation that goes is its statement alone
        for (unsigned int passed = 1u; (args->lines == EMBED_NULL) && (passed < lines); passed += 1u)
        {
            const StatementLine next = statement_line(args->text, args->length, to);
            to = edit_text_next(&tree->edit, &next);
        }
    }
    to = (change->kind == TREE_SKIN) ? tree_skin_end(tree, at, &lines) : to;
    to = ((change->kind == TREE_ATTACHMENT) || (change->kind == TREE_WEIGHTS))
             ? edit_attachment_end(&tree->edit, at, &lines)
             : to;
    to = ((change->kind == TREE_KEY) || (change->kind == TREE_DEFORM)) ? edit_key_end(&tree->edit, at, &lines) : to;
    tree_opened(tree, at, change->line, to, change->line + lines);
    const int words =
        (change->kind == TREE_SKIN_WORDS) || (change->kind == TREE_CONSTRAINT_WORDS) || (change->kind == TREE_PAIR);
    if ((change->kind == TREE_SKIN) || (change->kind == TREE_SKIN_WORDS) || (change->kind == TREE_SKIN_FRONT))
    {
        tree_placeholders_put(tree, change->place);
    }
    if (words)
    {
        tree_words_put(tree, change, line);
    }
    if (change->kind == TREE_SKIN_FRONT)
    {
        edit_text_put(&tree->edit, at, to);
    }
    if (change->kind == TREE_ORDER)
    {
        tree_order_put(tree, change);
    }
    if (change->kind == TREE_FOLDER)
    {
        tree_folder_put(tree, change);
    }
    if (change->kind == TREE_WEIGHTS)
    {
        const TreeWeights *const entry = &tree->weights[change->weights];
        const int mesh = entry->from.type == REDDO2D_ATTACHMENT_MESH;
        unsigned int written = 0u;
        Reddo2dEditCfg block = tree->edit;
        block.text = args->text + tree->span.at;
        block.length = args->length - tree->span.at;
        block.line = change->line - tree->span.line + 1u;
        block.vertices_read = &entry->to.set;
        block.mesh_read = mesh ? &entry->to : EMBED_NULL;
        block.lines_out = &written;
        tree->fits = reddo2d_edit_vertices_written(&block) && tree->fits;
        mmgr_line_ch(args->out, '\n');
    }
    if (change->kind == TREE_DEFORM)
    {
        const TreeWeights *const entry = &tree->weights[change->weights];
        unsigned int sources[REDDO2D_EDIT_VERTICES];
        for (unsigned int vertex = 0u; vertex < entry->from.vertices; vertex += 1u)
        {
            sources[vertex] = vertex;
        }
        const EditKeysRun run = {.from = &entry->from, .to = &entry->to.set, .sources = sources};
        (void)edit_key_carried(&tree->edit, &run, at, &args->skeleton_read->keys[change->place]);
    }
    *to_out = to;
    return lines;
}

// 1 where the statement `time` at the line `line` loses a key and has none left. Its keys are those before the next
// `time` or `end`. `change` is the place of the first change after the line
static int tree_time_emptied(const TreeDelete *tree, StatementLine statement, unsigned int line, unsigned int change)
{
    const Reddo2dEditTreeCfg *const args = tree->args;
    unsigned int at = edit_text_next(&tree->edit, &statement);
    unsigned int number = line + 1u;
    unsigned int next = change;
    int lost = 0;
    while (at < args->length)
    {
        const StatementLine one = statement_line(args->text, args->length, at);
        const int said = (one.length != 0u) && (one.text[0] != ';');
        if (said && (statement_begins(one, "time") || statement_begins(one, "end")))
        {
            return lost;
        }
        next += ((next < tree->count) && (tree->changes[next].line < number)) ? 1u : 0u;
        const int changes = (next < tree->count) && (tree->changes[next].line == number);
        const unsigned int kind = changes ? tree->changes[next].kind : TREE_ORDER;
        unsigned int lines = 1u;
        if (said && (kind != TREE_KEY) && (kind != TREE_LINE))
        {
            return 0;
        }
        lost = lost || said;
        at = said ? edit_key_end(&tree->edit, at, &lines) : edit_text_next(&tree->edit, &one);
        number += lines;
    }
    return lost;
}

// The walk of the span `span` of the text, which writes each change in it. `change` is the place of the next change to
// write
static void tree_walked(TreeDelete *tree, TreeSpan span, unsigned int *change)
{
    const Reddo2dEditTreeCfg *const args = tree->args;
    unsigned int at = span.at;
    unsigned int number = span.line;
    // the text of the walk ends with the span, and no line of the next one follows
    tree->span = span;
    tree->own.length = span.end;
    tree->edit.length = span.end;
    while ((at < args->length) && (*change < tree->count))
    {
        if (tree->changes[*change].line == number)
        {
            unsigned int to = at;
            number += tree_change_written(tree, &tree->changes[*change], at, &to);
            at = to;
            *change += 1u;
            continue;
        }
        const StatementLine line = statement_line(args->text, args->length, at);
        const unsigned int next = edit_text_next(&tree->edit, &line);
        if (statement_begins(line, "time") && tree_time_emptied(tree, line, number, *change))
        {
            tree_opened(tree, at, number, next, number + 1u);
        }
        at = next;
        number += 1u;
    }
}

// the first change at the line `line` or after it
static unsigned int tree_change_found(const TreeDelete *tree, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = tree->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = tree->changes[middle].line < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return low;
}

// The lines that each change needs, into `spans`. A record takes its own lines. A key takes the lines from the key
// before it to the key after it. A `time` can stand there, and the lines of its offsets do. One walk of the keys finds
// those two for each change
static void tree_spans_found(const TreeDelete *tree, TreeSpans *spans)
{
    const Reddo2dSkeleton *const skeleton = tree->args->skeleton_read;
    unsigned int animation = 0u;
    for (unsigned int at = 0u; at < tree->count; at += 1u)
    {
        const TreeChange *const change = &tree->changes[at];
        TreeSpan span = {.line = change->line, .last = change->line};
        while ((animation < skeleton->count.animations) && (skeleton->animations[animation].end_line < change->line))
        {
            animation += 1u;
        }
        const int keyed =
            (animation < skeleton->count.animations) && (skeleton->animations[animation].line < change->line);
        span.line = keyed ? (skeleton->animations[animation].line + 1u) : span.line;
        span.last = keyed ? skeleton->animations[animation].end_line : span.last;
        const int bodied = (change->kind == TREE_ATTACHMENT) || (change->kind == TREE_WEIGHTS);
        span.last = bodied ? skeleton->attachments[change->place].end_line : span.last;
        span.last = (change->kind == TREE_SKIN) ? skeleton->skins[change->place].end_line : span.last;
        spans->span[at] = span;
    }
    spans->count = tree->count;
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        const unsigned int line = skeleton->keys[at].line;
        const unsigned int found = tree_change_found(tree, line);
        const int same = (found < tree->count) && (tree->changes[found].line == line);
        const unsigned int after = found + (same ? 1u : 0u);
        if (found != 0u)
        {
            TreeSpan *const before = &spans->span[found - 1u];
            before->last = (line < before->last) ? line : before->last;
        }
        if (after < tree->count)
        {
            TreeSpan *const next = &spans->span[after];
            next->line = ((line + 1u) > next->line) && (line < tree->changes[after].line) ? (line + 1u) : next->line;
        }
    }
}

// Each change written from the lines that the caller gives. 1, or 0 where a line does not read or the pool has no cell
static int tree_spans_walked(TreeDelete *tree)
{
    const CellOwner *const owner = tree->args->owner;
    TreeSpans spans = {
        .span = g_platform_guard->temporary_buf_alloc((embed_word)tree->count * EMBED_SIZEOF(TreeSpan), owner)};
    if (spans.span == EMBED_NULL)
    {
        return 0;
    }
    tree_spans_found(tree, &spans);
    tree_spans_joined(&spans);
    const int read = tree_spans_read(&tree->edit, &spans);
    unsigned int change = 0u;
    if (read)
    {
        tree->own.text = spans.text;
        tree->edit.text = spans.text;
        for (unsigned int at = 0u; at < spans.count; at += 1u)
        {
            tree_walked(tree, spans.span[at], &change);
        }
        g_platform_guard->buf_release(spans.text, owner);
    }
    g_platform_guard->buf_release(spans.span, owner);
    return read && (change == tree->count);
}

// The changes made, sorted and written. 1, or 0 where the pool has no cell, `out` is full or nothing changes
static int tree_changes_run(TreeDelete *tree)
{
    const CellOwner *const owner = tree->args->owner;
    tree_changed(tree);
    if (tree->count == 0u)
    {
        return 0;
    }
    tree->changes = (TreeChange *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)tree->count * EMBED_SIZEOF(TreeChange), owner);
    if (tree->changes == EMBED_NULL)
    {
        return 0;
    }
    tree_changed(tree);
    const int sorted = statement_sorted(tree->changes, tree->count, EMBED_SIZEOF(TreeChange), tree_change_order,
                                        owner) != REDDO2D_NONE;
    int written = sorted;
    if (sorted && (tree->args->lines != EMBED_NULL))
    {
        written = tree_spans_walked(tree);
    }
    else if (sorted)
    {
        unsigned int change = 0u;
        tree_walked(tree, (TreeSpan){.line = 1u, .end = tree->args->length}, &change);
    }
    g_platform_guard->buf_release(tree->changes, owner);
    return written && tree->begun && tree->fits && tree_piece_ended(tree->args, &tree->piece) &&
           (mmgr_line_ok(tree->args->out) != EMBED_FALSE);
}

int reddo2d_edit_tree_deleted(const Reddo2dEditTreeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    TreeDelete tree;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tree, .val = 0, .bytes = EMBED_SIZEOF(tree));
    tree.own = *args;
    tree.args = &tree.own;
    tree.edit = (Reddo2dEditCfg){.skeleton_read = skeleton,
                                 .pose_read = args->pose_read,
                                 .text = args->text,
                                 .length = args->length,
                                 .lines = args->lines,
                                 .context = args->context,
                                 .out = args->out,
                                 .owner = args->owner};
    tree.fits = 1;
    // the keys of Clean Up can go with no node
    const int keyed = (args->keys_read != EMBED_NULL) && (args->nodes == 0u);
    if (!keyed && !tree_nodes_marked(&tree))
    {
        return 0;
    }
    tree_spread(&tree);
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        count += tree_attachment_loosed(&tree, at) ? 1u : 0u;
    }
    if (count == 0u)
    {
        return tree_changes_run(&tree);
    }
    tree.weights = (TreeWeights *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * EMBED_SIZEOF(TreeWeights), args->owner);
    if (tree.weights == EMBED_NULL)
    {
        return 0;
    }
    const int deleted = tree_weights_put(&tree, count) && tree_changes_run(&tree);
    g_platform_guard->buf_release(tree.weights, args->owner);
    return deleted;
}

int reddo2d_edit_tree_cleaned(const Reddo2dEditTreeCfg *args)
{
    unsigned char *const keys =
        g_platform_guard->temporary_buf_alloc((embed_word)args->skeleton_read->count.keys + 1u, args->owner);
    if (keys == EMBED_NULL)
    {
        return 0;
    }
    Reddo2dEditTreeGone gone = {0u, 0u, 0u};
    Reddo2dEditTreeCfg own = *args;
    own.nodes = 0u;
    own.keys_read = keys;
    own.gone_out = &gone;
    const int cleaned =
        (EMBED_CALL(reddo2d_dopesheet_clean.unused, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton_read,
                    .animations_read = args->animations_read, .unused_out = keys) != 0u) &&
        reddo2d_edit_tree_deleted(&own);
    g_platform_guard->buf_release(keys, args->owner);
    return cleaned;
}
