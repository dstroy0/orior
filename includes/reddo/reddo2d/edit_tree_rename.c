// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_rename.c: Rename of the tree of Spine. The new name of a bone is the last part of its chain. Thus what
// stands under the bone takes a new chain too, as in Set Parent (edit_bone_parent.c). First, each bone, each `slot` and
// each constraint gets its chain after the rename. Then one walk of the text puts the new names into each statement
// that has an old one (edit_tree_names.c).
//
// The edit refuses a name that two things take, and a name that gives a thing another parent or another bone. The names
// after the rename show both, and no read of the new text comes
#include "edit_tree_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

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

// The walk of the span `span` of the text, which writes each line that has an old name. `animated` is 1 where the span
// starts inside of an animation
static void rename_walked(TreeNames *names, TreeSpan span, int animated)
{
    const Reddo2dEditTreeCfg *const args = names->args;
    unsigned int at = span.at;
    unsigned int number = span.line;
    int inside = animated;
    while (at < args->length)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        const unsigned int next = edit_text_next(&names->edit, &line);
        const int said = (line.length != 0u) && (line.text[0] != ';');
        tree_names_taken(names, line, number, inside);
        if (names->line.count != 0u)
        {
            tree_names_opened(names, line.at, number, next, number + 1u);
            tree_names_line_put(names, line);
        }
        inside = said ? ((inside && !statement_begins(line, "end")) || statement_begins(line, "animation")) : inside;
        at = next;
        number += 1u;
    }
}

// 1 where the statement of the key `key` has a name that is new. That is the chain of its target, or its attachment
// with the skin
static int rename_key_named(const TreeNames *names, const Reddo2dKey *key)
{
    const unsigned int slot = REDDO2D_SKELETON_INDEX(key->target);
    const int slotted = REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_SLOT;
    const int attached = slotted && (names->slot_named[slot] != 0u);
    const int skinned = REDDO2D_TIMELINE_ATTACHED(key->timeline) && (names->skin[key->skin] != NULL);
    return attached || skinned || (tree_names_new(names, key->target) != NULL);
}

// the last line of the text that a record outside of the animations has
static unsigned int rename_last_line(const Reddo2dSkeleton *skeleton)
{
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    // the records of a table are in the order of their lines, but the attachments go by their skins
    const unsigned int lines[5] = {(count->bones != 0u) ? skeleton->bones[count->bones - 1u].line : 0u,
                                   (count->slots != 0u) ? skeleton->slots[count->slots - 1u].line : 0u,
                                   (count->constraints != 0u) ? skeleton->constraints[count->constraints - 1u].line
                                                              : 0u,
                                   (count->events != 0u) ? skeleton->events[count->events - 1u].line : 0u,
                                   (count->skins != 0u) ? skeleton->skins[count->skins - 1u].end_line : 0u};
    unsigned int last = 0u;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        last = (lines[at] > last) ? lines[at] : last;
    }
    for (unsigned int at = 0u; at < count->attachments; at += 1u)
    {
        last = (skeleton->attachments[at].end_line > last) ? skeleton->attachments[at].end_line : last;
    }
    return last;
}

// The lines that can have an old name put into `spans`, or counted alone where its table is NULL. Those are the lines
// outside of the animations with the statement of each animation, and the line of each key with a new name
static void rename_spans_found(const TreeNames *names, TreeSpans *spans)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const unsigned int last = rename_last_line(skeleton);
    unsigned int first = 1u;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at <= skeleton->count.animations; at += 1u)
    {
        const int tail = at == skeleton->count.animations;
        const TreeSpan span = {.line = first, .last = tail ? last : skeleton->animations[at].line};
        const int whole = span.last >= span.line;
        if ((spans->span != NULL) && whole)
        {
            spans->span[count] = span;
        }
        count += whole ? 1u : 0u;
        first = tail ? first : (skeleton->animations[at].end_line + 1u);
    }
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[at];
        const int named = rename_key_named(names, key);
        if ((spans->span != NULL) && named)
        {
            spans->span[count] = (TreeSpan){.line = key->line, .last = key->line};
        }
        count += named ? 1u : 0u;
    }
    spans->count = count;
}

static int rename_span_order(const void *left, const void *right)
{
    const TreeSpan *const one = (const TreeSpan *)left;
    const TreeSpan *const other = (const TreeSpan *)right;
    return (int)(one->line > other->line) - (int)(one->line < other->line);
}

