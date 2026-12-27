// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_tree_duplicate.c: Duplicate of the tree of Spine. Each thing that takes a copy gets the name of its copy
// (edit_tree_names.c). Then one walk of the text puts the statement of each copy after its source, with the new names.
// Thus a copy of a bone stands after the copy of its parent, and a copy of a `slot` draws right over its source.
//
// The copy of an animation is its block once more, with the copies of its keys. The keys of the draw order take the new
// slots, each of them right over its source
#include "draw_order.h"
#include "edit_tree_internal.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the digits at the end of the name of a source
#define COPY_DIGITS "0123456789"

// A statement of a key of the draw order at the line `line`. The keys from `from` to `end` are that key of Spine, and
// `first` is 1 for the first line of them
typedef struct
{
    unsigned int line;
    unsigned int from;
    unsigned int end;
    unsigned int first;
} CopyOrder;

// The copies. `names` has the name of each copy, and the name of the source where a thing takes none. Then come a 1 for
// each bone, `slot` and constraint with a copy. `joins` is 1 for a constraint whose copy uses the copies of its bones.
// Last come the statements of the draw order by their lines, with their count
typedef struct
{
    TreeNames *names;
    unsigned char bone[REDDO2D_BONES];
    unsigned char slot[REDDO2D_SLOTS];
    unsigned char constraint[REDDO2D_CONSTRAINTS];
    unsigned char joins[REDDO2D_CONSTRAINTS];
    CopyOrder *order;
    unsigned int orders;
} TreeCopies;

// `name` with no digits at the end of its part from the byte `front`. A part of digits alone stays
static void copy_stem(char *name, embed_word front)
{
    const embed_word length = tree_names_length(name);
    embed_word at = front;
    // the walk jumps over each run of other bytes, then over each run of digits. The run that ends the name goes
    while (at < length)
    {
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = name + at, .cap = length - at, .other = COPY_DIGITS);
        const embed_word digits =
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = name + at, .cap = length - at, .other = COPY_DIGITS);
        if (((at + digits) == length) && (at != front))
        {
            name[at] = '\0';
        }
        at += digits;
    }
}

// 1 where no thing of the skeleton has the name `name` or a chain under it, and no copy has the name
static int copy_vacant(const TreeCopies *copies, const char *name)
{
    const TreeNames *const names = copies->names;
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    int vacant = edit_chain_vacant(skeleton, name, "", 0u);
    for (unsigned int at = 0u; vacant && (at < skeleton->count.bones); at += 1u)
    {
        vacant = !tree_names_same(names->bone[at], name);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.slots); at += 1u)
    {
        vacant = !tree_names_same(names->slot[at], name);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.constraints); at += 1u)
    {
        vacant = !tree_names_same(names->constraint[at], name);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.events); at += 1u)
    {
        vacant = (names->event[at] == EMBED_NULL) || !tree_names_same(names->event[at], name);
    }
    for (unsigned int at = 0u; vacant && (at < skeleton->count.animations); at += 1u)
    {
        vacant = (names->animation[at] == EMBED_NULL) || !tree_names_same(names->animation[at], name);
    }
    return vacant;
}

// 1 where no attachment of the `slot` `slot` has the name `name`, and no copy of one has it
static int copy_attachment_vacant(const TreeNames *names, unsigned int slot, const char *name)
{
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    int vacant = 1;
    for (unsigned int at = 0u; vacant && (at < skeleton->count.attachments); at += 1u)
    {
        const int here = skeleton->attachments[at].slot == slot;
        const char *const given = names->attachment[at];
        vacant = !here || (!tree_names_same(skeleton->attachments[at].name, name) &&
                           ((given == EMBED_NULL) || !tree_names_same(given, name)));
    }
    return vacant;
}

