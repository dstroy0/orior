// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_level.h: the levels of an image pyramid as floors of the tower. A rule makes a level from the level above it on
// y and x. Each rule is exact integer arithmetic, rounded half up. A reader thus makes the level again bit for bit on
// every machine. The rules are those that pyramid writers use.
//
// A floor of the tower can carry a rule's level as its low band. The low of a pixel is its first tap on both axes,
// and each other sample is a high. A high takes away the low of the pixel that owns it. A low then adds the rule's
// sum of its taps' differences.
//
// The low's own weight in that sum is the whole only where each tap of weight belongs to that pixel alone. The low
// then holds the rule's level, and the floor inverts exactly. Where two pixels weigh one sample, the floor does not
// assemble, and the lift refuses it. The rule's level itself (tower_level_made) has a value at every size. The host
// and the device read this one text for the taps
#ifndef TOWER_LEVEL_H
#define TOWER_LEVEL_H

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The rules, as a crystal's basis word names them (kcr.h). 0 names no rule. The values are part of the format
    typedef enum
    {
        TOWER_LEVEL_NONE = 0,
        TOWER_LEVEL_LINEAR = 1,
        TOWER_LEVEL_AREA = 2,
        TOWER_LEVEL_MEAN = 3,
        TOWER_LEVEL_LAST = 3
    } TowerLevelRule;

// The weights of one pixel sum to the whole, and a sample is at most 65535. A whole at or under 2^47 thus keeps each
// sum of tower_level_made under 2^63
#define TOWER_LEVEL_WHOLE_MAX (1ULL << 47u)

// The whole of a floor. Its sums add weights times differences, each under 2^31, and a whole under 2^32 keeps them
// under 2^63
#define TOWER_LEVEL_FLOOR_WHOLE_MAX (1ULL << 32u)

    // One axis of a rule: `source` samples to `target` pixels, and the sum of the axis's weights
    typedef struct
    {
        unsigned int rule;
        unsigned long long source;
        unsigned long long target;
        unsigned long long whole;
    } TowerLevelAxis;

    // The taps of one pixel on one axis: the samples `first` to `last`. Linear alone uses `low`, `high` and
    // `fraction`: its two samples and the weight of the second
    typedef struct
    {
        unsigned long long first;
        unsigned long long last;
        unsigned long long low;
        unsigned long long high;
        unsigned long long fraction;
    } TowerLevelTaps;

    // A level made from the level above. Each holds `planes` planes, each plane in rows with x the fastest. The level
    // is at most the size of the level above on each axis
    typedef struct
    {
        const unsigned short *above; // [BORROWS] planes x above_rows x above_columns values.
        unsigned long long planes;
        unsigned long long above_rows;
        unsigned long long above_columns;
        unsigned long long rows;
        unsigned long long columns;
        unsigned int rule;   // a TowerLevelRule other than TOWER_LEVEL_NONE.
        unsigned short *out; // planes x rows x columns values.
    } TowerLevel;

    // 1 where the rule takes the sizes, and the out holds its level. 0 where a size is 0 or the rule is not one of the
    // set. It is 0 also where the level is larger than the level above on an axis, or a pixel's weights pass 2^47.
    // The mean rule also needs the level above to be at least twice the level on each axis
    int tower_level_made(const TowerLevel *level);

    // 1 where a floor of the rule assembles on one axis of `source` samples to `target` pixels. The rule must take
    // the sizes, and no sample may have weight in two pixels
    int tower_level_coherent(unsigned int rule, unsigned long long source, unsigned long long target);

    // A floor over `planes` planes of `above_rows` x `above_columns` values, in rows with x the fastest. The lift
    // leaves the low of each pixel, at its first tap on both axes, as the rule's level of `rows` x `columns`. It
    // leaves each other sample as its difference from the low of the pixel that owns it. The lower gives the values
    // back. The lift refuses a value at or past ENGINE_COEFFICIENT_LIMIT, as the tower's lift refuses it
    typedef struct
    {
        int *values; // planes x above_rows x above_columns values, in place.
        unsigned long long planes;
        unsigned long long above_rows;
        unsigned long long above_columns;
        unsigned long long rows;
        unsigned long long columns;
        unsigned int rule;
    } TowerLevelFloor;

    // 1, or 0 where the floor does not assemble on an axis, the call refuses a size or the rule, or a value passes
    // the limit. A lift that the call refuses leaves the values as they were
    int tower_level_lift(const TowerLevelFloor *floor);

    // the lower of tower_level_lift: 1, or 0 where the floor does not assemble
    int tower_level_lower(const TowerLevelFloor *floor);

#ifdef __cplusplus
}
#endif

