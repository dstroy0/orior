// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_rename.c: Rename of the tree of Spine. The new name of a bone is the last part of its chain. Thus what
// stands under the bone takes a new chain too, as in Set Parent (edit_bone_parent.c). First, each bone, each `slot` and
// each constraint gets its chain after the rename. Then one walk of the text puts the new names into each statement
// that has an old one (edit_tree_names.c).
//
// The edit refuses a new text where a thing has another parent, another bone or another target than before
#include "edit_tree_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the bytes that no name holds
#define RENAME_REFUSED "\" \t\r\n(),"

// 1 where `name` can stand in each statement. It is not empty, it has none of the bytes of RENAME_REFUSED, and each of
// its links has a byte
static int rename_legal(const char *name)
{
    const size_t length = tree_names_length(name);
    return (length != 0u) && (length < REDDO2D_CHAIN_BYTES) && (name[0] != '.') && (name[0] != ';') &&
           (name[length - 1u] != '.') &&
           (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name, .cap = length, .other = RENAME_REFUSED) ==
            length) &&
           (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = name, .cap = length, .other = "..", .other_len = 2u) ==
            NULL);
}

// 1 where `name` is the word of a timeline. A key of the parent of a bone with that name would read as the bone
static int rename_timeline(const char *name)
{
    int word = 0;
    for (unsigned int code = 0u; !word && (code < REDDO2D_TIMELINE_EVENT); code += 1u)
    {
        word = tree_names_same(EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = code), name);
    }
    return word;
}

// 1 where a statement takes `path` as the path of an image. It can have a blank, which its quotes hold
static int rename_path_legal(const char *path)
{
    const size_t length = tree_names_length(path);
    return (length != 0u) && (length < REDDO2D_CHAIN_BYTES) &&
           (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = path, .cap = length, .other = "\"\t\r\n") == length);
}

// the attachments with the name of the attachment `at` in its `slot`, each with the new name `name`
static void rename_attachments_named(TreeNames *names, unsigned int at, const char *name)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    names->slot_named[one->slot] = 1u;
    for (unsigned int other = 0u; other < skeleton->count.attachments; other += 1u)
    {
        const Reddo2dAttachment *const has = &skeleton->attachments[other];
        const int same = (has->slot == one->slot) && tree_names_same(has->name, one->name);
        names->attachment[other] = same ? name : names->attachment[other];
    }
}

// The new name `name` of the bone or the `slot` of the node `node` for what has the same name, as the options say. The
// `slot` of a bone takes its name into `links`, and the attachment of a `slot` follows it
static void rename_same_named(TreeNames *names, const char **links, unsigned int node, const char *name)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    const unsigned int options = names->args->options;
    unsigned int slot = (kind == REDDO2D_SKELETON_SLOT) ? REDDO2D_SKELETON_INDEX(node) : REDDO2D_NONE;
    if ((kind == REDDO2D_SKELETON_BONE) && ((options & REDDO2D_RENAME_SLOT) != 0u))
    {
        slot = tree_names_slot_same(skeleton, REDDO2D_SKELETON_INDEX(node));
    }
    if (slot == REDDO2D_NONE)
    {
        return;
    }
    links[REDDO2D_BONES + slot] = name;
    const unsigned int attachment =
        ((options & REDDO2D_RENAME_ATTACHMENT) != 0u) ? tree_names_attachment_same(skeleton, slot) : REDDO2D_NONE;
    if (attachment != REDDO2D_NONE)
    {
        rename_attachments_named(names, attachment, name);
    }
}

// The new name of the node at the place `node` of the arguments, put at its thing. A bone, a `slot` and a constraint
// take theirs into `links`, which has a pointer for each of them. 1, or 0 where the node is not in its table, names the
// skin `default` or has a name that no statement takes
static int rename_node_named(TreeNames *names, const char **links, unsigned int node)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    const unsigned int at = REDDO2D_SKELETON_INDEX(names->args->nodes_read[node]);
    const unsigned int kind = REDDO2D_SKELETON_KIND(names->args->nodes_read[node]);
    const char *const name = names->args->names_read[node];
    const unsigned int counts[REDDO2D_NODE_PATH + 1u] = {
        0u,           count->bones,      count->slots,       count->constraints, count->events,
        count->skins, count->animations, count->attachments, count->attachments, count->attachments};
    if ((kind > REDDO2D_NODE_PATH) || (at >= counts[kind]))
    {
        return 0;
    }
    if (kind == REDDO2D_NODE_PATH)
    {
        names->path[at] = name;
        return tree_names_imaged(&skeleton->attachments[at]) && rename_path_legal(name);
    }
    if (!rename_legal(name) || ((kind <= REDDO2D_SKELETON_CONSTRAINT) && rename_timeline(name)) ||
        ((kind == REDDO2D_SKELETON_SKIN) && tree_names_same(skeleton->skins[at].name, "default")))
    {
        return 0;
    }
    const char **const tables[REDDO2D_NODE_ATTACHMENT] = {
        NULL,         links,       links + REDDO2D_BONES, links + REDDO2D_BONES + REDDO2D_SLOTS,
        names->event, names->skin, names->animation};
    if (kind < REDDO2D_NODE_ATTACHMENT)
    {
        tables[kind][at] = name;
        rename_same_named(names, links, names->args->nodes_read[node], name);
    }
    else if ((kind == REDDO2D_NODE_ATTACHMENT) && tree_names_pathed(skeleton, at))
    {
        // an attachment of the skin `default` has the name of the `slot`, and one of another skin has its `path`
        names->path[at] = name;
    }
    else
    {
        rename_attachments_named(names, at, name);
    }
    return 1;
}