// The name of the copy of `source` into `made`: the source with no digits at its end, and the first number from 2 that
// no thing has. The first `front` bytes stay. `slot` is the `slot` of an attachment, REDDO2D_NONE for another thing. 1,
// or 0 where the name is too long
static int copy_named(const TreeCopies *copies, const char *source, embed_word front, unsigned int slot, char *made)
{
    const Reddo2dSkeletonCounts *const count = &copies->names->args->skeleton_read->count;
    const char *const folder = copies->names->args->folder_read;
    if ((slot == REDDO2D_NONE) && (folder != EMBED_NULL) &&
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = source + front, .other = folder, .cap = REDDO2D_CHAIN_BYTES))
    {
        // The copy keeps its name in the new folder. `made` can be a row of the names that the look for the name reads
        char whole[REDDO2D_CHAIN_BYTES];
        VerbaLinea line = mmgr_line_over(whole, EMBED_SIZEOF(whole));
        mmgr_line_put_n(&line, source, front);
        mmgr_line_put(&line, copies->names->args->folder_made);
        mmgr_line_put(&line, source + front + tree_names_length(folder));
        const int free = (mmgr_line_finish(&line) != 0u) && copy_vacant(copies, whole);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made, .src = free ? whole : "", .cap = REDDO2D_CHAIN_BYTES);
        return free;
    }
    char stem[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = stem, .src = source, .cap = EMBED_SIZEOF(stem));
    copy_stem(stem, front);
    // each name of the file and each copy takes at most one of the names that the walk tries
    const unsigned int things =
        (slot != REDDO2D_NONE)
            ? count->attachments
            : (count->bones + count->slots + count->constraints + count->events + count->skins + count->animations);
    char name[REDDO2D_CHAIN_BYTES];
    int vacant = 0;
    int fits = 1;
    for (unsigned int number = 2u; fits && !vacant && (number <= ((2u * things) + 2u)); number += 1u)
    {
        VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
        mmgr_line_put(&line, stem);
        mmgr_line_decimal(&line, number, 1u);
        fits = mmgr_line_finish(&line) != EMBED_FALSE;
        vacant = fits && ((slot != REDDO2D_NONE) ? copy_attachment_vacant(copies->names, slot, name)
                                                 : copy_vacant(copies, name));
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made, .src = vacant ? name : "", .cap = REDDO2D_CHAIN_BYTES);
    return vacant;
}

// 1 for a node of the arguments that is in its table and can take a copy. A bone with no parent takes none, and a skin
// has a Duplicate of its own (edit_duplicate.c)
static int copy_node_fits(const Reddo2dSkeleton *skeleton, unsigned int node)
{
    const Reddo2dSkeletonCounts *const count = &skeleton->count;
    const unsigned int kind = REDDO2D_SKELETON_KIND(node);
    const unsigned int at = REDDO2D_SKELETON_INDEX(node);
    const unsigned int counts[REDDO2D_NODE_PLACEHOLDER + 1u] = {
        0u, count->bones,      count->slots,       count->constraints, count->events,
        0u, count->animations, count->attachments, count->attachments};
    return (kind <= REDDO2D_NODE_PLACEHOLDER) && (at < counts[kind]) &&
           ((kind != REDDO2D_SKELETON_BONE) || (skeleton->bones[at].parent != REDDO2D_NONE));
}

// The marks of the constraint `at`, and with the option of the arguments those of its bones and of its target
static void copy_constraint_marked(TreeCopies *copies, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = copies->names->args->skeleton_read;
    const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
    copies->constraint[at] = 1u;
    if ((copies->names->args->options & REDDO2D_DUPLICATE_BONES) == 0u)
    {
        return;
    }
    for (unsigned int link = 0u; link < constraint->links; link += 1u)
    {
        const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]);
        copies->bone[bone] = (skeleton->bones[bone].parent != REDDO2D_NONE) ? 1u : 0u;
    }
    // a copy of a slider applies the same animation
    if ((constraint->target != REDDO2D_NONE) && (constraint->kind != REDDO2D_CONSTRAINT_SLIDER))
    {
        const unsigned int target = REDDO2D_SKELETON_INDEX(constraint->target);
        if (REDDO2D_SKELETON_KIND(constraint->target) == REDDO2D_SKELETON_SLOT)
        {
            copies->slot[target] = 1u;
        }
        else
        {
            copies->bone[target] = (skeleton->bones[target].parent != REDDO2D_NONE) ? 1u : 0u;
        }
    }
}

