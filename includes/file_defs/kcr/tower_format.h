// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_format.h: the format of the tower. It gives the lift and the lower on the host, the placement of the
// subbands and the rulesets of the wave transform. A crystal holds the coefficients in this placement. The coder,
// arto and the engine's device kernels read this one format. The jobs of a device lie in tower_device.h
#ifndef TOWER_FORMAT_H
#define TOWER_FORMAT_H

// A coefficient of the tower lies inside this bound, on the host and on the device alike
#define ENGINE_COEFFICIENT_LIMIT (1LL << 30)

#define TOWER_ERROR (-1L)

#ifdef __cplusplus
extern "C"
{
#endif

// A reversible lookup edge is between two tower floors. It permutes the low `index_bits` of every
// approximation coefficient at floor `floor` through `forward`, a permutation of [0, 1 << index_bits);
// the high bits pass through. The map is a bijection on the coefficient word and tower_lower replays
// its inverse in reverse order. This is the nonlinear edge of the engine (kolmogorov_arnold.md) in the reversible
// tower. The tower keeps the crystal exactly invertible, and the edge makes it universal over the coefficient
// alphabet. `floor` runs 0..floors: floor k acts on the approximation just before the lifting of level k, and
// floor == floors acts on the fully collapsed floor.
#define TOWER_EDGE_INDEX_BITS_MAX 20u

    typedef struct
    {
        unsigned int floor;
        unsigned int index_bits;
        const unsigned int *forward;
    } TowerEdge;

    // The most lines the host lifts at once along an axis other than x, neighbors along x. Their values share cache
    // lines, and one gather of them all reads each cache line once: 16 ints are 64 bytes
#define TOWER_HOST_BLOCK 16ULL

    // The ints of scratch for a host lift or lower of `extent`. It is two lines along each axis, times the lines
    // the host lifts at once there. Each caller sizes its scratch by this count. The count is at most twice the
    // lattice's lanes: a block of lines across x holds no more lines than x has values
    unsigned long long tower_host_scratch_ints(const unsigned long long extent[4]);

    // The lift of tower_lift on the host, with no edge, for a host with no device. `values`, the lattice of `extent`,
    // lifts in place into its coefficients. `scratch` holds tower_host_scratch_ints(extent) ints. The floors go to
    // `*floors`. 0, or TOWER_ERROR where a coefficient passes ENGINE_COEFFICIENT_LIMIT
    long tower_host_lift(const unsigned long long extent[4], int *values, int *scratch, unsigned int *floors);

    // The lower of tower_lower on the host: the coefficients `values` of `extent` back to their lattice in place
    long tower_host_lower(const unsigned long long extent[4], int *values, int *scratch);

    // The axes that a floor of `extent` splits, as bits: t 1, z 2, y 4 and x 8. An axis of 2 or more splits
    unsigned int tower_split(const unsigned long long extent[4]);

    // Where the subband `high` of a floor of `extent` lies in the lifted lattice. `high` names the axes, a part of
    // `split`, on which the subband is the high half. A split axis holds its low half first, the longer where the
    // extent is odd. A coder and a count of the coefficients by subband read the subbands by this one placement
    void tower_subband(const unsigned long long extent[4], unsigned int split, unsigned int high,
                       unsigned long long origin[4], unsigned long long size[4]);

// The ruleset of the wave transform. A line of values splits into two bands, the lows (its even values) and the highs
// (its odd values). A lifting step moves one band by a rounded sum over the other:
//     `target[a] += sign * floor((rounding + sum_k weight_k * other[a + offset_k]) / 2^shift)`.
// An index past either end of `other` reads that end. A ruleset is its lifting steps in order.
//
// The transform runs the steps along every line of every level, and its inverse runs them last first with each sign
// turned. Every ruleset is invertible exactly. The 5/3 of the kernels is two steps: the highs less floor((x_2j +
// x_(2j+2)) / 2), then the lows plus floor((d_(j-1) + d_j + 2) / 4).
#define TOWER_BAND_LOW 0u

#define TOWER_BAND_HIGH 1u

#define TOWER_RULE_TAPS_MAX 8u

#define TOWER_RULE_SHIFT_MAX 30u

    typedef struct
    {
        unsigned int target;
        int sign;
        unsigned int taps;
        int offset[TOWER_RULE_TAPS_MAX];
        int weight[TOWER_RULE_TAPS_MAX];
        unsigned int rounding;
        unsigned int shift;
    } TowerLiftingStep;

    // Two rulesets past the 5/3, on the host. 9/7-M predicts the highs by four taps, -1, 9, 9 and -1 over 16, and
    // updates the lows as the 5/3 does. 13/7 predicts as 9/7-M and also updates by four taps over 32
    static const TowerLiftingStep TOWER_RULESET_97M[2] = {
        {TOWER_BAND_HIGH, -1, 4u, {-1, 0, 1, 2, 0, 0, 0, 0}, {-1, 9, 9, -1, 0, 0, 0, 0}, 8u, 4u},
        {TOWER_BAND_LOW, 1, 2u, {-1, 0, 0, 0, 0, 0, 0, 0}, {1, 1, 0, 0, 0, 0, 0, 0}, 2u, 2u}};
    static const TowerLiftingStep TOWER_RULESET_137[2] = {
        {TOWER_BAND_HIGH, -1, 4u, {-1, 0, 1, 2, 0, 0, 0, 0}, {-1, 9, 9, -1, 0, 0, 0, 0}, 8u, 4u},
        {TOWER_BAND_LOW, 1, 4u, {-2, -1, 0, 1, 0, 0, 0, 0}, {-1, 9, 9, -1, 0, 0, 0, 0}, 16u, 5u}};

    // The lift on the host by `rules`, `rule_count` steps, over at max `floors_max` floors, the finest first.
    // EMBED_NULL rules lift by the 5/3 of tower_lift. A noisy lattice can code shorter on fewer floors. `scratch` holds
    // tower_host_scratch_ints(extent) ints. The count of floors that the lift ran goes to `*floors`. 0, or TOWER_ERROR
    // where a coefficient passes ENGINE_COEFFICIENT_LIMIT, and the lift then stops with the values part done
    long tower_host_lift_by(const unsigned long long extent[4], const TowerLiftingStep *rules, unsigned int rule_count,
                            unsigned int floors_max, int *values, int *scratch, unsigned int *floors);

    // The lower of tower_host_lift_by, by the same rules over the same floors
    long tower_host_lower_by(const unsigned long long extent[4], const TowerLiftingStep *rules, unsigned int rule_count,
                             unsigned int floors_max, int *values, int *scratch);

#ifdef __cplusplus
}
#endif

#endif
