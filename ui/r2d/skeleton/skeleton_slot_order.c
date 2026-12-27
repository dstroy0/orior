// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_slot_order.c: the draw order of the slots at a frame
#include "skeleton_slot_order.h"

#include "../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../includes/reddo/reddo2d/draw_order.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

unsigned int r2d_skeleton_slot_order_keys(const R2dSkeletonSlotOrderCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const held = &skeleton->animations[args->animation];
    unsigned int count = 0u;
    unsigned int folder = 0u;
    const Reddo2dKey *before = EMBED_NULL;
    for (unsigned int at = 0u; at < held->keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        const int foldered = key->timeline == REDDO2D_TIMELINE_FOLDER;
        if (!foldered && (key->timeline != REDDO2D_TIMELINE_DRAWORDER))
        {
            continue;
        }
        const unsigned int frame =
            EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = key->time, .fps = skeleton->fps);
        // the keys of one folder stand together, and an outer folder comes before the folders in it
        folder += (foldered && ((before == EMBED_NULL) || (draw_order_folder_order(before, key) != 0))) ? 1u : 0u;
        before = foldered ? key : before;
        const unsigned int slots = foldered ? (unsigned int)key->value[REDDO2D_FOLDER_COUNT] : 1u;
        // a key goes in whole, or not at all
        if (slots > (args->room - count))
        {
            return count;
        }
        for (unsigned int slot = 0u; foldered && (slot < slots); slot += 1u)
        {
            // a `slot` of a folder is one byte of the name of its key
            args->moves_out[count + slot] =
                (R2dSkeletonSlotMove){frame, (unsigned char)key->name[slot], (long long)slot, folder};
        }
        if (!foldered)
        {
            // a place in the draw order is a whole number far inside 32 bits
            args->moves_out[count] =
                (R2dSkeletonSlotMove){frame, REDDO2D_SKELETON_INDEX(key->target), (long long)key->value[0], 0u};
        }
        count += slots;
    }
    return count;
}

unsigned int r2d_skeleton_slot_order_last(const R2dSkeletonSlotOrderCfg *args)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const unsigned int frame = args->moves_read[at].frame;
        const int whole = args->moves_read[at].folder == 0u;
        found = (whole && (frame <= args->place) && ((found == REDDO2D_NONE) || (frame > found))) ? frame : found;
    }
    return found;
}

// The keys of one folder among the moves. First come its number and the slots of its first key. Then comes the last key
// up to a place, with no slots where none is, and whether a key stands at that place. Last is the next move after them
typedef struct
{
    unsigned int folder;
    unsigned int from;
    unsigned int slots;
    unsigned int last;
    int shows;
    int stands;
    unsigned int next;
} OrderFolder;

// the keys of the first folder from the move `from` on, with the number 0 where none is
static OrderFolder order_folder_next(const R2dSkeletonSlotOrderCfg *args, unsigned int from)
{
    unsigned int at = from;
    while ((at < args->count) && (args->moves_read[at].folder == 0u))
    {
        at += 1u;
    }
    OrderFolder found = {.from = at, .next = at};
    found.folder = (at < args->count) ? args->moves_read[at].folder : 0u;
    while ((at < args->count) && (args->moves_read[at].folder == found.folder))
    {
        const int first = args->moves_read[at].places == 0LL;
        const int past = (args->place == REDDO2D_NONE) || (args->moves_read[at].frame > args->place);
        // the keys of a folder go by their times, and thus the last one up to the place wins
        found.last = (first && !past) ? at : found.last;
        found.shows = found.shows || (first && !past);
        found.stands = found.stands || (args->moves_read[at].frame == args->place);
        // each key of a folder has a move for each of its slots, with the places from 0 on
        const unsigned int slots = (unsigned int)args->moves_read[at].places + 1u;
        found.slots = (slots > found.slots) ? slots : found.slots;
        at += 1u;
    }
    found.next = at;
    return found;
}

// the slots of the folder `folder` as bits into `bits`
static void order_folder_bits(const R2dSkeletonSlotOrderCfg *args, const OrderFolder *folder, unsigned long long *bits)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bits, .val = 0,
               .bytes = R2D_SKELETON_SLOT_ORDER_WORDS * EMBED_SIZEOF(unsigned long long));
    for (unsigned int at = 0u; at < folder->slots; at += 1u)
    {
        const unsigned int slot = args->moves_read[folder->from + at].slot;
        bits[slot / 64u] |= 1ULL << (slot % 64u);
    }
}