// The marks of the nodes of the arguments, and of what stands under the bones. 1, or 0 where a node takes no copy
static int copy_marked(TreeCopies *copies)
{
    const Reddo2dEditTreeCfg *const args = copies->names->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    int fits = args->nodes != 0u;
    for (unsigned int node = 0u; fits && (node < args->nodes); node += 1u)
    {
        const unsigned int at = REDDO2D_SKELETON_INDEX(args->nodes_read[node]);
        const unsigned int kind = REDDO2D_SKELETON_KIND(args->nodes_read[node]);
        fits = copy_node_fits(skeleton, args->nodes_read[node]);
        if (fits && (kind == REDDO2D_SKELETON_BONE))
        {
            copies->bone[at] = 1u;
        }
        else if (fits && (kind == REDDO2D_SKELETON_SLOT))
        {
            copies->slot[at] = 1u;
        }
        else if (fits && (kind == REDDO2D_SKELETON_CONSTRAINT))
        {
            copy_constraint_marked(copies, at);
        }
    }
    // a bone comes after its parent
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        copies->bone[at] |= (parent != REDDO2D_NONE) ? copies->bone[parent] : 0u;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        copies->slot[at] |= copies->bone[skeleton->slots[at].bone];
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        unsigned char joins = 1u;
        for (unsigned int link = 0u; link < constraint->links; link += 1u)
        {
            joins &= copies->bone[REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link])];
        }
        copies->joins[at] = joins;
        copies->constraint[at] |= ((args->options & REDDO2D_DUPLICATE_CONSTRAINTS) != 0u) ? joins : 0u;
    }
    return fits;
}

// The chains of the copies of the bones, the slots and the constraints. What stands under a copy keeps its last link,
// and each other copy takes a number. 1, or 0 where a chain is too long
static int copy_chains_made(TreeCopies *copies)
{
    TreeNames *const names = copies->names;
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    int fits = 1;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const Reddo2dBone *const bone = &skeleton->bones[at];
        const unsigned int parent = bone->parent;
        const embed_word front = (parent != REDDO2D_NONE) ? (tree_names_length(skeleton->bones[parent].name) + 1u) : 0u;
        if (copies->bone[at] == 0u)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = names->bone[at], .src = bone->name,
                       .cap = REDDO2D_CHAIN_BYTES);
        }
        else if (copies->bone[parent] != 0u)
        {
            fits = tree_names_chain_put(names->bone[parent], bone->name + front, names->bone[at]) && fits;
        }
        else
        {
            fits = copy_named(copies, bone->name, front, REDDO2D_NONE, names->bone[at]) && fits;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        const Reddo2dSlot *const slot = &skeleton->slots[at];
        const embed_word front = tree_names_length(skeleton->bones[slot->bone].name) + 1u;
        if (copies->slot[at] == 0u)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = names->slot[at], .src = slot->name,
                       .cap = REDDO2D_CHAIN_BYTES);
        }
        else if (copies->bone[slot->bone] != 0u)
        {
            fits = tree_names_chain_put(names->bone[slot->bone], slot->name + front, names->slot[at]) && fits;
        }
        else
        {
            fits = copy_named(copies, slot->name, front, REDDO2D_NONE, names->slot[at]) && fits;
        }
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const char *const name = skeleton->constraints[at].name;
        embed_word length = 0u;
        const unsigned int place = tree_names_front(skeleton, name, 1u << REDDO2D_SKELETON_BONE, 0, &length);
        const unsigned int bone = (place != REDDO2D_NONE) ? REDDO2D_SKELETON_INDEX(place) : 0u;
        const int under = (place != REDDO2D_NONE) && (copies->bone[bone] != 0u);
        const embed_word front = (place != REDDO2D_NONE) ? (length + 1u) : 0u;
        if (copies->constraint[at] == 0u)
        {
            EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = names->constraint[at], .src = name,
                       .cap = REDDO2D_CHAIN_BYTES);
        }
        else if (under)
        {
            fits = tree_names_chain_put(names->bone[bone], name + front, names->constraint[at]) && fits;
        }
        else
        {
            fits = copy_named(copies, name, front, REDDO2D_NONE, names->constraint[at]) && fits;
        }
    }
    return fits;
}

