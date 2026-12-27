// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// deflate_parts.c: the parts of an input, each on a thread of the encoder. A part goes into the output at the bound of
// the parts before it, and then down to the end of the one before it
#include "../../platform/platform.h"
#include "../zip/zip.h"
#include "deflate_internal.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"

// The parts of an input as its workers share them. First come the request, the codes of the lengths and the distances,
// and the count of the parts. Then come the next part to take, and the count of the parts that went into the output.
// Last come the bytes and the Adler-32 of each part
typedef struct
{
    const DeflateRequest *request;
    const DeflateCodes *codes;
    unsigned long long count;
    embed_atomic_u64 next;
    embed_atomic_u64 done;
    embed_u32 sizes[DEFLATE_PARTS_CEILING];
    embed_u32 adlers[DEFLATE_PARTS_CEILING];
} DeflateParts;

// the places of a chain that a find reads at each level. A quarter of them is one place at least
static const unsigned int s_level_places[DEFLATE_LEVEL_MOST + 1u] = {64u, 4u,  8u,   16u,  24u,
                                                                     32u, 64u, 128u, 512u, 2048u};

// The blocks of the input of the matcher from `from` to its end, into the writer. A part that is not the last ends with
// an empty stored block, which ends on a whole byte
static void deflate_part_blocks(DeflateWriter *writer, DeflateMatcher *matcher, unsigned long long from,
                                const DeflateCodes *codes, DeflateRoom *room, unsigned int last)
{
    unsigned long long at = from;
    int whole = 0;
    deflate_primed(matcher, from);
    while (!whole && (writer->overflow == 0))
    {
        const unsigned long long start = at;
        const unsigned long long count = deflate_parse_part(matcher, &at, room->tokens, DEFLATE_BLOCK_TOKENS);
        const EngineBytesRequest block = {.in = matcher->in + start, .in_bytes = at - start};
        whole = at == matcher->in_bytes;
        const DeflateTokens parses[2] = {{room->tokens, count}, deflate_rejoined(matcher, start, room->tokens, count)};
        deflate_block_written(writer, parses, &block, codes, room, whole ? last : 0u);
    }
    if (last == 0u)
    {
        deflate_write_stored(writer, matcher->in, 0ULL, 0u);
    }
    deflate_align(writer);
}

// The part `item` of the input, at the bound of the parts before it in the output. The window before the part comes
// first in the room, and then the part. A part whose blocks pass its own bound goes in stored, and so does each part
// of the level DEFLATE_LEVEL_STORED
static void deflate_part_written(DeflateParts *parts, unsigned long long item, DeflateRoom *room)
{
    const DeflateRequest *const request = parts->request;
    const unsigned long long from = item * DEFLATE_PART_BYTES;
    const unsigned long long rest = request->in_bytes - from;
    const unsigned long long bytes = (rest < DEFLATE_PART_BYTES) ? rest : DEFLATE_PART_BYTES;
    // a part is longer than a window, and each part but the first thus has a whole window before it
    const unsigned long long held = (item == 0ULL) ? 0ULL : DEFLATE_WINDOW;
    const unsigned int last = (bytes == rest) ? 1u : 0u;
    unsigned char *const out = request->out + ((item == 0ULL) ? 0ULL : deflate_raw_bound(from));
    const unsigned long long bound = deflate_raw_bound(bytes);
    const int stored = request->level == DEFLATE_LEVEL_STORED;
    unsigned int key_bits = 1u;
    while (((1ULL << key_bits) < request->in_bytes) && ((1ULL << key_bits) < DEFLATE_KEYS))
    {
        key_bits += 1u;
    }
    // the room of the caller of the encoder comes after the room of the encoder
    request->filled(request->context, room + 1, from - held, held + bytes, room->in);
    // the parse reads no link of a chain before it writes it
    EMBED_CALL(memor.set, MemoriaCfg, .dst = room->heads, .bytes = EMBED_SIZEOF(embed_u32) << key_bits, .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = room->shorts, .bytes = EMBED_SIZEOF(room->shorts), .val = 0);
    // each member with no value here starts at 0
    DeflateMatcher matcher = {.in = room->in,
                              .in_bytes = held + bytes,
                              .heads = room->heads,
                              .chain = room->chain,
                              .shorts = room->shorts,
                              .key_bits = key_bits,
                              .places = s_level_places[stored ? 0u : request->level]};
    DeflateWriter writer = {out, bound, 0ULL, 0ULL, 0u, 0};
    if (!stored)
    {
        deflate_part_blocks(&writer, &matcher, held, parts->codes, room, last);
    }
    if (stored || (writer.overflow != 0))
    {
        writer = (DeflateWriter){out, bound, 0ULL, 0ULL, 0u, 0};
        deflate_write_stored(&writer, room->in + held, bytes, last);
    }
    // the bound of a part and an Adler-32 each fit 32 bits
    parts->sizes[item] = (embed_u32)writer.written;
    parts->adlers[item] = (embed_u32)zip_adler32(room->in + held, bytes);
}