// The new names of the nodes of the arguments, each at its thing. 1, or 0 where one of them does not go
static int rename_nodes_named(TreeNames *names, const char **links)
{
    int fits = names->args->nodes != 0u;
    for (unsigned int node = 0u; fits && (node < names->args->nodes); node += 1u)
    {
        fits = rename_node_named(names, links, node);
    }
    return fits;
}

// the name of the attachment `at` after the rename
static const char *rename_attachment_name(const TreeNames *names, unsigned int at)
{
    return (names->attachment[at] != NULL) ? names->attachment[at] : names->args->skeleton_read->attachments[at].name;
}

// 1 where no attachment of the `slot` of the attachment `at` with another name takes the name that `at` has after the
// rename
static int rename_attachment_apart(const TreeNames *names, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    int apart = 1;
    for (unsigned int other = 0u; apart && (names->attachment[at] != NULL) && (other < skeleton->count.attachments);
         other += 1u)
    {
        const Reddo2dAttachment *const has = &skeleton->attachments[other];
        apart = (has->slot != one->slot) || tree_names_same(has->name, one->name) ||
                !tree_names_same(names->attachment[at], rename_attachment_name(names, other));
    }
    return apart;
}

// 1 where no two names of a `slot` become one name. Two skins can have one name of a `slot`, and the read of the
// skeleton does not refuse two that meet
static int rename_attachments_apart(const TreeNames *names)
{
    int apart = 1;
    for (unsigned int at = 0u; apart && (at < names->args->skeleton_read->count.attachments); at += 1u)
    {
        apart = rename_attachment_apart(names, at);
    }
    return apart;
}

// the name that the thing `at` of the kind `kind` has after the rename. That of a bone, a `slot` or a constraint is its
// chain
static const char *rename_name_after(const TreeNames *names, unsigned int kind, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    switch (kind)
    {
    case REDDO2D_SKELETON_BONE:
        return names->bone[at];
    case REDDO2D_SKELETON_SLOT:
        return names->slot[at];
    case REDDO2D_SKELETON_CONSTRAINT:
        return names->constraint[at];
    case REDDO2D_SKELETON_EVENT:
        return (names->event[at] != NULL) ? names->event[at] : skeleton->events[at].name;
    case REDDO2D_SKELETON_SKIN:
        return (names->skin[at] != NULL) ? names->skin[at] : skeleton->skins[at].name;
    default:
        return (names->animation[at] != NULL) ? names->animation[at] : skeleton->animations[at].name;
    }
}

// 1 where no other thing has the name that the node `node` has after the rename. The bones, the slots and the
// constraints share their names, and each other kind has its own
static int rename_node_apart(const TreeNames *names, unsigned int node)
{
    const Reddo2dSkeletonCounts *const count = &names->args->skeleton_read->count;
    const unsigned int at = REDDO2D_SKELETON_INDEX(node);
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    if (kind >= REDDO2D_NODE_ATTACHMENT)
    {
        const int pathed = (kind == REDDO2D_NODE_PATH) ||
                           ((kind == REDDO2D_NODE_ATTACHMENT) && tree_names_pathed(names->args->skeleton_read, at));
        return pathed || rename_attachment_apart(names, at);
    }
    const unsigned int counts[REDDO2D_NODE_ATTACHMENT] = {
        0u, count->bones, count->slots, count->constraints, count->events, count->skins, count->animations};
    const int chained = kind <= REDDO2D_SKELETON_CONSTRAINT;
    const unsigned int last = chained ? REDDO2D_SKELETON_CONSTRAINT : kind;
    const char *const name = rename_name_after(names, kind, at);
    int apart = 1;
    for (unsigned int of = chained ? REDDO2D_SKELETON_BONE : kind; of <= last; of += 1u)
    {
        for (unsigned int other = 0u; apart && (other < counts[of]); other += 1u)
        {
            apart = ((of == kind) && (other == at)) || !tree_names_same(name, rename_name_after(names, of, other));
        }
    }
    return apart;
}