// The copy of the attachment `at`, whose name goes into `made`. `whole` is 1 for a placeholder, which takes a copy in
// each skin. Two attachments of one name in a `slot` have copies of one name. An attachment of a `slot` with a copy
// goes with the `slot`, and `made` is then empty. 1, or 0 where the name is too long
static int copy_attachment_named(TreeCopies *copies, unsigned int at, int whole, char *made)
{
    TreeNames *const names = copies->names;
    const Reddo2dSkeleton *const skeleton = names->args->skeleton_read;
    const Reddo2dAttachment *const one = &skeleton->attachments[at];
    if (copies->slot[one->slot] != 0u)
    {
        return 1;
    }
    const char *given = EMBED_NULL;
    for (unsigned int other = 0u; other < skeleton->count.attachments; other += 1u)
    {
        const Reddo2dAttachment *const has = &skeleton->attachments[other];
        const int same = (has->slot == one->slot) && tree_names_same(has->name, one->name);
        given = (same && (names->attachment[other] != EMBED_NULL)) ? names->attachment[other] : given;
    }
    if (given != EMBED_NULL)
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made, .src = given, .cap = REDDO2D_CHAIN_BYTES);
    }
    else if (!copy_named(copies, one->name, 0u, one->slot, made))
    {
        return 0;
    }
    names->slot_named[one->slot] = 1u;
    for (unsigned int other = 0u; other < skeleton->count.attachments; other += 1u)
    {
        const Reddo2dAttachment *const has = &skeleton->attachments[other];
        const int same = whole && (has->slot == one->slot) && tree_names_same(has->name, one->name);
        names->attachment[other] = (same || (other == at)) ? made : names->attachment[other];
    }
    return 1;
}

// The names of the copies of the nodes of the arguments, each into its row of `names_out`. The row is empty for a node
// under another node with a copy. 1, or 0 where a name is too long
static int copy_nodes_named(TreeCopies *copies)
{
    TreeNames *const names = copies->names;
    const Reddo2dEditTreeCfg *const args = names->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    int fits = copy_chains_made(copies);
    for (unsigned int node = 0u; fits && (node < args->nodes); node += 1u)
    {
        const unsigned int at = REDDO2D_SKELETON_INDEX(args->nodes_read[node]);
        const unsigned int kind = REDDO2D_SKELETON_KIND(args->nodes_read[node]);
        char *const made = args->names_out[node];
        const char *chain = "";
        made[0] = '\0';
        switch (kind)
        {
        case REDDO2D_SKELETON_BONE:
            chain = (copies->bone[skeleton->bones[at].parent] == 0u) ? names->bone[at] : "";
            break;
        case REDDO2D_SKELETON_SLOT:
            chain = (copies->bone[skeleton->slots[at].bone] == 0u) ? names->slot[at] : "";
            break;
        case REDDO2D_SKELETON_CONSTRAINT:
            chain = names->constraint[at];
            break;
        case REDDO2D_SKELETON_EVENT:
            // a node that comes twice takes one copy
            fits = (names->event[at] != EMBED_NULL) ||
                   copy_named(copies, skeleton->events[at].name, 0u, REDDO2D_NONE, made);
            names->event[at] = (names->event[at] != EMBED_NULL) ? names->event[at] : made;
            continue;
        case REDDO2D_SKELETON_ANIMATION:
            fits = (names->animation[at] != EMBED_NULL) ||
                   copy_named(copies, skeleton->animations[at].name, 0u, REDDO2D_NONE, made);
            names->animation[at] = (names->animation[at] != EMBED_NULL) ? names->animation[at] : made;
            continue;
        default:
            fits = copy_attachment_named(copies, at, kind == REDDO2D_NODE_PLACEHOLDER, made);
            continue;
        }
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = made, .src = chain, .cap = REDDO2D_CHAIN_BYTES);
    }
    return fits;
}