// 1 added to a count that the workers share, and the count before it as the answer
static unsigned long long deflate_one_added(embed_atomic_u64 *count)
{
    return EMBED_CALL(embed_atomic_u64_table.fetch_add, EmbedAtomicU64FetchAddCfg, .word = count, .value = 1ULL);
}

// A worker of the encoder: one room for all of its parts, taken before the first and given back after the last. The
// room fits the region of the temporary tier that the worker's thread has. A worker with no room leaves its parts to
// the others
static int deflate_worker_ran(void *context, unsigned long long worker)
{
    (void)worker;
    // Explicit cast reads the context as the parts that the call shares
    DeflateParts *const parts = (DeflateParts *)context;
    DeflateRoom *const room =
        (DeflateRoom *)platform_cell_taken(EMBED_SIZEOF(DeflateRoom) + parts->request->room_bytes,
                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (room == EMBED_NULL)
    {
        return 1;
    }
    deflate_fixed_trees(&room->trees[2]);
    for (unsigned long long item = deflate_one_added(&parts->next); item < parts->count;
         item = deflate_one_added(&parts->next))
    {
        deflate_part_written(parts, item, room);
        (void)deflate_one_added(&parts->done);
    }
    platform_cell_released(room, platform_place_g_program_owner);
    return 1;
}

long long deflate_raw_encode(const DeflateRequest *request)
{
    if ((request->in_bytes > DEFLATE_INPUT_CEILING) || (request->level > DEFLATE_LEVEL_STORED) ||
        (request->out_capacity < deflate_raw_bound(request->in_bytes)))
    {
        return ENGINE_BYTES_ERROR;
    }
    DeflateCodes codes;
    deflate_codes_filled(&codes);
    const unsigned long long whole = (request->in_bytes + DEFLATE_PART_BYTES - 1ULL) / DEFLATE_PART_BYTES;
    DeflateParts parts = {.request = request, .codes = &codes, .count = (whole == 0ULL) ? 1ULL : whole};
    const unsigned int processors = platform_processors();
    const unsigned long long most = (processors < DEFLATE_WORKERS) ? processors : DEFLATE_WORKERS;
    const unsigned long long workers = (parts.count < most) ? parts.count : most;
    (void)platform_each(workers, workers, deflate_worker_ran, &parts);
    // a part stays where no worker had a room
    if (EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &parts.done) != parts.count)
    {
        return ENGINE_BYTES_ERROR;
    }
    // each part goes down to the end of the one before it
    unsigned long long written = parts.sizes[0];
    unsigned long long adler = parts.adlers[0];
    for (unsigned long long item = 1ULL; item < parts.count; item += 1ULL)
    {
        const unsigned long long from = item * DEFLATE_PART_BYTES;
        const unsigned long long rest = request->in_bytes - from;
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = request->out + written,
                   .src = request->out + deflate_raw_bound(from), .bytes = parts.sizes[item]);
        written += parts.sizes[item];
        adler =
            zip_adler32_combined(adler, parts.adlers[item], (rest < DEFLATE_PART_BYTES) ? rest : DEFLATE_PART_BYTES);
    }
    // an Adler-32 is 32 bits
    *request->adler_out = (unsigned int)adler;
    // the written count is at max the caller's capacity, a size in memory, and fits a long long
    return (long long)written;
}
