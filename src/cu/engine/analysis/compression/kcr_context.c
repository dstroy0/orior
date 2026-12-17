// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_context.c: the tower path. It codes the lifted lattice subband by subband, the coarse floor first. Each
// coefficient takes a context of its coded neighbors and of its parent on the floor above
#include "kcr_internal.h"

// The orientation as the high axes among t, y and x; z joins t, since no lattice here has both
static unsigned int kcr_orient(unsigned int high)
{
    const unsigned int t = (((high & 1u) != 0u) || ((high & 2u) != 0u)) ? 4u : 0u;
    const unsigned int y = ((high & 4u) != 0u) ? 2u : 0u;
    const unsigned int x = ((high & 8u) != 0u) ? 1u : 0u;
    return t | y | x;
}

static void kcr_band_walk(const unsigned long long stride[4], const KcrBand *band, int *values,
                          const KcrContextSource *source, KcrContextVisit visit, void *user)
{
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
                // The window of neighbors moves along the row. Each value is the west, north-west, north and
                // north-east of the values after it. The visit writes values[at], and the compiler cannot carry
                // them across it. A load of each at each value took a part of the walk
                const unsigned long long width = band->size[3];
                int west = 0;
                int west2 = 0;
                int north_west = 0;
                int north = ((y > 0ULL) && (width > 0ULL)) ? values[row - stride[2]] : 0;
                int north_east = ((y > 0ULL) && (width > 1ULL)) ? values[row - stride[2] + 1ULL] : 0;
                for (unsigned long long x = 0ULL; x < width; x += 1ULL)
                {
                    const unsigned long long at = row + x;
                    const int north2 = (y > 1ULL) ? values[at - (2ULL * stride[2])] : 0;
                    const int before = (t > 0ULL) ? values[at - stride[0]] : 0;
                    unsigned long long sum = (4ULL * (kcr_magnitude(west) + kcr_magnitude(north))) +
                                             (2ULL * (kcr_magnitude(north_west) + kcr_magnitude(north_east))) +
                                             kcr_magnitude(west2) + kcr_magnitude(north2) +
                                             (3ULL * kcr_magnitude(before));
                    unsigned int parent_length = 0u;
                    if (band->parent_ok != 0)
                    {
                        const unsigned long long px =
                            ((x >> 1) < band->parent_size[3]) ? (x >> 1) : (band->parent_size[3] - 1ULL);
                        const unsigned long long parent = kcr_magnitude(values[parent_row + px]);
                        sum += 2ULL * parent;
                        parent_length = kcr_bit_length(parent);
                        parent_length = (parent_length < KCR_PARENT_LENGTHS) ? parent_length : (KCR_PARENT_LENGTHS - 1u);
                    }
                    if (source->previous != 0)
                    {
                        sum += 3ULL * kcr_magnitude(source->previous[at]);
                    }
                    const unsigned long long local = (4ULL * (kcr_magnitude(west) + kcr_magnitude(north))) +
                                                     (2ULL * (kcr_magnitude(north_west) + kcr_magnitude(north_east)));
                    KcrContexts contexts;
                    contexts.class_at = band->class_at;
                    contexts.bucket = kcr_bucket(sum);
                    contexts.second = (3u * kcr_bucket(local)) + kcr_sign_of(west);
                    contexts.third = kcr_lengths_context(west, north);
                    contexts.sign = (3u * kcr_sign_of(west)) + kcr_sign_of(north);
                    contexts.parent = parent_length;
                    visit(user, values, at, &contexts);
                    west2 = west;
                    west = values[at];
                    north_west = north;
                    north = north_east;
                    north_east = ((y > 0ULL) && ((x + 2ULL) < width)) ? values[at - stride[2] + 2ULL] : 0;
                }
            }
        }
    }
}