static int copy_order_order(const void *left, const void *right)
{
    const unsigned int one = ((const CopyOrder *)left)->line;
    const unsigned int other = ((const CopyOrder *)right)->line;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The statements of the draw order of each animation into `order`, or their count alone where `order` is EMBED_NULL.
// The keys of an animation go by their timeline and then by their time, and thus those of one time stand together
static unsigned int copy_orders_put(const Reddo2dSkeleton *skeleton, CopyOrder *order)
{
    unsigned int count = 0u;
    for (unsigned int each = 0u; each < skeleton->count.animations; each += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[each];
        const unsigned int end = animation->first_key + animation->keys;
        for (unsigned int at = animation->first_key; at < end;)
        {
            const Reddo2dKey *const key = &skeleton->keys[at];
            unsigned int next = at + 1u;
            unsigned int first = key->line;
            const int ordered = key->timeline == REDDO2D_TIMELINE_DRAWORDER;
            while (ordered && (next < end) && (skeleton->keys[next].timeline == REDDO2D_TIMELINE_DRAWORDER) &&
                   (skeleton->keys[next].time == key->time))
            {
                first = (skeleton->keys[next].line < first) ? skeleton->keys[next].line : first;
                next += 1u;
            }
            for (unsigned int one = at; ordered && (one < next); one += 1u)
            {
                if (order != EMBED_NULL)
                {
                    const unsigned int line = skeleton->keys[one].line;
                    order[count] = (CopyOrder){line, at, next, (line == first) ? 1u : 0u};
                }
                count += 1u;
            }
            at = next;
        }
    }
    return count;
}

// the statement of the draw order at the line `line`, from a binary search, or EMBED_NULL where the line has none
static const CopyOrder *copy_order_found(const TreeCopies *copies, unsigned int line)
{
    unsigned int low = 0u;
    unsigned int high = copies->orders;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) >> 1u);
        const int below = copies->order[middle].line < line;
        low = below ? (middle + 1u) : low;
        high = below ? high : middle;
    }
    return ((low < copies->orders) && (copies->order[low].line == line)) ? &copies->order[low] : EMBED_NULL;
}

// The key of the draw order of `entry` onto `out`, with the copy of each `slot` right over its source. The slots and
// their copies are at most REDDO2D_SLOTS
static void copy_order_put(const TreeCopies *copies, const CopyOrder *entry)
{
    const Reddo2dSkeleton *const skeleton = copies->names->args->skeleton_read;
    long long places[REDDO2D_SLOTS];
    unsigned int order[REDDO2D_SLOTS];
    unsigned int made[REDDO2D_SLOTS];
    // the place of each `slot` among the slots and their copies, with the name at each place
    unsigned int now[REDDO2D_SLOTS];
    const char *names[REDDO2D_SLOTS];
    unsigned int count = 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        places[slot] = DRAW_ORDER_UNMOVED;
        now[slot] = count;
        names[count] = skeleton->slots[slot].name;
        count += 1u;
        if (copies->slot[slot] != 0u)
        {
            names[count] = copies->names->slot[slot];
            count += 1u;
        }
    }
    for (unsigned int at = entry->from; at < entry->end; at += 1u)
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
        made[put] = now[slot];
        put += 1u;
        if (copies->slot[slot] != 0u)
        {
            made[put] = now[slot] + 1u;
            put += 1u;
        }
    }
    unsigned int lines = 0u;
    draw_order_put(skeleton, made, names, count, copies->names->args->out, &lines);
}

