// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// draw_order.c: the draw order of the slots at a key, and the moves of a key for an order. The slots that a key leaves
// out keep their order. Thus the longest run of slots that already go up in the order needs no move. The run comes from
// the last `slot` of the shortest front of each length, which a binary search finds
#include "draw_order.h"

void draw_order_made(const long long *places, unsigned int slots, unsigned int *order_out)
{
    unsigned int unmoved[REDDO2D_SLOTS];
    unsigned int unmoved_count = 0u;
    for (unsigned int at = 0u; at < slots; at += 1u)
    {
        order_out[at] = REDDO2D_NONE;
    }
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        const long long place = places[slot];
        if ((place >= 0) && (place < (long long)slots) && (order_out[place] == REDDO2D_NONE))
        {
            order_out[place] = slot;
        }
        else
        {
            unmoved[unmoved_count] = slot;
            unmoved_count += 1u;
        }
    }
    // each `slot` stands in one of the two lists, and thus each place left has a `slot`
    unsigned int next = 0u;
    for (unsigned int at = 0u; at < slots; at += 1u)
    {
        if (order_out[at] == REDDO2D_NONE)
        {
            order_out[at] = unmoved[next];
            next += 1u;
        }
    }
}

unsigned int draw_order_moves(const unsigned int *order, unsigned int slots, long long *places_out)
{
    // the last `slot` of the best run of each length, and the `slot` before each `slot` in its run
    unsigned int ends[REDDO2D_SLOTS];
    unsigned int before[REDDO2D_SLOTS];
    unsigned int longest = 0u;
    for (unsigned int place = 0u; place < slots; place += 1u)
    {
        const unsigned int slot = order[place];
        unsigned int low = 0u;
        unsigned int high = longest;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            const int less = ends[middle] < slot;
            low = less ? (middle + 1u) : low;
            high = less ? high : middle;
        }
        before[slot] = (low > 0u) ? ends[low - 1u] : REDDO2D_NONE;
        ends[low] = slot;
        longest = (low == longest) ? (longest + 1u) : longest;
        places_out[slot] = (long long)place;
    }
    unsigned int kept = (longest > 0u) ? ends[longest - 1u] : REDDO2D_NONE;
    while (kept != REDDO2D_NONE)
    {
        places_out[kept] = DRAW_ORDER_UNMOVED;
        kept = before[kept];
    }
    return slots - longest;
}

void draw_order_put(const Reddo2dSkeleton *skeleton, const unsigned int *order, const unsigned int *slots,
                    unsigned int count, VerbaLinea *out, unsigned int *lines)
{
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

int draw_order_whole(const unsigned int *order, unsigned int slots)
{
    unsigned long long seen[(REDDO2D_SLOTS + 63u) / 64u] = {0ULL};
    int whole = slots <= REDDO2D_SLOTS;
    for (unsigned int place = 0u; whole && (place < slots); place += 1u)
    {
        const unsigned int slot = order[place];
        const unsigned long long bit = 1ULL << (slot & 63u);
        whole = (slot < slots) && ((seen[slot >> 6u] & bit) == 0ULL);
        if (whole)
        {
            seen[slot >> 6u] |= bit;
        }
    }
    return whole;
}
