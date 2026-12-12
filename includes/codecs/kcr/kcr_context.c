// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_context.c: the tower path. It codes the lifted lattice subband by subband, the coarse floor first. Each
// coefficient takes a context of its coded neighbors and of its parent on the floor above. The context also reads the
// same place in the subbands of its floor that the coder coded before it
#include "kcr_internal.h"

// A floor of four axes has 15 subbands, and the last reads the 14 before it
#define KCR_SIBLINGS_MAX 14u
// A sibling's weight in the bucket's sum, as a parent's is 2. Of 1, 2, 4 and 8, 4 codes the sets measured shortest
// together; 8 takes a little more off the animation's tower and gives it back on HeLa and the drama
#define KCR_SIBLING_WEIGHT 4ULL

// One subband of one floor: the axes the floor splits, which of them are high, and where the subband starts
typedef struct
{
    unsigned long long origin[4];
    unsigned long long size[4];
    int parent_ok;
    unsigned long long parent_origin[4];
    unsigned long long parent_size[4];
    unsigned int class_at;
    // The subbands of the same floor coded before this one. At an edge or in noise the subbands of one place rise
    // together, and a decoder has these by the time it reaches this one
    unsigned int siblings;
    unsigned long long sibling_origin[KCR_SIBLINGS_MAX][4];
    unsigned long long sibling_size[KCR_SIBLINGS_MAX][4];
} KcrBand;

static unsigned int kcr_split_mask(const unsigned long long extent[4])
{
    unsigned int mask = 0u;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        if (extent[axis] >= 2ULL)
        {
            mask |= 1u << axis;
        }
    }
    return mask;
}

static void kcr_band_place(const unsigned long long extent[4], unsigned int split, unsigned int high,
                           unsigned long long origin[4], unsigned long long size[4])
{
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        const unsigned int bit = 1u << axis;
        if ((split & bit) == 0u)
        {
            origin[axis] = 0ULL;
            size[axis] = extent[axis];
        }
        else if ((high & bit) != 0u)
        {
            origin[axis] = (extent[axis] + 1ULL) / 2ULL;
            size[axis] = extent[axis] / 2ULL;
        }
        else
        {
            origin[axis] = 0ULL;
            size[axis] = (extent[axis] + 1ULL) / 2ULL;
        }
    }
}

// The orientation as the high axes among t, y and x; z joins t, since no lattice here has both
static unsigned int kcr_orient(unsigned int high)
{
    const unsigned int t = (((high & 1u) != 0u) || ((high & 2u) != 0u)) ? 4u : 0u;
    const unsigned int y = ((high & 4u) != 0u) ? 2u : 0u;
    const unsigned int x = ((high & 8u) != 0u) ? 1u : 0u;
    return t | y | x;
}

