// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../includes/platform/platform.h"
#include "answer_key.h"

#include "track.h"

#include "memoria_operor/memoria_operor.h"

typedef struct
{
    long long identity;
    int place[4];
} AnswerKeyNode;

long node_index_of(const AnswerKey *key, long long identity)
{
    unsigned int low = 0u;
    unsigned int high = key->node_count;
    while (low < high)
    {
        const unsigned int middle = low + (high - low) / 2u;
        if (key->node_identity[middle] < identity)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < key->node_count) && (key->node_identity[low] == identity)) ? (long)low : -1L;
}

static int answer_key_order(const void *left, const void *right)
{
    const long long one = ((const AnswerKeyNode *)left)->identity;
    const long long other = ((const AnswerKeyNode *)right)->identity;
    return (one > other) - (one < other);
}

int answer_key_build(const AnswerKeyTruth *truth, AnswerKey *key)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .bytes = EMBED_SIZEOF(*key), .val = 0);
    const unsigned long long identity_limit = 0x7FFFFFFFFFFFFFFFULL;
    int ok = (truth->nodes < 0xFFFFFFFFULL) && (truth->edges < 0xFFFFFFFFULL);
    AnswerKeyNode *const nodes =
        ok ? (AnswerKeyNode *)platform_cell_taken(((embed_word)truth->nodes + 1u) * EMBED_SIZEOF(AnswerKeyNode),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
           : EMBED_NULL;
    ok = ok && (nodes != EMBED_NULL);
    for (unsigned long long node = 0ULL; ok && (node < truth->nodes); node += 1ULL)
    {
        ok = (truth->node_identity[node] <= identity_limit);
        nodes[node].identity = (long long)truth->node_identity[node];
        for (unsigned int axis = 0u; ok && (axis < 4u); axis += 1u)
        {
            const long long place = truth->node_place[(node * 4ULL) + axis];
            ok = (place >= 0LL) && (place <= 0x7FFFFFFFLL);
            nodes[node].place[axis] = (int)place;
        }
    }
    if (ok)
    {
        {
            // the sort of MMgr, a merge through a temporary cell of every element
            void *const sort_scratch =
                platform_cell_taken((unsigned long long)((embed_word)truth->nodes) * (EMBED_SIZEOF(AnswerKeyNode)),
                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            if (sort_scratch == EMBED_NULL)
            {
                platform_terminal_write(1, "the pool refused the cell of a sort\n", 36ULL);
                platform_process_ended(1);
            }
            (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = nodes, .bytes = EMBED_SIZEOF(AnswerKeyNode),
                             .scratch = sort_scratch, .count = (embed_word)truth->nodes, .order = answer_key_order);
            platform_cell_released(sort_scratch, platform_place_g_program_owner);
        }
    }
    for (unsigned long long node = 1ULL; ok && (node < truth->nodes); node += 1ULL)
    {
        ok = (nodes[node - 1ULL].identity != nodes[node].identity);
    }
    key->node_count = ok ? (unsigned int)truth->nodes : 0u;
    key->edge_count = ok ? (unsigned int)truth->edges : 0u;
    // The key lasts past this call until release_answer_key. No call below the caller holds that life: the persistent
    // tier
    key->node_identity =
        ok ? (long long *)platform_cell_taken(((embed_word)key->node_count + 1u) * EMBED_SIZEOF(long long),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    key->node_coordinates = ok ? (int *)platform_cell_taken(((embed_word)key->node_count + 1u) * 4u * EMBED_SIZEOF(int),
                                                            platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
                               : EMBED_NULL;
    key->edge_ends =
        ok ? (long long *)platform_cell_taken(((embed_word)key->edge_count + 1u) * 2u * EMBED_SIZEOF(long long),
                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
           : EMBED_NULL;
    ok = ok && (key->node_identity != EMBED_NULL) && (key->node_coordinates != EMBED_NULL) &&
         (key->edge_ends != EMBED_NULL);
    for (unsigned int node = 0u; ok && (node < key->node_count); node += 1u)
    {
        key->node_identity[node] = nodes[node].identity;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &key->node_coordinates[(embed_word)node * 4u],
                   .src = nodes[node].place, .bytes = EMBED_SIZEOF(nodes[node].place));
    }
    for (embed_word end = 0u; ok && (end < (embed_word)key->edge_count * 2u); end += 1u)
    {
        ok = (truth->edge_ends[end] <= identity_limit);
        key->edge_ends[end] = (long long)truth->edge_ends[end];
    }
    platform_cell_released(nodes, platform_place_g_program_owner);
    if (ok == 0)
    {
        release_answer_key(key);
    }
    return ok;
}

void release_answer_key(AnswerKey *key)
{
    platform_cell_released(key->node_identity, platform_place_g_program_owner);
    platform_cell_released(key->node_coordinates, platform_place_g_program_owner);
    platform_cell_released(key->edge_ends, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = key, .bytes = EMBED_SIZEOF(*key), .val = 0);
}