// the slots with a bit in `bits` into `slots_out`, in the order `order` of `count` slots, and their count
static unsigned int order_picked(const unsigned int *order, unsigned int count, const unsigned long long *bits,
                                 unsigned int *slots_out)
{
    unsigned int found = 0u;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        const unsigned int slot = order[place];
        slots_out[found] = slot;
        // a bit is 1 or 0, and `found` is at most `place`
        found += (unsigned int)((bits[slot / 64u] >> (slot % 64u)) & 1ULL);
    }
    return found;
}

// the slots with a bit in `bits` put into their places of the order `order` of `count` slots, as `slots` has them
static void order_put(unsigned int *order, unsigned int count, const unsigned long long *bits,
                      const unsigned int *slots)
{
    unsigned int next = 0u;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        const unsigned int slot = order[place];
        const int inside = ((bits[slot / 64u] >> (slot % 64u)) & 1ULL) != 0ULL;
        order[place] = inside ? slots[next] : slot;
        next += inside ? 1u : 0u;
    }
}

// the order of the last key of the whole draw order at the place of the arguments into `order_out`
static void order_whole_shown(const R2dSkeletonSlotOrderCfg *args, unsigned int *order_out)
{
    const unsigned int last = (args->place != REDDO2D_NONE) ? r2d_skeleton_slot_order_last(args) : REDDO2D_NONE;
    long long places[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < args->slots; slot += 1u)
    {
        places[slot] = DRAW_ORDER_UNMOVED;
    }
    for (unsigned int at = 0u; (last != REDDO2D_NONE) && (at < args->count); at += 1u)
    {
        const R2dSkeletonSlotMove *const move = &args->moves_read[at];
        if ((move->folder == 0u) && (move->frame == last) && (move->slot < args->slots))
        {
            places[move->slot] = (long long)move->slot + move->places;
        }
    }
    draw_order_made(places, args->slots, order_out);
}

void r2d_skeleton_slot_order_shown(const R2dSkeletonSlotOrderCfg *args)
{
    order_whole_shown(args, args->order_out);
    for (OrderFolder folder = order_folder_next(args, 0u); folder.folder != 0u;
         folder = order_folder_next(args, folder.next))
    {
        unsigned long long bits[R2D_SKELETON_SLOT_ORDER_WORDS];
        unsigned int own[REDDO2D_SLOTS];
        order_folder_bits(args, &folder, bits);
        for (unsigned int at = 0u; folder.shows && (at < folder.slots); at += 1u)
        {
            own[at] = args->moves_read[folder.last + at].slot;
        }
        if (folder.shows)
        {
            order_put(args->order_out, args->slots, bits, own);
        }
    }
}

// 1 where the last key of the folder `folder` gives its slots another order than the `count` slots at `wanted`
static int order_folder_turned(const R2dSkeletonSlotOrderCfg *args, const OrderFolder *folder,
                               const unsigned int *wanted)
{
    int turned = 0;
    for (unsigned int at = 0u; at < folder->slots; at += 1u)
    {
        turned = turned || (args->moves_read[folder->last + at].slot != wanted[at]);
    }
    return turned;
}

int r2d_skeleton_slot_order_needed(const R2dSkeletonSlotOrderCfg *args)
{
    unsigned int made[REDDO2D_SLOTS];
    order_whole_shown(args, made);
    *args->folders_count_out = 0u;
    for (OrderFolder folder = order_folder_next(args, 0u); folder.folder != 0u;
         folder = order_folder_next(args, folder.next))
    {
        unsigned long long bits[R2D_SKELETON_SLOT_ORDER_WORDS];
        unsigned int wanted[REDDO2D_SLOTS];
        order_folder_bits(args, &folder, bits);
        const unsigned int slots = order_picked(args->order_read, args->slots, bits, wanted);
        // a folder in the folder of a press has its slots alone, and the folder of the press takes its key apart
        int inside = args->keying != R2D_SKELETON_SLOT_ORDER_FOLDER;
        int same = !inside;
        for (unsigned int word = 0u; !inside && same && (word < R2D_SKELETON_SLOT_ORDER_WORDS); word += 1u)
        {
            same = (bits[word] & ~args->bits_read[word]) == 0ULL;
        }
        inside = inside || (same && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bits, .other = args->bits_read,
                                                .bytes = EMBED_SIZEOF(bits)) != 0));
        if (folder.shows && (slots == folder.slots))
        {
            order_put(made, args->slots, bits, wanted);
            if (inside && (*args->folders_count_out < REDDO2D_SLOTS) && order_folder_turned(args, &folder, wanted))
            {
                args->folders_out[*args->folders_count_out] = folder.folder;
                *args->folders_count_out += 1u;
            }
        }
    }
    // where the keys of the folders give the whole order, the draw order needs no key
    const int short_of = EMBED_CALL(memor.cmp, MemoriaCfg, .src = made, .other = args->order_read,
                                    .bytes = (embed_word)args->slots * EMBED_SIZEOF(made[0])) != 0;
    return (args->keying == R2D_SKELETON_SLOT_ORDER_WHOLE) ||
           ((args->keying == R2D_SKELETON_SLOT_ORDER_NEEDED) && (short_of || (*args->folders_count_out == 0u)));
}