// The copies of the lines after the statement at the byte `at`, up to the byte `end`. The number of the first of them
// is `number`. They are the body of an attachment, or the `vertices` of a key
static void copy_body_put(TreeCopies *copies, unsigned int at, unsigned int end, unsigned int number, int animated)
{
    const Reddo2dEditTreeCfg *const args = copies->names->args;
    unsigned int one = number;
    while (at < end)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        tree_names_taken(copies->names, line, one, animated);
        tree_names_line_put(copies->names, line);
        at = edit_text_next(&copies->names->edit, &line);
        one += 1u;
    }
}

// 1 where the statement on show takes a copy. A key of a constraint or of an attachment takes one by the option of the
// arguments
static int copy_line_taken(const TreeCopies *copies, int animated)
{
    const TreeLine *const line = &copies->names->line;
    const int keys = (copies->names->args->options & REDDO2D_DUPLICATE_KEYS) != 0u;
    const int things = (line->own == REDDO2D_SKELETON_BONE) || (line->own == REDDO2D_SKELETON_SLOT);
    if (animated)
    {
        return things || (keys && ((line->own == REDDO2D_SKELETON_CONSTRAINT) || line->held));
    }
    return things || (line->own == REDDO2D_SKELETON_CONSTRAINT) || (line->own == REDDO2D_SKELETON_EVENT) ||
           (line->own == REDDO2D_NODE_ATTACHMENT);
}

// The statement `line` of the number `number` with its copy after it. The byte after the statement and its body goes
// into `at_out`, and the line there into `number_out`
static void copy_statement_put(TreeCopies *copies, StatementLine line, int animated, unsigned int *at_out,
                               unsigned int *number_out)
{
    TreeNames *const names = copies->names;
    unsigned int lines = 1u;
    const unsigned int first = edit_text_next(&names->edit, &line);
    unsigned int end = first;
    if (animated)
    {
        end = edit_key_end(&names->edit, *at_out, &lines);
    }
    else if ((names->line.own == REDDO2D_NODE_ATTACHMENT) && !statement_begins(line, "placeholder"))
    {
        end = edit_attachment_end(&names->edit, *at_out, &lines);
    }
    else if ((names->line.own == REDDO2D_SKELETON_CONSTRAINT) && (copies->joins[names->line.place] == 0u))
    {
        // a copy with one bone of its source keeps each of them, and its new name is its first change
        names->line.count = 1u;
    }
    const unsigned int number = *number_out;
    // the source goes first, and it takes a line end where the text has none after it
    tree_names_opened(names, line.at, number, end, number + lines);
    edit_text_put(&names->edit, line.at, end);
    tree_names_line_put(names, line);
    copy_body_put(copies, first, end, number + 1u, animated);
    *at_out = end;
    *number_out = number + lines;
}

// The statement `line` of a skin of the number `number` with the copies of its bones and its constraints, each after
// its source
static void copy_skin_put(TreeCopies *copies, StatementLine line, unsigned int number)
{
    TreeNames *const names = copies->names;
    const unsigned int next = edit_text_next(&names->edit, &line);
    for (unsigned int part = 0u; part < names->line.count; part += 1u)
    {
        names->line.part[part].from = names->line.part[part].to;
        names->line.part[part].how = TREE_PART_ADDED;
    }
    tree_names_opened(names, line.at, number, next, number + 1u);
    tree_names_line_put(names, line);
}

