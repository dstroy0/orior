// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_work.cpp: the counters, the published work and the ticket ring of the shares
#include "miner_internal.h"

MinerContext g_miner;

embed_u64 miner_counter_read(const embed_atomic_u64 *word)
{
    return EMBED_CALL(embed_atomic_u64_load, EmbedAtomicU64LoadCfg, .word = word);
}

embed_u64 miner_counter_added(embed_atomic_u64 *word, embed_u64 value)
{
    return EMBED_CALL(embed_atomic_u64_fetch_add, EmbedAtomicU64FetchAddCfg, .word = word, .value = value);
}

void miner_counter_set(embed_atomic_u64 *word, embed_u64 value)
{
    EMBED_CALL(embed_atomic_u64_store, EmbedAtomicU64StoreCfg, .word = word, .value = value);
}

void miner_work_begun(void)
{
    g_miner.work.record[0].extranonce2_size = 4u;
    g_miner.work.record[0].difficulty = 1.0;
    // Explicit cast carries the address of the record as the published word
    EMBED_CALL(embed_atomic_uptr_store, EmbedAtomicUptrStoreCfg, .word = &g_miner.work.published,
               .value = (embed_atomic_uptr_value)(embed_word)&g_miner.work.record[0]);
    EMBED_CALL(embed_ticket_ring_begin, EmbedTicketRingBeginCfg, .ring = &g_miner.shares.ring,
               .slots = g_miner.shares.slot, .shift = MINER_SHARE_SHIFT);
}

void miner_work_read(MinerWork *work, const void *address)
{
    // Explicit casts carry the worker's address as the pass's entry and the published word as the record
    const unsigned int place =
        EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, .set = &g_miner.work.turnstiles,
                   .address = (embed_atomic_uptr_value)(embed_word)address);
    const MinerWork *const published = (const MinerWork *)(embed_word)EMBED_CALL(
        embed_atomic_uptr_load, EmbedAtomicUptrLoadCfg, .word = &g_miner.work.published);
    *work = *published;
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, .set = &g_miner.work.turnstiles, .place = place);
}

MinerWork *miner_work_next(void)
{
    MinerWork *const next = &g_miner.work.record[1u - g_miner.work.at];
    *next = g_miner.work.record[g_miner.work.at];
    return next;
}

void miner_work_published(void)
{
    // Explicit cast carries the record's address as the published word
    EMBED_CALL(embed_atomic_uptr_store, EmbedAtomicUptrStoreCfg, .word = &g_miner.work.published,
               .value = (embed_atomic_uptr_value)(embed_word)&g_miner.work.record[1u - g_miner.work.at]);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, .set = &g_miner.work.turnstiles);
    g_miner.work.at = 1u - g_miner.work.at;
}

const MinerWork *miner_work_current(void)
{
    return &g_miner.work.record[g_miner.work.at];
}

/** @brief The epoch of a stamp, from the clock: it moves every 2^32 ns, far past the life of a share's stamp. */
static embed_word share_epoch(void)
{
    return (embed_word)(platform_clock_ns() >> 32u);
}

void miner_share_posted(const FoundShare *share, const void *address)
{
    const embed_word ticket = (embed_word)miner_counter_added(&g_miner.shares.ticket, 1u);
    const embed_word stamp =
        EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, .epoch = share_epoch(), .ticket = ticket);
    // Explicit cast carries the worker's address as the pass's entry
    const embed_atomic_uptr_value entry = (embed_atomic_uptr_value)(embed_word)address;
    embed_word found = 0u;
    while (!EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, .set = &g_miner.shares.turnstiles,
                       .address = entry, .ring = &g_miner.shares.ring, .stamp = stamp, .found_stamp = &found))
    {
        if (miner_counter_read(&g_miner.counters.running) == 0u)
        {
            return;
        }
        platform_paused(1u);
    }
    FoundShare *const held = &g_miner.shares.store[ticket & (MINER_SHARE_SLOTS - 1u)];
    *held = *share;
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, .set = &g_miner.shares.turnstiles,
                     .address = entry, .ring = &g_miner.shares.ring, .stamp = stamp, .job = held,
                     .found_stamp = &found);
}

bool miner_share_taken(embed_u64 taken, FoundShare *share)
{
    EmbedTicketRingSlot *const slot = &g_miner.shares.slot[taken & (MINER_SHARE_SLOTS - 1u)];
    const embed_word word = EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, .word = &slot->stamp);
    const embed_word ticket_mask = (embed_word)((((embed_word)1u) << EMBED_TICKET_BITS) - 1u);
    const embed_word flags = EMBED_CALL(embed_ticket_flags_of_stamp, EmbedTicketFlagsOfStampCfg, .stamp = word);
    const embed_word pushed = (embed_word)(EMBED_TICKET_PUSHED_BIT >> EMBED_TICKET_FLAG_SHIFT);
    const embed_word popped = (embed_word)(EMBED_TICKET_POPPED_BIT >> EMBED_TICKET_FLAG_SHIFT);
    if ((EMBED_CALL(embed_ticket_of_stamp, EmbedTicketOfStampCfg, .stamp = word) !=
         ((embed_word)taken & ticket_mask)) ||
        ((flags & pushed) == 0u) || ((flags & popped) != 0u))
    {
        return false;
    }
    const embed_word stamp = EMBED_CALL(embed_ticket_fields_of_stamp, EmbedTicketFieldsOfStampCfg, .stamp = word);
    void *job = EMBED_NULL;
    embed_word found = 0u;
    // Explicit cast carries the share's own slot as the pass's entry
    if (!EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, .set = &g_miner.shares.turnstiles,
                    .address = (embed_atomic_uptr_value)(embed_word)slot, .ring = &g_miner.shares.ring, .stamp = stamp,
                    .job = &job, .found_stamp = &found))
    {
        return false;
    }
    *share = *(const FoundShare *)job;
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, .set = &g_miner.shares.turnstiles,
                     .ring = &g_miner.shares.ring, .stamp = stamp, .found_stamp = &found);
    return true;
}
