// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_order.c: the draw order of the slots, in a key of an animation and in the setup pose. Draw Order of the
// tree of Spine sets the same. A key of Spine holds the order of each `slot`. The text holds a key as one `draworder`
// statement for each `slot` that moves, all at one time. A key with the order of the setup pose has one statement, with
// a move of 0.
//
// The order of the setup pose is the order of the `slot` statements in the text. A new order puts the statements in
// their new order on the same lines. Each key of the draw order keeps its order, and thus takes new moves.
//
// A key of a folder is one statement with the slots of the folder in their order. It names each of them, and thus a new
// order of the setup pose leaves it as it is
#include "dopesheet_internal.h"

#include "draw_order.h"
#include "edit_internal.h"
#include "statement.h"

// whether the key `key` is a key of the draw order
static int dopesheet_order_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    (void)args;
    return key->timeline == REDDO2D_TIMELINE_DRAWORDER;
}

// the statements of the draw order of the put
static int dopesheet_order_statement(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    draw_order_put(args->skeleton_read, args->order_read, EMBED_NULL, args->skeleton_read->count.slots, out, lines);
    return mmgr_line_ok(out) ? 1 : 0;
}

int reddo2d_dopesheet_ordered(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((skeleton->count.slots == 0u) || !draw_order_whole(args->order_read, skeleton->count.slots) ||
        (skeleton->fps <= 0.0))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(args, dopesheet_order_hit, dopesheet_order_statement, REDDO2D_TIMELINE_DRAWORDER);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    // the draw order has one timeline in an animation, past those of the color keys (dopesheet_color.c)
    entry->group = REDDO2D_KEY_GROUPS + (3u * REDDO2D_BONES * REDDO2D_TOOLS) + (7u * REDDO2D_SLOTS) + REDDO2D_BONES;
    // the order changes at its key, and so its key has no curve
    entry->curves = 0u;
    return 1;
}

// The group of the first new timeline of a folder. It comes after those of the sequences (dopesheet_sequence.c)
#define FOLDER_GROUPS                                                                                                  \
    (REDDO2D_KEY_GROUPS + (3u * REDDO2D_BONES * REDDO2D_TOOLS) + (7u * REDDO2D_SLOTS) + REDDO2D_BONES + 1u +           \
     REDDO2D_EVENTS + (REDDO2D_CONSTRAINTS * 11u) + REDDO2D_ATTACHMENTS)
_Static_assert((FOLDER_GROUPS + REDDO2D_SLOTS) <= (REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + 8192u),
               "dopesheet_order.c: the groups of the folders stay under the groups of a paste");

// whether the key `key` is a key of the folder of the put, whose slots are those of the key `from_read`
static int dopesheet_folder_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    return (key->timeline == REDDO2D_TIMELINE_FOLDER) && (draw_order_folder_order(key, args->from_read) == 0);
}

// the statement of the folder of the put
static int dopesheet_folder_statement(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const char *names[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        names[slot] = skeleton->slots[slot].name;
    }
    // the slots are bytes of the name of the key
    draw_order_folder_written((const unsigned char *)args->from_read->name, args->slots, names, out);
    *lines = 1u;
    return mmgr_line_ok(out) ? 1 : 0;
}

int reddo2d_dopesheet_foldered(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dKey made = {.timeline = REDDO2D_TIMELINE_FOLDER};
    made.value[REDDO2D_FOLDER_COUNT] = (double)args->slots;
    int whole = (args->slots <= skeleton->count.slots) && (skeleton->fps > 0.0);
    for (unsigned int at = 0u; whole && (at < args->slots); at += 1u)
    {
        whole = args->order_read[at] < skeleton->count.slots;
        // the place of a `slot` is below REDDO2D_SLOTS, which one byte holds
        made.name[at] = (char)(unsigned char)args->order_read[at];
    }
    if (!whole || !draw_order_folder_made(&made))
    {
        return 0;
    }
    Reddo2dDopesheetCfg own = *args;
    own.from_read = &made;
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(&own, dopesheet_folder_hit, dopesheet_folder_statement, REDDO2D_TIMELINE_FOLDER);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    // The timeline of a folder is the place of its first key in the animation. With no key yet it has a group of its
    // own, after those that the other new folders of the take have
    unsigned int group = FOLDER_GROUPS;
    for (unsigned int at = 0u; at < *args->entries_count_out; at += 1u)
    {
        const Reddo2dDopesheetEntry *const one = &args->entries[at];
        const int beside = (one != entry) && (one->timeline == REDDO2D_TIMELINE_FOLDER) && (one->group >= group);
        group = beside ? (one->group + 1u) : group;
    }
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        group = dopesheet_folder_hit(&own, &skeleton->keys[place]) ? place : group;
    }
    entry->group = group;
    // the order changes at its key, and so its key has no curve
    entry->curves = 0u;
    return 1;
}