// The bands of the walk in its order. Where `visit` is not 0, the walk visits each value of each band. Else it writes
// each band into `bands`, up to `capacity`. It gives back the count of the bands. The coder's entry passes its visit
// as a constant, and the compiler can then call it directly in a copy of its own. The floors are the engine's
// tower_floors, capped at the floors lifted
static unsigned int kcr_tower_walk(const unsigned long long extent[4], unsigned int floors, int *values,
                                   const KcrContextSource *source, KcrContextVisit visit, void *user, KcrBand *bands,
                                   unsigned int capacity)
{
    TowerFloors plan;
    tower_floors(extent, &plan);
    plan.count = (floors < plan.count) ? floors : plan.count;
    const unsigned long long stride[4] = {extent[1] * extent[2] * extent[3], extent[2] * extent[3], extent[3], 1ULL};
    unsigned int count = 0u;
    // the root: what the last floor leaves, one value where every extent reaches 1
    KcrBand root;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        root.origin[axis] = 0ULL;
        root.size[axis] =
            (plan.count == 0u) ? extent[axis] : ((plan.step[plan.count - 1u].extent[axis] + 1ULL) / 2ULL);
    }
    root.parent_ok = 0;
    root.class_at = ((KCR_LEVEL_CLASSES - 1u) * KCR_ORIENTS);
    root.level = plan.count + 1u;
    if (visit != 0)
    {
        kcr_band_walk(stride, &root, values, source, visit, user);
    }
    else if (count < capacity)
    {
        bands[count] = root;
    }
    count += 1u;
    for (unsigned int level = plan.count; level > 0u; level -= 1u)
    {
        const unsigned long long *floor_extent = plan.step[level - 1u].extent;
        const unsigned int split = tower_split(floor_extent);
        const unsigned int coarser_split = (level < plan.count) ? tower_split(plan.step[level].extent) : 0u;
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
            tower_subband(floor_extent, split, high, band.origin, band.size);
            band.parent_ok = ((level < plan.count) && ((high & ~coarser_split) == 0u)) ? 1 : 0;
            if (band.parent_ok != 0)
            {
                tower_subband(plan.step[level].extent, coarser_split, high, band.parent_origin, band.parent_size);
            }
            band.class_at = (level_class * KCR_ORIENTS) + kcr_orient(high);
            band.level = level;
            if (visit != 0)
            {
                kcr_band_walk(stride, &band, values, source, visit, user);
            }
            else if (count < capacity)
            {
                bands[count] = band;
            }
            count += 1u;
        }
    }
    return count;
}

// The coder's visit: the model and the range that code each value of the walk
typedef struct
{
    KcrModel *model;
    KcrRange *range;
} KcrCodeVisit;

static void kcr_code_visit(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    const KcrCodeVisit *code = (const KcrCodeVisit *)user;
    kcr_value_code(code->range, code->model, contexts, &values[at]);
}

void kcr_context_code(const unsigned long long extent[4], unsigned int floors, int *values,
                      const KcrContextSource *source, KcrModel *model, KcrRange *range)
{
    KcrCodeVisit code = {model, range};
    (void)kcr_tower_walk(extent, floors, values, source, kcr_code_visit, &code, 0, 0u);
}

void kcr_context_walk(const unsigned long long extent[4], unsigned int floors, int *values,
                      const KcrContextSource *source, KcrContextVisit visit, void *user)
{
    (void)kcr_tower_walk(extent, floors, values, source, visit, user, 0, 0u);
}

unsigned int kcr_context_bands(const unsigned long long extent[4], unsigned int floors, KcrBand *bands,
                               unsigned int capacity)
{
    const KcrContextSource none = {0};
    return kcr_tower_walk(extent, floors, 0, &none, 0, 0, bands, capacity);
}

unsigned long long kcr_band_lanes(const KcrBand *band)
{
    return band->size[0] * band->size[1] * band->size[2] * band->size[3];
}

void kcr_context_band_code(const unsigned long long extent[4], const KcrBand *band, int *values,
                           const KcrContextSource *source, KcrModel *model, KcrRange *range)
{
    const unsigned long long stride[4] = {extent[1] * extent[2] * extent[3], extent[2] * extent[3], extent[3], 1ULL};
    KcrCodeVisit code = {model, range};
    kcr_band_walk(stride, band, values, source, kcr_code_visit, &code);
}