// The chains of the bones, the slots and the constraints after the rename, with their new names in `links`. 1, or 0
// where one is too long
static int rename_chains_made(TreeNames *names, const char *const *links)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    int fits = 1;
    // a bone comes after its parent, and thus the parent has its new chain
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const Reddo2dBone *const bone = &skeleton->bones[at];
        const int rooted = bone->parent == REDDO2D_NONE;
        const size_t front = rooted ? 0u : (tree_names_length(skeleton->bones[bone->parent].name) + 1u);
        const char *const link = (links[at] != NULL) ? links[at] : (bone->name + front);
        fits = tree_names_chain_put(rooted ? NULL : names->bone[bone->parent], link, names->bone[at]) && fits;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const Reddo2dSlot *const slot = &skeleton->slots[at];
        const char *const given = links[REDDO2D_BONES + at];
        const size_t front = tree_names_length(skeleton->bones[slot->bone].name) + 1u;
        fits = tree_names_chain_put(names->bone[slot->bone], (given != NULL) ? given : (slot->name + front),
                                    names->slot[at]) &&
               fits;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const char *const name = skeleton->constraints[at].name;
        const char *const given = links[REDDO2D_BONES + REDDO2D_SLOTS + at];
        size_t length = 0u;
        const unsigned int place =
            tree_names_front(skeleton, name, (1u << REDDO2D_SKELETON_BONE) | (1u << REDDO2D_SKELETON_SLOT), 0, &length);
        const int free = place == REDDO2D_NONE;
        const unsigned int index = free ? 0u : REDDO2D_SKELETON_INDEX(place);
        const char *const front =
            free ? NULL
                 : ((REDDO2D_SKELETON_KIND(place) == REDDO2D_SKELETON_BONE) ? names->bone[index] : names->slot[index]);
        const char *const link = name + (free ? 0u : (length + 1u));
        fits = tree_names_chain_put(front, (given != NULL) ? given : link, names->constraint[at]) && fits;
    }
    return fits;
}

// the walk of the text, which writes each line that has an old name
static void rename_walked(TreeNames *names)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    unsigned int at = 0u;
    unsigned int number = 1u;
    int animated = 0;
    while (at < args->length)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        const unsigned int next = edit_text_next(&names->edit, &line);
        const int said = (line.length != 0u) && (line.text[0] != ';');
        tree_names_taken(names, line, number, animated);
        if (names->line.count != 0u)
        {
            tree_names_opened(names, line.at, number, next, number + 1u);
            tree_names_line_put(names, line);
        }
        animated =
            said ? ((animated && !statement_begins(line, "end")) || statement_begins(line, "animation")) : animated;
        at = next;
        number += 1u;
    }
}

// 1 where each thing of `made` has the parent, the bone, the bones and the target that it has in `skeleton`
static int rename_kept(const Reddo2dSkeleton *skeleton, const Reddo2dSkeleton *made)
{
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    int kept = (count->bones == made->count.bones) && (count->slots == made->count.slots) &&
               (count->constraints == made->count.constraints) && (count->links == made->count.links) &&
               (count->attachments == made->count.attachments) && (count->keys == made->count.keys);
    for (unsigned int at = 0u; kept && (at < count->bones); at += 1u)
    {
        kept = skeleton->bones[at].parent == made->bones[at].parent;
    }
    for (unsigned int at = 0u; kept && (at < count->slots); at += 1u)
    {
        kept = skeleton->slots[at].bone == made->slots[at].bone;
    }
    for (unsigned int at = 0u; kept && (at < count->constraints); at += 1u)
    {
        kept = skeleton->constraints[at].target == made->constraints[at].target;
    }
    for (unsigned int at = 0u; kept && (at < count->links); at += 1u)
    {
        kept = skeleton->links[at] == made->links[at];
    }
    for (unsigned int at = 0u; kept && (at < count->keys); at += 1u)
    {
        kept = (skeleton->keys[at].target == made->keys[at].target) &&
               (skeleton->keys[at].timeline == made->keys[at].timeline);
    }
    return kept;
}

int reddo2d_edit_tree_judged(const Reddo2dEditTreeCfg *args)
{
    TreeNames *const names = tree_names_begun(args);
    if (names == NULL)
    {
        return 0;
    }
    const char *links[REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS] = {NULL};
    for (unsigned int node = 0u; node < args->nodes; node += 1u)
    {
        args->fits_out[node] = rename_node_named(names, links, node) ? 1u : 0u;
    }
    // a chain that is too long is empty, and the rename itself refuses it
    (void)rename_chains_made(names, links);
    for (unsigned int node = 0u; node < args->nodes; node += 1u)
    {
        args->fits_out[node] =
            ((args->fits_out[node] != 0u) && rename_node_apart(names, args->nodes_read[node])) ? 1u : 0u;
    }
    g_platform_guard->buf_release(names, args->owner);
    return 1;
}

int reddo2d_edit_tree_renamed(const Reddo2dEditTreeCfg *args)
{
    TreeNames *const names = tree_names_begun(args);
    if (names == NULL)
    {
        return 0;
    }
    names->keeps = (args->options & REDDO2D_RENAME_KEEP_PATH) != 0u;
    names->kept = rename_kept;
    const char *links[REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS] = {NULL};
    const size_t first = args->out->at;
    int renamed =
        rename_nodes_named(names, links) && rename_attachments_apart(names) && rename_chains_made(names, links);
    if (renamed)
    {
        rename_walked(names);
        renamed =
            names->begun && names->fits && tree_piece_ended(args, &names->piece) && tree_names_run_reads(names, first);
    }
    g_platform_guard->buf_release(names, args->owner);
    return renamed;
}