// A new order of the setup pose: its arguments, and the new place of each `slot`
typedef struct
{
    const Reddo2dEditCfg *args;
    unsigned int place[REDDO2D_SLOTS];
} OrderWalk;

// The statements of one key of the draw order in the table of the keys. First come the place of the first and the place
// after the last. Then comes the first line of them, 0 after the last key
typedef struct
{
    unsigned int from;
    unsigned int end;
    unsigned int first_line;
} OrderKey;

// The next key of the draw order from the place `from` of the keys of `skeleton`. The keys of an animation go by their
// timeline and then by their time. Thus the statements of one key stand together, and the keys go by their lines. The
// statements of one key go by their `slot`, in any order of their lines
static OrderKey order_key_next(const Reddo2dSkeleton *skeleton, unsigned int from)
{
    unsigned int at = from;
    while ((at < skeleton->count.keys) && (skeleton->keys[at].timeline != REDDO2D_TIMELINE_DRAWORDER))
    {
        at += 1u;
    }
    if (at >= skeleton->count.keys)
    {
        return (OrderKey){at, at, 0u};
    }
    // the next animation can begin with the time that this one ends with
    unsigned int last = skeleton->count.keys;
    for (unsigned int each = 0u; each < skeleton->count.animations; each += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[each];
        const int holds = (at >= animation->first_key) && (at < (animation->first_key + animation->keys));
        last = holds ? (animation->first_key + animation->keys) : last;
    }
    OrderKey key = {at, at, skeleton->keys[at].line};
    while ((key.end < last) && (skeleton->keys[key.end].timeline == REDDO2D_TIMELINE_DRAWORDER) &&
           (skeleton->keys[key.end].time == skeleton->keys[at].time))
    {
        const unsigned int line = skeleton->keys[key.end].line;
        key.first_line = (line < key.first_line) ? line : key.first_line;
        key.end += 1u;
    }
    return key;
}

// The statements of the key `key` of the draw order onto the text, with the moves from the new setup pose
static void order_key_put(const OrderWalk *walk, const OrderKey *key)
{
    const Reddo2dSkeleton *const skeleton = walk->args->skeleton_read;
    const unsigned int slots = skeleton->count.slots;
    long long places[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        places[slot] = DRAW_ORDER_UNMOVED;
    }
    for (unsigned int at = key->from; at < key->end; at += 1u)
    {
        const unsigned int slot = REDDO2D_SKELETON_INDEX(skeleton->keys[at].target);
        // a place in the draw order is a whole number far inside 32 bits
        places[slot] = (long long)slot + (long long)skeleton->keys[at].value[0];
    }
    unsigned int order[REDDO2D_SLOTS];
    draw_order_made(places, slots, order);
    const char *names[REDDO2D_SLOTS];
    for (unsigned int place = 0u; place < slots; place += 1u)
    {
        order[place] = walk->place[order[place]];
        names[place] = skeleton->slots[walk->args->order_read[place]].name;
    }
    unsigned int lines = 0u;
    draw_order_put(skeleton, order, names, slots, walk->args->out, &lines);
}

static int order_piece_order(const void *left, const void *right)
{
    const unsigned int one = ((const Reddo2dSkeletonPiece *)left)->line;
    const unsigned int other = ((const Reddo2dSkeletonPiece *)right)->line;
    return (int)(one > other) - (int)(one < other);
}

