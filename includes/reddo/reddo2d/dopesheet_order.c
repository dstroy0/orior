// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_order.c: the draw order of the slots, in a key of an animation and in the setup pose. Draw Order of the
// tree of Spine sets the same. A key of Spine holds the order of each `slot`. The text holds a key as one `draworder`
// statement for each `slot` that moves, all at one time. A key with the order of the setup pose has one statement, with
// a move of 0.
//
// The order of the setup pose is the order of the `slot` statements in the text. A new order puts the statements in
// their new order on the same lines. Each key of the draw order keeps its order, and thus takes new moves
#include "dopesheet_internal.h"

#include "draw_order.h"
#include "statement.h"

// the `draworder` statements that give the order `order` onto `out`, and the count of their lines into `lines`
static void order_statements_put(const Reddo2dSkeleton *skeleton, const unsigned int *order, const unsigned int *slots,
                                 VerbaLinea *out, unsigned int *lines)
{
    const unsigned int count = skeleton->count.slots;
    long long places[REDDO2D_SLOTS];
    const unsigned int moves = draw_order_moves(order, count, places);
    *lines = 0u;
    for (unsigned int slot = 0u; slot < count; slot += 1u)
    {
        // where no `slot` moves, the first one takes a move of 0
        const int still = (moves == 0u) && (slot == 0u);
        if (still || (places[slot] != DRAW_ORDER_UNMOVED))
        {
            mmgr_line_put(out, skeleton->slots[(slots != NULL) ? slots[slot] : slot].name);
            mmgr_line_put(out, ".draworder(");
            statement_value_put(out, still ? 0.0 : (double)(places[slot] - (long long)slot));
            mmgr_line_put(out, ")\n");
            *lines += 1u;
        }
    }
}

// whether the key `key` is a key of the draw order
static int dopesheet_order_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    (void)args;
    return key->timeline == REDDO2D_TIMELINE_DRAWORDER;
}

// the statements of the draw order of the put
static int dopesheet_order_statement(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    order_statements_put(args->skeleton_read, args->order_read, NULL, out, lines);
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
    if (entry == NULL)
    {
        return 0;
    }
    // the draw order has one timeline in an animation, past those of the color keys (dopesheet_color.c)
    entry->group = REDDO2D_KEYFRAMES + (3u * REDDO2D_BONES * REDDO2D_TOOLS) + (7u * REDDO2D_SLOTS) + REDDO2D_BONES;
    // the order changes at its key, and so its key has no curve
    entry->curves = 0u;
    return 1;
}

// The walk of a new order of the setup pose. First come its arguments, and the new place of each `slot`. Then come the
// first and the last line that change
typedef struct
{
    const Reddo2dDopesheetCfg *args;
    unsigned int place[REDDO2D_SLOTS];
    unsigned int first;
    unsigned int last;
} OrderWalk;

// The statements of one key of the draw order in the table of the keys. First come the place of the first and
// the place after the last. Then come the first and the last line of them, 0 after the last key
typedef struct
{
    unsigned int from;
    unsigned int end;
    unsigned int first_line;
    unsigned int last_line;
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
        return (OrderKey){at, at, 0u, 0u};
    }
    // the next animation can begin with the time that this one ends with
    unsigned int last = skeleton->count.keys;
    for (unsigned int each = 0u; each < skeleton->count.animations; each += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[each];
        const int holds = (at >= animation->first_key) && (at < (animation->first_key + animation->keys));
        last = holds ? (animation->first_key + animation->keys) : last;
    }
    OrderKey key = {at, at, skeleton->keys[at].line, skeleton->keys[at].line};
    while ((key.end < last) && (skeleton->keys[key.end].timeline == REDDO2D_TIMELINE_DRAWORDER) &&
           (skeleton->keys[key.end].time == skeleton->keys[at].time))
    {
        const unsigned int line = skeleton->keys[key.end].line;
        key.first_line = (line < key.first_line) ? line : key.first_line;
        key.last_line = (line > key.last_line) ? line : key.last_line;
        key.end += 1u;
    }
    return key;
}

// 1 where the line `line` has a statement of the key `key`
static int order_key_holds(const Reddo2dSkeleton *skeleton, const OrderKey *key, unsigned int line)
{
    int holds = 0;
    for (unsigned int at = key->from; !holds && (at < key->end); at += 1u)
    {
        holds = skeleton->keys[at].line == line;
    }
    return holds;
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
    for (unsigned int place = 0u; place < slots; place += 1u)
    {
        order[place] = walk->place[order[place]];
    }
    unsigned int lines = 0u;
    order_statements_put(skeleton, order, walk->args->order_read, walk->args->out, &lines);
}

int reddo2d_dopesheet_reordered(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const unsigned int slots = skeleton->count.slots;
    if ((slots == 0u) || !draw_order_whole(args->order_read, slots))
    {
        return 0;
    }
    // each line of a statement in its place, and of the `slot` that goes there
    OrderWalk walk = {.args = args, .first = REDDO2D_NONE, .last = 0u};
    for (unsigned int place = 0u; place < slots; place += 1u)
    {
        walk.place[args->order_read[place]] = place;
        const unsigned int line = skeleton->slots[place].line;
        const int moves = args->order_read[place] != place;
        walk.first = (moves && (line < walk.first)) ? line : walk.first;
        walk.last = (moves && (line > walk.last)) ? line : walk.last;
    }
    if (walk.first == REDDO2D_NONE)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < skeleton->count.keys; at += 1u)
    {
        const int hit = skeleton->keys[at].timeline == REDDO2D_TIMELINE_DRAWORDER;
        walk.last = (hit && (skeleton->keys[at].line > walk.last)) ? skeleton->keys[at].line : walk.last;
    }
    // the place of the first byte of each `slot` statement, and its bytes with no line end
    StatementLine statements[REDDO2D_SLOTS];
    unsigned int slot_at = 0u;
    unsigned int at = 0u;
    for (unsigned int number = 1u; (at < args->length) && (slot_at < slots); number += 1u)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        if (number == skeleton->slots[slot_at].line)
        {
            statements[slot_at] = line;
            slot_at += 1u;
        }
        at = line.next;
    }
    if (slot_at < slots)
    {
        return 0;
    }
    // The read gives the slots and the keys of the draw order in the order of their lines. Thus one pass meets each of
    // them
    OrderKey key = order_key_next(skeleton, 0u);
    slot_at = 0u;
    at = 0u;
    for (unsigned int number = 1u; (at < args->length) && (number <= walk.last); number += 1u)
    {
        const StatementLine line = statement_line(args->text, args->length, at);
        while ((key.end != key.from) && (key.last_line < number))
        {
            key = order_key_next(skeleton, key.end);
        }
        const int keyed = order_key_holds(skeleton, &key, number);
        const int slotted = (slot_at < slots) && (skeleton->slots[slot_at].line == number);
        if (slotted && (number >= walk.first))
        {
            const StatementLine moved = statements[args->order_read[slot_at]];
            (void)mmgr_line_put_n(args->out, moved.text, moved.length);
            mmgr_line_ch(args->out, '\n');
        }
        else if (keyed && (number == key.first_line))
        {
            order_key_put(&walk, &key);
        }
        else if (!keyed && (number >= walk.first))
        {
            (void)mmgr_line_put_n(args->out, args->text + at, line.next - at);
        }
        slot_at += slotted ? 1u : 0u;
        at = line.next;
    }
    args->lines_out[0] = walk.first;
    args->lines_out[1] = walk.last + 1u;
    return mmgr_line_ok(args->out) != EMBED_FALSE;
}
