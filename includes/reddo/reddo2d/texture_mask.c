// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// texture_mask.c: the masks of the images that meshes show. A linear filter reads the pixels whose middle is less than
// one pixel from the sample along each axis. Thus the pixel `at` belongs to the samples from `at - 0.5` to `at + 1.5`.
// For each row of pixels, the part of a triangle in that band has one run of samples, and one run of pixels
#include "texture_mask.h"

#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

// the places of a triangle in pixels stay below this far from the image, and thus inside an int
#define MASK_FAR 1048576.0f

unsigned int texture_mask_first(const Reddo2dTextureTriangle *triangles, unsigned int count, unsigned int image)
{
    unsigned int low = 0u;
    unsigned int high = count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int before = triangles[middle].image < image;
        low = before ? (middle + 1u) : low;
        high = before ? high : middle;
    }
    return low;
}

// The samples of the triangle `points` whose row is from `top` to `foot`, as the least and the most place across into
// `run`. 1, or 0 for a triangle with no such sample
static int mask_run(const float *points, float top, float foot, float *run)
{
    run[0] = MASK_FAR;
    run[1] = -MASK_FAR;
    for (unsigned int side = 0u; side < 3u; side += 1u)
    {
        const float *const from = points + (2u * side);
        const float *const to = points + (2u * ((side + 1u) % 3u));
        const float high = arith_max_f32(arith_min_f32(from[1], to[1]), top);
        const float low = arith_min_f32(arith_max_f32(from[1], to[1]), foot);
        const float tall = to[1] - from[1];
        const int level = tall == 0.0f;
        if (high > low)
        {
            continue;
        }
        const float slope = level ? 0.0f : ((to[0] - from[0]) / tall);
        const float one = level ? from[0] : (from[0] + ((high - from[1]) * slope));
        const float other = level ? to[0] : (from[0] + ((low - from[1]) * slope));
        run[0] = arith_min_f32(run[0], arith_min_f32(one, other));
        run[1] = arith_max_f32(run[1], arith_max_f32(one, other));
    }
    return run[0] <= run[1];
}

// the place `value` on an axis of `side` pixels, in pixels from `start`
static float mask_place(float value, unsigned int side, unsigned int start)
{
    // a side is REDDO2D_PNG_SIDE at most, which a float holds whole
    const float place = (value * (float)side) - (float)start;
    return arith_min_f32(arith_max_f32(place, -MASK_FAR), MASK_FAR);
}

// the row or the column of pixels that a place of samples reaches, from 0 to `most`
static unsigned int mask_pixel(float place, unsigned int most)
{
    // the place is from 0 to a side after the two bounds
    return (unsigned int)arith_min_f32(arith_max_f32(place, 0.0f), (float)most);
}

void texture_mask_drawn(const Reddo2dTextureImage *image, const Reddo2dTextureTriangle *triangles, unsigned int count,
                        embed_u64 *bits)
{
    const unsigned int words = PACK_GROUND_WORDS(image->trim_width);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bits, .val = 0u,
               .bytes = (embed_word)words * image->trim_height * EMBED_SIZEOF(embed_u64));
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        float points[6];
        for (unsigned int corner = 0u; corner < 3u; corner += 1u)
        {
            points[2u * corner] = mask_place(triangles[at].points[2u * corner], image->width, image->left);
            points[(2u * corner) + 1u] =
                mask_place(triangles[at].points[(2u * corner) + 1u], image->height, image->top);
        }
        const float high = arith_min_f32(points[1], arith_min_f32(points[3], points[5]));
        const float low = arith_max_f32(points[1], arith_max_f32(points[3], points[5]));
        // the first row is past `high - 1.5`, and the row after the last is at `low + 0.5` or past it
        const unsigned int end = mask_pixel(arith_ceil_f32(low + 0.5f), image->trim_height);
        for (unsigned int row = mask_pixel(arith_floor_f32(high - 1.5f) + 1.0f, image->trim_height); row < end;
             row += 1u)
        {
            float run[2];
            if (!mask_run(points, (float)row - 0.5f, (float)row + 1.5f, run))
            {
                continue;
            }
            const unsigned int from = mask_pixel(arith_floor_f32(run[0] - 1.5f) + 1.0f, image->trim_width);
            const unsigned int to = mask_pixel(arith_ceil_f32(run[1] + 0.5f), image->trim_width);
            if (from < to)
            {
                EMBED_CALL(reddo2d_pack_ground.filled, PackGroundCfg, .bits = bits + ((embed_word)row * words),
                           .from = from, .to = to);
            }
        }
    }
}

void texture_mask_turned(const PackMask *mask, embed_u64 *bits)
{
    const unsigned int from_words = PACK_GROUND_WORDS(mask->width);
    const unsigned int words = PACK_GROUND_WORDS(mask->height);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = bits, .val = 0u,
               .bytes = (embed_word)words * mask->width * EMBED_SIZEOF(embed_u64));
    for (unsigned int row = 0u; row < mask->height; row += 1u)
    {
        for (unsigned int word = 0u; word < from_words; word += 1u)
        {
            embed_u64 left = mask->bits[((embed_word)row * from_words) + word];
            while (left != 0ULL)
            {
                // the place of the lowest bit is below 64
                const unsigned int at = (word * PACK_GROUND_BITS) + (unsigned int)__builtin_ctzll(left);
                const embed_word down = mask->width - 1u - at;
                bits[(down * words) + (row / PACK_GROUND_BITS)] |= 1ULL << (row % PACK_GROUND_BITS);
                left &= left - 1ULL;
            }
        }
    }
}