// The start of the block of an animation: its byte, or REDDO2D_NONE where it takes no copy, and its line
typedef struct
{
    unsigned int at;
    unsigned int number;
} CopyBlock;

static void copy_walked(TreeCopies *copies, unsigned int at, unsigned int to, unsigned int number, int animated);

// The key `line` of a folder of the draw order, of the number `number`, with the copies of its slots. A copy in the
// folder of its source goes right over the source. The copies of a whole folder stand in a folder of their own. They
// take a key of their own after that of the source
static void copy_folder_put(TreeCopies *copies, StatementLine line, unsigned int number)
{
    TreeNames *const names = copies->names;
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    const int split = statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ;
    const int apart = names->args->folder_read != EMBED_NULL;
    // the first word is that of the key
    if (!split || (names->line.count == 0u) || (apart && ((names->line.count + 1u) != count)))
    {
        return;
    }
    const unsigned int next = edit_text_next(&names->edit, &line);
    tree_names_opened(names, line.at, number, next, number + 1u);
    if (apart)
    {
        edit_text_put(&names->edit, line.at, next);
    }
    for (unsigned int part = 0u; !apart && (part < names->line.count); part += 1u)
    {
        names->line.part[part].from = names->line.part[part].to;
        names->line.part[part].how = TREE_PART_ADDED;
    }
    tree_names_line_put(names, line);
}

// The block `block` of an animation once more after its `end`. That is the line `end` of the number `number`. The
// copy has its new name, and its keys take the copies that the keys of its source take
static void copy_block_put(TreeCopies *copies, CopyBlock block, StatementLine end, unsigned int number)
{
    TreeNames *const names = copies->names;
    const Reddo2dEditTreeCfg *const args = names->args;
    const unsigned int next = edit_text_next(&names->edit, &end);
    tree_names_opened(names, end.at, number, next, number + 1u);
    edit_text_put(&names->edit, end.at, next);
    const StatementLine head = statement_line(args->text, args->length, block.at);
    tree_names_taken(names, head, block.number, 0);
    tree_names_line_put(names, head);
    names->put = edit_text_next(&names->edit, &head);
    names->copies = 1;
    copy_walked(copies, names->put, end.at, block.number + 1u, 1);
    names->copies = 0;
    // the walk of the block gave the places of its source, and the run goes on after the `end`
    edit_text_put(&names->edit, names->put, next);
    names->put = next;
    args->places_out[1] = (next < args->length) ? (number + 1u) : 0u;
}

// the walk of the lines from the byte `at` to the byte `to`, which puts the copy after each source
static void copy_walked(TreeCopies *copies, unsigned int at, unsigned int to, unsigned int number, int animated)
{
    TreeNames *const names = copies->names;
    const Reddo2dEditTreeCfg *const args = names->args;
    CopyBlock block = {REDDO2D_NONE, 0u};
    while (at < to)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        const unsigned int next = edit_text_next(&names->edit, &line);
        const int said = (line.length != 0u) && (line.text[0] != ';');
        const CopyOrder *const order = animated ? copy_order_found(copies, number) : EMBED_NULL;
        tree_names_taken(names, line, number, animated);
        if (order != EMBED_NULL)
        {
            tree_names_opened(names, at, number, next, number + 1u);
            if (order->first != 0u)
            {
                copy_order_put(copies, order);
            }
        }
        else if (said && animated && statement_begins(line, "draworder"))
        {
            copy_folder_put(copies, line, number);
        }
        else if (copy_line_taken(copies, animated))
        {
            copy_statement_put(copies, line, animated, &at, &number);
            continue;
        }
        else if (said && !animated && (names->line.count != 0u) && statement_begins(line, "skin"))
        {
            copy_skin_put(copies, line, number);
        }
        if (said && !animated && statement_begins(line, "animation"))
        {
            animated = 1;
            block = (CopyBlock){.at = (names->line.count != 0u) ? at : REDDO2D_NONE, .number = number};
        }
        else if (said && animated && statement_begins(line, "end"))
        {
            animated = 0;
            if (block.at != REDDO2D_NONE)
            {
                copy_block_put(copies, block, line, number);
            }
        }
        at = next;
        number += 1u;
    }
}

