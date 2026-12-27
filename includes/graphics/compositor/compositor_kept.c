// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_kept.c: the light of a lamp over a tile, kept from one compose to the next. A retained layer keeps the
// pixels of its tiles, and a lamp keeps its light in the same way. A place for each lamp of a tile names a light tile
// of the pool. The digest at the place tells whether the light is still that of the lamp.
//
// A lamp takes a light tile only at the second draw with the same digest. Thus a tile that draws once and a light that
// changes at each draw take none. Where each light tile is in use, the lamp lights the tile straight, with the same
// pixels.
//
// Several workers of one compose call this at once. One worker makes a tile whole, and thus it alone reads and writes
// the places of that tile. The light tiles go from place to place by a compare and swap of one word. A light tile that
// this compose read keeps its place to the end of the compose
#include "compositor_internal.h"

// the primes of the 64-bit round of xxHash, and the bits of its turn
#define KEPT_PRIME_ONE 0x9e3779b185ebca87ULL
#define KEPT_PRIME_TWO 0xc2b2ae3d27d4eb4fULL
#define KEPT_TURN 31u

// the light tiles that a lamp asks before it lights the tile straight
#define KEPT_ASKS 8u

EMBED_INLINE embed_u64 kept_round(embed_u64 lane, embed_u64 word)
{
    const embed_u64 mixed = lane + (word * KEPT_PRIME_TWO);
    return ((mixed << KEPT_TURN) | (mixed >> (64u - KEPT_TURN))) * KEPT_PRIME_ONE;
}

embed_u64 compositor_kept_digest(const CompositorDigestCfg *args)
{
    // Explicit cast reads the fields and the floats of the caller as bytes
    const unsigned char *const bytes = (const unsigned char *)args->bytes;
    embed_u64 lane[4] = {args->seed, args->seed ^ KEPT_PRIME_ONE, args->seed ^ KEPT_PRIME_TWO, ~args->seed};
    embed_u64 at = 0ULL;
    for (; (at + EMBED_SIZEOF(lane)) <= args->count; at += EMBED_SIZEOF(lane))
    {
        embed_u64 word[4];
        __builtin_memcpy(word, bytes + at, EMBED_SIZEOF(word));
        for (embed_u32 one = 0u; one < 4u; one += 1u)
        {
            lane[one] = kept_round(lane[one], word[one]);
        }
    }
    embed_u64 rest[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    __builtin_memcpy(rest, bytes + at, args->count - at);
    embed_u64 digest = args->count;
    for (embed_u32 one = 0u; one < 4u; one += 1u)
    {
        digest = kept_round(digest, kept_round(lane[one], rest[one]));
    }
    return digest ^ (digest >> 32u);
}

embed_u32 compositor_kept_place(const Compositor *compositor, const CompositorSurface *surface,
                                const CompositorRect *rect, embed_u32 layer)
{
    // the surface is one of the table, and a tile lies inside its surface. Thus no term is negative
    const embed_u32 index = (embed_u32)(surface - compositor->surface);
    const embed_u32 cell = (((embed_u32)rect->y >> COMPOSITOR_TILE_SHIFT) * surface->columns) +
                           ((embed_u32)rect->x >> COMPOSITOR_TILE_SHIFT);
    return ((((index * compositor->light_cells) + cell) * COMPOSITOR_LAYERS) + layer) * COMPOSITOR_KEPT_LAMPS;
}

// the word of a light tile that the compose `stamp` read for `place`, a place plus 1, or 0 for none
EMBED_INLINE embed_u64 kept_use(embed_u32 stamp, embed_u32 place)
{
    return ((embed_u64)stamp << 32u) | place;
}

float *compositor_kept_light(const CompositorKeptCfg *args)
{
    Compositor *const compositor = args->compositor;
    CompositorLightPlace *const place = &compositor->light_place[args->place];
    const embed_u32 stamp = compositor->stamp;
    const embed_u64 mine = kept_use(stamp, args->place + 1u);
    const int same = place->digest == args->digest;
    *args->empty_out = 0;
    if (place->tile != 0u)
    {
        // The light tile stays with the place where its word still names the place. A light that changed frees it
        embed_atomic_u64 *const use = &compositor->light_tile[place->tile - 1u].use;
        embed_u64 seen = EMBED_ATOMIC_LOAD(use);
        // the low half of the word is the place
        const int serves = (embed_u32)seen == (args->place + 1u);
        const int stays = serves && EMBED_ATOMIC_CAS_64(use, &seen, same ? mine : kept_use(stamp, 0u));
        place->tile = (stays && same) ? place->tile : 0u;
    }
    if (!same)
    {
        place->digest = args->digest;
        return EMBED_NULL;
    }
    if (place->tile == 0u)
    {
        // The next light tile in turn that no place uses, or whose place this compose and the compose before it did not
        // draw
        for (embed_u32 ask = 0u; (ask < KEPT_ASKS) && (place->tile == 0u); ask += 1u)
        {
            const embed_u32 next = EMBED_ATOMIC_ADD_32(&compositor->light_next, 1u) % compositor->limits.light_tiles;
            embed_atomic_u64 *const use = &compositor->light_tile[next].use;
            embed_u64 seen = EMBED_ATOMIC_LOAD(use);
            // the low half of the word is the place, and the high half is the stamp
            const int idle = ((embed_u32)seen == 0u) || ((stamp - (embed_u32)(seen >> 32u)) > 1u);
            if (idle && EMBED_ATOMIC_CAS_64(use, &seen, mine))
            {
                place->tile = next + 1u;
                *args->empty_out = 1;
            }
        }
        if (place->tile == 0u)
        {
            return EMBED_NULL;
        }
    }
    const embed_u32 kept = place->tile - 1u;
    float *const light = compositor->light_pool + ((embed_u64)kept * COMPOSITOR_KEPT_FLOATS);
    if (*args->empty_out)
    {
        __builtin_memset(light, 0, COMPOSITOR_KEPT_FLOATS * EMBED_SIZEOF(float));
    }
    return light;
}