// The whole of one axis's weights. Linear puts the center of target pixel j at ((2j + 1) source - target) / (2 target)
// source pixels. Its weights are thus in halves of a target pixel. Area measures each span in units of
// 1 / (source x target), where a target pixel is `source` units long. Mean adds two pixels
EMBED_HOST_DEVICE static inline unsigned long long tower_level_whole(unsigned int rule, unsigned long long source,
                                                                     unsigned long long target)
{
    return (rule == TOWER_LEVEL_LINEAR) ? (2ULL * target) : ((rule == TOWER_LEVEL_AREA) ? source : 2ULL);
}

// the taps of pixel `at` on the axis
EMBED_HOST_DEVICE static inline void tower_level_taps(const TowerLevelAxis *axis, unsigned long long at,
                                                      TowerLevelTaps *taps)
{
    const unsigned long long source = axis->source;
    const unsigned long long target = axis->target;
    taps->low = 0ULL;
    taps->high = 0ULL;
    taps->fraction = 0ULL;
    if (axis->rule == TOWER_LEVEL_LINEAR)
    {
        // the target is at most the source, and so the center is never left of the first source pixel
        const unsigned long long place = ((2ULL * at) + 1ULL) * source - target;
        const unsigned long long low = place / axis->whole;
        taps->fraction = place - (low * axis->whole);
        taps->low = (low < source) ? low : (source - 1ULL);
        taps->high = ((low + 1ULL) < source) ? (low + 1ULL) : (source - 1ULL);
        taps->first = taps->low;
        taps->last = taps->high;
    }
    else if (axis->rule == TOWER_LEVEL_AREA)
    {
        taps->first = (at * source) / target;
        taps->last = ((((at + 1ULL) * source) - 1ULL) / target);
    }
    else
    {
        taps->first = 2ULL * at;
        taps->last = (2ULL * at) + 1ULL;
    }
}

// the weight of source sample `sample` in pixel `at`, whose taps are `taps`; 0 for a sample outside them
EMBED_HOST_DEVICE static inline unsigned long long tower_level_weight(const TowerLevelAxis *axis,
                                                                      const TowerLevelTaps *taps, unsigned long long at,
                                                                      unsigned long long sample)
{
    if ((sample < taps->first) || (sample > taps->last))
    {
        return 0ULL;
    }
    if (axis->rule == TOWER_LEVEL_LINEAR)
    {
        // at the last pixel the two taps are one pixel, and its weight is then the whole
        return ((sample == taps->low) ? (axis->whole - taps->fraction) : 0ULL) +
               ((sample == taps->high) ? taps->fraction : 0ULL);
    }
    if (axis->rule == TOWER_LEVEL_AREA)
    {
        const unsigned long long start = at * axis->source;
        const unsigned long long end = start + axis->source;
        const unsigned long long sample_start = sample * axis->target;
        const unsigned long long sample_end = sample_start + axis->target;
        const unsigned long long from = (sample_start > start) ? sample_start : start;
        const unsigned long long to = (sample_end < end) ? sample_end : end;
        return (to > from) ? (to - from) : 0ULL;
    }
    return 1ULL;
}

// The pixel that owns `sample` on a coherent axis: the pixel that weighs it. Where no pixel weighs it, the owner is
// the pixel whose low is nearest, the earlier on a tie. The lows are the pixels' first taps, and they rise with the
// pixel
EMBED_HOST_DEVICE static inline unsigned long long tower_level_owner(const TowerLevelAxis *axis,
                                                                     unsigned long long sample)
{
    // the last pixel whose first tap is at or before the sample, or pixel 0
    unsigned long long below = 0ULL;
    unsigned long long above = axis->target;
    while ((above - below) > 1ULL)
    {
        const unsigned long long middle = below + ((above - below) / 2ULL);
        TowerLevelTaps taps;
        tower_level_taps(axis, middle, &taps);
        if (taps.first <= sample)
        {
            below = middle;
        }
        else
        {
            above = middle;
        }
    }
    TowerLevelTaps here;
    tower_level_taps(axis, below, &here);
    if (tower_level_weight(axis, &here, below, sample) != 0ULL)
    {
        return below;
    }
    if (below > 0ULL)
    {
        TowerLevelTaps before;
        tower_level_taps(axis, below - 1ULL, &before);
        if (tower_level_weight(axis, &before, below - 1ULL, sample) != 0ULL)
        {
            return below - 1ULL;
        }
    }
    if ((below + 1ULL) < axis->target)
    {
        TowerLevelTaps next;
        tower_level_taps(axis, below + 1ULL, &next);
        const unsigned long long to_here = (sample > here.first) ? (sample - here.first) : (here.first - sample);
        const unsigned long long to_next = (next.first > sample) ? (next.first - sample) : (sample - next.first);
        return (to_next < to_here) ? (below + 1ULL) : below;
    }
    return below;
}

#endif