unsigned int r2d_skeleton_slot_order_folder(const R2dSkeletonSlotOrderCfg *args)
{
    if (args->folder == 0u)
    {
        return order_picked(args->order_read, args->slots, args->bits_read, args->slots_out);
    }
    for (OrderFolder folder = order_folder_next(args, 0u); folder.folder != 0u;
         folder = order_folder_next(args, folder.next))
    {
        if (folder.folder == args->folder)
        {
            unsigned long long bits[R2D_SKELETON_SLOT_ORDER_WORDS];
            order_folder_bits(args, &folder, bits);
            return order_picked(args->order_read, args->slots, bits, args->slots_out);
        }
    }
    return 0u;
}

int r2d_skeleton_slot_order_joined(const R2dSkeletonSlotOrderCfg *args)
{
    unsigned int own[REDDO2D_SLOTS];
    unsigned int wanted[REDDO2D_SLOTS];
    const unsigned int count = order_picked(args->order_out, args->slots, args->bits_read, own);
    const unsigned int found = order_picked(args->order_read, args->slots, args->bits_read, wanted);
    if ((found != count) || (count == 0u) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = own, .other = wanted,
                    .bytes = (embed_word)count * EMBED_SIZEOF(own[0])) == 0))
    {
        return 0;
    }
    order_put(args->order_out, args->slots, args->bits_read, wanted);
    return 1;
}

int r2d_skeleton_slot_order_keyed(const R2dSkeletonSlotOrderCfg *args)
{
    int keyed = 0;
    for (OrderFolder folder = order_folder_next(args, 0u); !keyed && (folder.folder != 0u);
         folder = order_folder_next(args, folder.next))
    {
        unsigned long long bits[R2D_SKELETON_SLOT_ORDER_WORDS];
        order_folder_bits(args, &folder, bits);
        keyed = folder.stands && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bits, .other = args->bits_read,
                                             .bytes = EMBED_SIZEOF(bits)) == 0);
    }
    return keyed;
}

int r2d_skeleton_slot_order_moved(const R2dSkeletonSlotOrderCfg *args)
{
    unsigned int *const order = args->order_out;
    unsigned int from = 0u;
    while ((from < args->slots) && (order[from] != args->slot))
    {
        from += 1u;
    }
    const unsigned int run = args->count;
    if ((run == 0u) || (run > args->slots) || (from > (args->slots - run)) || (args->place > (args->slots - run)) ||
        (from == args->place))
    {
        return 0;
    }
    unsigned int taken[REDDO2D_SLOTS];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = taken, .src = &order[from],
               .bytes = (embed_word)run * EMBED_SIZEOF(taken[0]));
    // the slots between the two places go over to the other side of the run
    if (args->place < from)
    {
        EMBED_CALL(memor.move_up, MemoriaCfg, .dst = &order[args->place + run], .src = &order[args->place],
                   .bytes = (embed_word)(from - args->place) * EMBED_SIZEOF(taken[0]));
    }
    else
    {
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &order[from], .src = &order[from + run],
                   .bytes = (embed_word)(args->place - from) * EMBED_SIZEOF(taken[0]));
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &order[args->place], .src = taken,
               .bytes = (embed_word)run * EMBED_SIZEOF(taken[0]));
    return 1;
}

int r2d_skeleton_slot_order_renumbered(const R2dSkeletonSlotOrderCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    int moved = 0;
    for (unsigned int slot = 0u; slot < args->slots; slot += 1u)
    {
        const char *const name = args->names_read[slot];
        const int stays =
            (slot < skeleton->count.slots) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->slots[slot].name,
                                                         .other = name, .cap = REDDO2D_CHAIN_BYTES);
        const unsigned int found =
            stays ? REDDO2D_NONE
                  : EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .name = name,
                               .scopes = REDDO2D_SCOPE_BIT(REDDO2D_SCOPE_CHAIN));
        const int renumbered = (found != REDDO2D_NONE) && (REDDO2D_SKELETON_KIND(found) == REDDO2D_SKELETON_SLOT);
        args->order_out[slot] = renumbered ? REDDO2D_SKELETON_INDEX(found) : slot;
        moved = moved || renumbered;
    }
    return moved;
}
