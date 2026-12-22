// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_kept.c: the light of a lamp over a tile, kept from one compose to the next. A retained layer keeps the
// pixels of its tiles, and a lamp keeps its light in the same way. A place for each lamp of a tile names a light tile
// of the pool. The digest at the place tells whether the light is still that of the lamp.
//
// A lamp takes a light tile only at the second draw with the same digest. Thus a tile that draws once and a light that
// changes at each draw take none. Where each light tile is in use, the lamp lights the tile straight, with the same
// pixels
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
    for (; (at + sizeof(lane)) <= args->count; at += sizeof(lane))
    {
        embed_u64 word[4];
        __builtin_memcpy(word, bytes + at, sizeof(word));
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

float *compositor_kept_light(const CompositorKeptCfg *args)
{
    Compositor *const compositor = args->compositor;
    CompositorLightPlace *const place = &compositor->light_place[args->place];
    *args->empty_out = 0;
    if (place->digest != args->digest)
    {
        if (place->tile != 0u)
        {
            compositor->light_tile[place->tile - 1u].place = 0u;
        }
        *place = (CompositorLightPlace){.digest = args->digest, .tile = 0u};
        return NULL;
    }
    if (place->tile == 0u)
    {
        // The next light tile in turn that no place uses, or whose place this compose and the compose before it did not
        // draw
        for (embed_u32 ask = 0u; (ask < KEPT_ASKS) && (place->tile == 0u); ask += 1u)
        {
            const embed_u32 next = compositor->light_next;
            CompositorLightTile *const tile = &compositor->light_tile[next];
            compositor->light_next = (next + 1u) % compositor->limits.light_tiles;
            if ((tile->place != 0u) && ((compositor->stamp - tile->stamp) <= 1u))
            {
                continue;
            }
            if (tile->place != 0u)
            {
                compositor->light_place[tile->place - 1u].tile = 0u;
            }
            tile->place = args->place + 1u;
            place->tile = next + 1u;
            *args->empty_out = 1;
        }
        if (place->tile == 0u)
        {
            return NULL;
        }
    }
    const embed_u32 kept = place->tile - 1u;
    compositor->light_tile[kept].stamp = compositor->stamp;
    float *const light = compositor->light_pool + ((embed_u64)kept * COMPOSITOR_KEPT_FLOATS);
    if (*args->empty_out)
    {
        __builtin_memset(light, 0, COMPOSITOR_KEPT_FLOATS * sizeof(float));
    }
    return light;
}