// The lines from `first` to `last` onto the text with each `slot` statement in its new order, and their piece into
// `piece`. 1, or 0 where a line does not read or the pool has no cell
static int order_slots_put(const Reddo2dEditCfg *args, unsigned int first, unsigned int last,
                           Reddo2dSkeletonPiece *piece)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    TreeSpan span = {.line = first, .last = last};
    TreeSpans spans = {.span = &span, .count = 1u};
    if (!tree_spans_read(args, &spans))
    {
        return 0;
    }
    StatementLine statements[REDDO2D_SLOTS] = {{EMBED_NULL, 0u, 0u, 0u}};
    // the first walk finds the statement of each `slot`, and the second one writes the lines
    for (unsigned int pass = 0u; pass < 2u; pass += 1u)
    {
        unsigned int at = span.at;
        unsigned int slot = 0u;
        for (unsigned int number = first; number <= last; number += 1u)
        {
            const StatementLine line = statement_line(spans.text, span.end, at);
            while ((slot < skeleton->count.slots) && (skeleton->slots[slot].line < number))
            {
                slot += 1u;
            }
            const int slotted = (slot < skeleton->count.slots) && (skeleton->slots[slot].line == number);
            if (slotted && (pass == 0u))
            {
                statements[slot] = line;
            }
            else if (slotted)
            {
                // a `slot` that moves lies between the first and the last of them, and so does the one in its place
                const StatementLine moved = statements[args->order_read[slot]];
                (void)mmgr_line_put_n(args->out, moved.text, moved.length);
                mmgr_line_ch(args->out, '\n');
            }
            else if (pass != 0u)
            {
                (void)mmgr_line_put_n(args->out, spans.text + at, line.next - at);
            }
            at = line.next;
        }
    }
    g_platform_guard->buf_release(spans.text, args->owner);
    piece->bytes = statement_put_bytes(args->out) - piece->from;
    return 1;
}

int reddo2d_edit_slots_ordered(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int slots = skeleton->count.slots;
    if ((slots == 0u) || !draw_order_whole(args->order_read, slots))
    {
        return 0;
    }
    OrderWalk walk = {.args = args};
    unsigned int first = REDDO2D_NONE;
    unsigned int last = 0u;
    for (unsigned int place = 0u; place < slots; place += 1u)
    {
        walk.place[args->order_read[place]] = place;
        const unsigned int line = skeleton->slots[place].line;
        const int moves = args->order_read[place] != place;
        first = (moves && (line < first)) ? line : first;
        last = (moves && (line > last)) ? line : last;
    }
    if (first == REDDO2D_NONE)
    {
        return 0;
    }
    unsigned int count = 1u;
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        count += (skeleton->keys[at].timeline == REDDO2D_TIMELINE_DRAWORDER) ? 1u : 0u;
    }
    Reddo2dSkeletonPiece *const pieces =
        g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(Reddo2dSkeletonPiece), args->owner);
    if (pieces == EMBED_NULL)
    {
        return 0;
    }
    pieces[0] =
        (Reddo2dSkeletonPiece){.line = first, .out = (last - first) + 1u, .from = statement_put_bytes(args->out)};
    int made = order_slots_put(args, first, last, &pieces[0]);
    unsigned int put = 1u;
    // the first statement of a key takes the new moves, and each other one goes
    for (OrderKey key = order_key_next(skeleton, 0u); made && (key.end != key.from);
         key = order_key_next(skeleton, key.end))
    {
        for (unsigned int at = key.from; at < key.end; at += 1u)
        {
            const unsigned int line = skeleton->keys[at].line;
            pieces[put] = (Reddo2dSkeletonPiece){.line = line, .out = 1u, .from = statement_put_bytes(args->out)};
            if (line == key.first_line)
            {
                order_key_put(&walk, &key);
            }
            pieces[put].bytes = statement_put_bytes(args->out) - pieces[put].from;
            put += 1u;
        }
    }
    made = made && (statement_sorted(pieces, put, EMBED_SIZEOF(Reddo2dSkeletonPiece), order_piece_order, args->owner) !=
                    REDDO2D_NONE);
    for (unsigned int at = 0u; made && (at < put); at += 1u)
    {
        made = platform_array_appended(args->pieces_out, &pieces[at]);
    }
    g_platform_guard->buf_release(pieces, args->owner);
    *args->lines_out = first;
    args->places_out[0] = first;
    args->places_out[1] = last + 1u;
    return made && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
