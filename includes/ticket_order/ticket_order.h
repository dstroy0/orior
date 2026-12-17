// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ticket_order.h: the tests of a ticket ring of embedded_types whose one consumer pops in ticket order. A producer
// takes a ticket, waits for the room of its place, then grants and pushes it. The consumer waits for the push of each
// ticket in turn, pops it and releases its place. A producer that must know its ticket ended waits for that release.
//
// The impero program, its window and the tessera daemon each run rings of this kind. Each reads the stamps of its
// rings through these calls alone.
//
// The ring's proofs need each live ticket within one lap of the ring. The room test keeps them there: a ticket's place
// is ready only on the first lap, or once the ticket one lap before it released.
#ifndef TICKET_ORDER_H
#define TICKET_ORDER_H
#include "embed_ticket_ring.h"

// The epoch that a stamp carries: the clock in steps of about a second, in the sixteen bits of the stamp
EMBED_INLINE embed_u16 ticket_order_epoch(void)
{
    // Explicit cast keeps the low sixteen bits of the steps of the clock
    return (embed_u16)(embed_clock_ns() >> 30u);
}

// The stamp in the place of the ticket `ticket` of `ring`, read at the width of the place's word
EMBED_INLINE embed_word ticket_order_stamp(const EmbedTicketRing *ring, embed_u32 ticket)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                      .word =
                          &EMBED_CALL(embed_ticket_ring_slot, EmbedTicketRingSlotCfg, ring, (embed_word)ticket)->stamp);
}

// Whether the place of the ticket `ticket` carries that ticket, with its push landed and no pop yet. Its stamp, with
// the flag bits clear, goes into `stamp_out`. The consumer tests this before it pops the next ticket in order
EMBED_INLINE int ticket_order_pushed(const EmbedTicketRing *ring, embed_u32 ticket, embed_word *stamp_out)
{
    const embed_word current = ticket_order_stamp(ring, ticket);
    *stamp_out = EMBED_CALL(embed_ticket_fields_of_stamp, EmbedTicketFieldsOfStampCfg, current);
    return (EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, current) == ticket) &&
           ((current & EMBED_TICKET_PUSHED_BIT) != 0u) && ((current & EMBED_TICKET_POPPED_BIT) == 0u);
}

// Whether the place of the ticket `ticket` is ready for its grant. That is a zero word on the first lap of the ring,
// else the released word of the ticket one lap before. The consumer waits for the push of each ticket in turn, and so
// the producer grants each ticket that it takes, in its own place
EMBED_INLINE int ticket_order_room(const EmbedTicketRing *ring, embed_u32 ticket)
{
    const embed_word current = ticket_order_stamp(ring, ticket);
    // Explicit cast narrows the place count, at max 2^31, to the width of the ticket
    const embed_u32 lap = (embed_u32)(ring->mask + 1u);
    return ((current == 0u) && (ticket < lap)) ||
           (((current & EMBED_TICKET_RELEASED_BIT) != 0u) &&
            (EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, current) == ticket - lap));
}

// Whether the consumer ended the ticket `ticket`: its place released, or given to a later ticket after its release.
// The place lies in the ring's own memory. A waiter that reads it thus reads nothing that the producer gave
EMBED_INLINE int ticket_order_done(const EmbedTicketRing *ring, embed_u32 ticket)
{
    const embed_word current = ticket_order_stamp(ring, ticket);
    return (EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, current) != ticket) ||
           ((current & EMBED_TICKET_RELEASED_BIT) != 0u);
}

#endif