static void kcr_band_code(const KcrTower *tower, const KcrBand *band, int *values, const KcrContextSource *source,
                          KcrModel *model, KcrRange *range)
{
    const unsigned long long *stride = tower->stride;
    for (unsigned long long t = 0ULL; t < band->size[0]; t += 1ULL)
    {
        for (unsigned long long z = 0ULL; z < band->size[1]; z += 1ULL)
        {
            for (unsigned long long y = 0ULL; y < band->size[2]; y += 1ULL)
            {
                const unsigned long long row = ((band->origin[0] + t) * stride[0]) +
                                               ((band->origin[1] + z) * stride[1]) +
                                               ((band->origin[2] + y) * stride[2]) + (band->origin[3] * stride[3]);
                unsigned long long parent_row = 0ULL;
                if (band->parent_ok != 0)
                {
                    const unsigned long long pt = ((t >> 1) < band->parent_size[0]) ? (t >> 1) : (band->parent_size[0] - 1ULL);
                    const unsigned long long pz = ((z >> 1) < band->parent_size[1]) ? (z >> 1) : (band->parent_size[1] - 1ULL);
                    const unsigned long long py = ((y >> 1) < band->parent_size[2]) ? (y >> 1) : (band->parent_size[2] - 1ULL);
                    parent_row = ((band->parent_origin[0] + pt) * stride[0]) + ((band->parent_origin[1] + pz) * stride[1]) +
                                 ((band->parent_origin[2] + py) * stride[2]) + (band->parent_origin[3] * stride[3]);
                }
                for (unsigned long long x = 0ULL; x < band->size[3]; x += 1ULL)
                {
                    const unsigned long long at = row + x;
                    const int west = (x > 0ULL) ? values[at - 1ULL] : 0;
                    const int west2 = (x > 1ULL) ? values[at - 2ULL] : 0;
                    const int north = (y > 0ULL) ? values[at - stride[2]] : 0;
                    const int north2 = (y > 1ULL) ? values[at - (2ULL * stride[2])] : 0;
                    const int north_west = ((y > 0ULL) && (x > 0ULL)) ? values[at - stride[2] - 1ULL] : 0;
                    const int north_east =
                        ((y > 0ULL) && ((x + 1ULL) < band->size[3])) ? values[at - stride[2] + 1ULL] : 0;
                    const int before = (t > 0ULL) ? values[at - stride[0]] : 0;
                    unsigned long long sum = (4ULL * (kcr_magnitude(west) + kcr_magnitude(north))) +
                                             (2ULL * (kcr_magnitude(north_west) + kcr_magnitude(north_east))) +
                                             kcr_magnitude(west2) + kcr_magnitude(north2) +
                                             (3ULL * kcr_magnitude(before));
                    if (band->parent_ok != 0)
                    {
                        const unsigned long long px =
                            ((x >> 1) < band->parent_size[3]) ? (x >> 1) : (band->parent_size[3] - 1ULL);
                        sum += 2ULL * kcr_magnitude(values[parent_row + px]);
                    }
                    if (source->previous != 0)
                    {
                        sum += 3ULL * kcr_magnitude(source->previous[at]);
                    }
                    // a sibling one shorter on an axis, as an odd extent leaves it, reads its last index there
                    const unsigned long long place[4] = {t, z, y, x};
                    for (unsigned int sibling = 0u; sibling < band->siblings; sibling += 1u)
                    {
                        unsigned long long index = 0ULL;
                        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
                        {
                            const unsigned long long size = band->sibling_size[sibling][axis];
                            const unsigned long long within = (place[axis] < size) ? place[axis] : (size - 1ULL);
                            index += (band->sibling_origin[sibling][axis] + within) * stride[axis];
                        }
                        sum += KCR_SIBLING_WEIGHT * kcr_magnitude(values[index]);
                    }
                    const unsigned long long local = (4ULL * (kcr_magnitude(west) + kcr_magnitude(north))) +
                                                     (2ULL * (kcr_magnitude(north_west) + kcr_magnitude(north_east)));
                    KcrContexts contexts;
                    contexts.class_at = band->class_at;
                    contexts.bucket = kcr_bucket(sum);
                    contexts.second = (3u * kcr_bucket(local)) + kcr_sign_of(west);
                    contexts.third = kcr_lengths_context(west, north);
                    contexts.sign = (3u * kcr_sign_of(west)) + kcr_sign_of(north);
                    kcr_value_code(range, model, &contexts, &values[at]);
                }
            }
        }
    }
}

void kcr_context_code(const KcrTower *tower, int *values, const KcrContextSource *source, KcrModel *model,
                      KcrRange *range)
{
    // the root: what the last floor leaves, one value where every extent reaches 1
    KcrBand root;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        root.origin[axis] = 0ULL;
        root.size[axis] = (tower->count == 0u) ? tower->extent[axis]
                                               : ((tower->floor[tower->count - 1u].extent[axis] + 1ULL) / 2ULL);
    }
    root.parent_ok = 0;
    root.siblings = 0u;
    root.class_at = ((KCR_LEVEL_CLASSES - 1u) * KCR_ORIENTS);
    kcr_band_code(tower, &root, values, source, model, range);
    for (unsigned int level = tower->count; level > 0u; level -= 1u)
    {
        const unsigned long long *extent = tower->floor[level - 1u].extent;
        const unsigned int split = kcr_split_mask(extent);
        const unsigned int coarser_split = (level < tower->count) ? kcr_split_mask(tower->floor[level].extent) : 0u;
        const unsigned int level_class =
            ((level - 1u) < (KCR_LEVEL_CLASSES - 1u)) ? (level - 1u) : (KCR_LEVEL_CLASSES - 1u);
        for (unsigned int high = 1u; high < 16u; high += 1u)
        {
            // the axis bits run t = 1, z = 2, y = 4, x = 8; a subband's high axes are a nonempty part of the split
            if ((high & ~split) != 0u)
            {
                continue;
            }
            KcrBand band;
            kcr_band_place(extent, split, high, band.origin, band.size);
            band.parent_ok = ((level < tower->count) && ((high & ~coarser_split) == 0u)) ? 1 : 0;
            if (band.parent_ok != 0)
            {
                kcr_band_place(tower->floor[level].extent, coarser_split, high, band.parent_origin, band.parent_size);
            }
            band.class_at = (level_class * KCR_ORIENTS) + kcr_orient(high);
            band.siblings = 0u;
            for (unsigned int earlier = 1u; earlier < high; earlier += 1u)
            {
                if ((earlier & ~split) == 0u)
                {
                    kcr_band_place(extent, split, earlier, band.sibling_origin[band.siblings],
                                   band.sibling_size[band.siblings]);
                    band.siblings += 1u;
                }
            }
            kcr_band_code(tower, &band, values, source, model, range);
        }
    }
}