// The new names put into the lines that the caller gives. 1, or 0 where a line does not read or the pool has no cell
static int rename_spans_walked(TreeNames *names)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const CellOwner *const owner = names->args->owner;
    TreeSpans spans = {.span = NULL};
    rename_spans_found(names, &spans);
    spans.span = g_platform_guard->temporary_buf_alloc(((size_t)spans.count + 1u) * sizeof(TreeSpan), owner);
    if (spans.span == NULL)
    {
        return 0;
    }
    rename_spans_found(names, &spans);
    const int sorted =
        statement_sorted(spans.span, spans.count, sizeof(TreeSpan), rename_span_order, owner) != REDDO2D_NONE;
    tree_spans_joined(&spans);
    const int read = sorted && tree_spans_read(names->args, &spans);
    unsigned int animation = 0u;
    for (unsigned int at = 0u; read && (at < spans.count); at += 1u)
    {
        const TreeSpan span = spans.span[at];
        while ((animation < skeleton->count.animations) && (skeleton->animations[animation].end_line < span.line))
        {
            animation += 1u;
        }
        const int inside =
            (animation < skeleton->count.animations) && (skeleton->animations[animation].line < span.line);
        tree_names_spanned(names, spans.text, span.end);
        rename_walked(names, span, inside);
    }
    if (read)
    {
        g_platform_guard->buf_release(spans.text, owner);
    }
    g_platform_guard->buf_release(spans.span, owner);
    return read;
}

// The name of each thing after the rename put into `keys`, which has room for them. The answer is their count
static unsigned int rename_keys_made(const TreeNames *names, Reddo2dNameKey *keys)
{
    const Reddo2dSkeletonCounts *const count = &names->args->skeleton_read->count;
    const unsigned int counts[REDDO2D_NODE_ATTACHMENT] = {
        0u, count->bones, count->slots, count->constraints, count->events, count->skins, count->animations};
    unsigned int put = 0u;
    for (unsigned int kind = REDDO2D_SKELETON_BONE; kind < REDDO2D_NODE_ATTACHMENT; kind += 1u)
    {
        for (unsigned int at = 0u; at < counts[kind]; at += 1u)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &keys[put], .val = 0, .bytes = sizeof(keys[put]));
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = keys[put].name, .src = rename_name_after(names, kind, at),
                       .cap = REDDO2D_CHAIN_BYTES);
            keys[put].place = REDDO2D_SKELETON_PLACE(kind, at);
            put += 1u;
        }
    }
    return put;
}

// Whether each bone, each `slot` and each attachment finds the parent that it has among the names of `named`
static int rename_parents_kept(const TreeNames *names, const Reddo2dSkeleton *named)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    unsigned int cut = 0u;
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < skeleton->count.bones); at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        const unsigned int place =
            (parent != REDDO2D_NONE) ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, parent) : REDDO2D_NONE;
        kept = skeleton_front(named, names->bone[at], REDDO2D_SKELETON_BONE, &cut) == place;
    }
    for (unsigned int at = 0u; kept && (at < skeleton->count.slots); at += 1u)
    {
        kept = skeleton_front(named, names->slot[at], REDDO2D_SKELETON_BONE, &cut) ==
               REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, skeleton->slots[at].bone);
    }
    for (unsigned int at = 0u; kept && (at < skeleton->count.attachments); at += 1u)
    {
        char chain[REDDO2D_CHAIN_BYTES];
        const unsigned int slot = skeleton->attachments[at].slot;
        kept = tree_names_chain_put(names->slot[slot], rename_attachment_name(names, at), chain) &&
               (skeleton_front(named, chain, REDDO2D_SKELETON_SLOT, &cut) ==
                REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, slot));
    }
    return kept;
}

// 1 where no two things have one name after the rename, and each thing keeps its parent. 0 too where the pool has no
// cell
static int rename_reads(const TreeNames *names)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const size_t room = (size_t)skeleton->count.names + 1u;
    Reddo2dNameKey *const keys =
        g_platform_guard->temporary_buf_alloc(2u * room * sizeof(Reddo2dNameKey), names->args->owner);
    if (keys == NULL)
    {
        return 0;
    }
    Reddo2dSkeleton named = *skeleton;
    named.names = keys;
    named.count.names = rename_keys_made(names, keys);
    const int reads = (EMBED_CALL(reddo2d_chain.names_sorted, Reddo2dChainCfg, .keys = keys,
                                  .names_count = named.count.names, .scratch = keys + room) == 0u) &&
                      rename_parents_kept(names, &named);
    g_platform_guard->buf_release(keys, names->args->owner);
    return reads;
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
    const char *links[REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS] = {NULL};
    int renamed = rename_nodes_named(names, links) && rename_attachments_apart(names) &&
                  rename_chains_made(names, links) && rename_reads(names);
    if (renamed && (args->lines != NULL))
    {
        renamed = rename_spans_walked(names);
    }
    else if (renamed)
    {
        rename_walked(names, (TreeSpan){.line = 1u, .end = args->length}, 0);
    }
    renamed = renamed && names->begun && names->fits && tree_piece_ended(args, &names->piece) &&
              (mmgr_line_ok(args->out) != EMBED_FALSE);
    g_platform_guard->buf_release(names, args->owner);
    return renamed;
}