// The statements of the draw order by their lines, where a `slot` takes a copy. 1, or 0 where the slots with their
// copies pass REDDO2D_SLOTS, or where the pool has no cell
static int copy_orders_taken(TreeCopies *copies)
{
    const Reddo2dEditTreeCfg *const args = copies->names->args;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int slots = 0u;
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        slots += copies->slot[at];
    }
    const unsigned int count = (slots != 0u) ? copy_orders_put(skeleton, EMBED_NULL) : 0u;
    if (((skeleton->count.slots + slots) > REDDO2D_SLOTS) || (count == 0u))
    {
        return (skeleton->count.slots + slots) <= REDDO2D_SLOTS;
    }
    copies->order = (CopyOrder *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)count * EMBED_SIZEOF(CopyOrder), args->owner);
    if (copies->order == EMBED_NULL)
    {
        return 0;
    }
    copies->orders = copy_orders_put(skeleton, copies->order);
    return statement_sorted(copies->order, count, EMBED_SIZEOF(CopyOrder), copy_order_order, args->owner) !=
           REDDO2D_NONE;
}

// 1 where the key `key` can take a copy, or where it is of the draw order and a `slot` takes one
static int copy_key_taken(const void *context, const Reddo2dKey *key)
{
    const TreeCopies *const copies = (const TreeCopies *)context;
    const unsigned int kind = REDDO2D_SKELETON_KIND(key->target);
    const unsigned int at = REDDO2D_SKELETON_INDEX(key->target);
    const int keys = (copies->names->args->options & REDDO2D_DUPLICATE_KEYS) != 0u;
    if (key->timeline == REDDO2D_TIMELINE_DRAWORDER)
    {
        return copies->orders != 0u;
    }
    if (key->timeline == REDDO2D_TIMELINE_FOLDER)
    {
        return tree_names_foldered(copies->names, key);
    }
    switch (kind)
    {
    case REDDO2D_SKELETON_BONE:
        return copies->bone[at] != 0u;
    case REDDO2D_SKELETON_SLOT:
        return (copies->slot[at] != 0u) ||
               (keys && REDDO2D_TIMELINE_ATTACHED(key->timeline) && (copies->names->slot_named[at] != 0u));
    case REDDO2D_SKELETON_CONSTRAINT:
        return keys && (copies->constraint[at] != 0u);
    default:
        return 0;
    }
}

static void copy_span_walked(void *context, TreeSpan span, int animated)
{
    copy_walked((TreeCopies *)context, span.at, span.end, span.line, animated);
}

int reddo2d_edit_tree_duplicated(const Reddo2dEditTreeCfg *args)
{
    TreeNames *const names = tree_names_begun(args);
    if (names == EMBED_NULL)
    {
        return 0;
    }
    names->keeps = 1;
    TreeCopies copies;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &copies, .val = 0, .bytes = EMBED_SIZEOF(copies));
    copies.names = names;
    int made =
        copy_marked(&copies) && copy_nodes_named(&copies) && copy_orders_taken(&copies) && tree_names_read(names, 1) &&
        tree_names_walked(&(TreeNamesWalk){
            .names = names, .context = &copies, .keyed = copy_key_taken, .walked = copy_span_walked, .copies = 1});
    if (copies.order != EMBED_NULL)
    {
        g_platform_guard->buf_release(copies.order, args->owner);
    }
    made = made && names->begun && names->fits && tree_piece_ended(args, &names->piece) &&
           (mmgr_line_ok(args->out) != EMBED_FALSE);
    g_platform_guard->buf_release(names, args->owner);
    return made;
}
