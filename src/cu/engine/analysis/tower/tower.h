// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef TOWER_H
#define TOWER_H

#include "../../engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define TOWER_ERROR (-1L)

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

    // The lift reads the lattice `device_lanes`, 16-bit samples. Where `device_values` is not NULL, it reads that
    // lattice of ints in their place, such as a residual below zero. Its values past ENGINE_COEFFICIENT_LIMIT error
    // on the lift as the values of the coefficients do.
    typedef struct
    {
        const unsigned short *device_lanes;
        const int *device_values;
        unsigned long long extent[4];
        const int **coefficients;
        unsigned int **scratch;
        unsigned int *floors;
        const TowerEdge *edges;
        unsigned int edge_count;
        EngineError *error;
    } TowerLiftRequest;

    long tower_lift(const TowerLiftRequest *request);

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

    long tower_capacity(const unsigned long long extent[4], int **coefficients, EngineError *error);

    // The device bytes that the tower takes for a lattice of `lanes` values, rounded to the page. That is its one
    // pool: the coefficients and the scratch as ints, the flag and the mismatch count. 0 for no lanes or a count that
    // no pool can use. The tower keeps the pool at the most lanes that a call asked for. A job that lifts or lowers
    // several lattices keeps it for the largest.
    unsigned long long tower_reserve_bytes(unsigned long long lanes);

    // frees the pool and the edge table the tower retains between calls
    void tower_resident_release(void);

    typedef struct
    {
        const unsigned short *device_lanes;
        unsigned long long extent[4];
        unsigned long long *mismatches;
        const unsigned short **device_rebuilt;
        unsigned short *rebuilt;
        const TowerEdge *edges;
        unsigned int edge_count;
        EngineError *error;
    } TowerLowerRequest;

    long tower_lower(const TowerLowerRequest *request);

    // A lift as one job of the device (tessera_job.h). The lattice, `lanes` or `values` on the host, and the tables of
    // the edges cross in. One cooperative launch lifts the lattice on the device, the scratch a cell that the job takes
    // there. The coefficients cross out into `coefficients`, a room of the lanes of the extent on the host. A value
    // past ENGINE_COEFFICIENT_LIMIT errors as tower_lift errors on it.
    typedef struct
    {
        const unsigned short *lanes;
        const int *values;
        unsigned long long extent[4];
        const TowerEdge *edges;
        unsigned int edge_count;
        int *coefficients;
        unsigned int *floors;
        EngineError *error;
    } TowerLiftJobRequest;

    long tower_lift_job(const TowerLiftJobRequest *request);

    // A lower as one job of the device. The crystal `coefficients` of the lanes of the extent and the tables of the
    // edges cross in, and `lanes` too where it is not NULL. The job inverts each table and lowers the crystal in one
    // cooperative launch. The rebuilt samples cross out into `rebuilt`, and the count of the samples that differ from
    // `lanes` into `mismatches`. A rebuilt value outside 16 bits errors as tower_lower errors on it.
    typedef struct
    {
        const int *coefficients;
        const unsigned short *lanes;
        unsigned long long extent[4];
        const TowerEdge *edges;
        unsigned int edge_count;
        unsigned long long *mismatches;
        unsigned short *rebuilt;
        EngineError *error;
    } TowerLowerJobRequest;

    long tower_lower_job(const TowerLowerJobRequest *request);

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
    extern const TowerLiftingStep TOWER_RULESET_97M[2];
    extern const TowerLiftingStep TOWER_RULESET_137[2];

    // The lift on the host by `rules`, `rule_count` steps, over at max `floors_max` floors, the finest first. NULL
    // rules lift by the 5/3 of tower_lift. A noisy lattice can code shorter on fewer floors. `scratch` holds
    // tower_host_scratch_ints(extent) ints. The count of floors that the lift ran goes to `*floors`. 0, or TOWER_ERROR
    // where a coefficient passes ENGINE_COEFFICIENT_LIMIT, and the lift then stops with the values part done
    long tower_host_lift_by(const unsigned long long extent[4], const TowerLiftingStep *rules, unsigned int rule_count,
                            unsigned int floors_max, int *values, int *scratch, unsigned int *floors);

    // The lower of tower_host_lift_by, by the same rules over the same floors
    long tower_host_lower_by(const unsigned long long extent[4], const TowerLiftingStep *rules, unsigned int rule_count,
                             unsigned int floors_max, int *values, int *scratch);

    // T and T^-1 as record floors (engine_table.md item 8, A13). The call writes the ruleset over the extent into the
    // program of the caller, one record step at a time. A program runs T, T^-1 or an operation read through T^-1 as
    // one stack on the record machine. Each lane holds one block of the lattice. `rules` and `rule_count` are the
    // ruleset.
    // With both 0, it is the 5/3 that tower_lift and tower_lower run as kernels.
    //
    // `extent` is the extent of the block, t, z, y and x, and the registers of the positions go in that order. Each
    // register of `in_registers` holds a value that the program takes in, from an earlier step. Each register of
    // `out_registers` holds a value that the program gives out. The call tower_record_lift leaves the crystal where
    // tower_lift leaves its coefficients: the lows of each level first along every axis, and its highs after them.
    // The call tower_record_lower leaves the samples.
    //
    // A weight other than 1 is a product by a constant. A floor v / 2^k is EXACT_QUOTIENT(v - AND(v, 2^k - 1), 2^k),
    // toward minus infinity as the shift of the kernels. Each constant is one step, which the call puts where a step
    // first reads it. The call puts no edge. The steps go in at `*count`, and the call moves the count past them.
    //
    // Where `steps` is NULL, the call writes the count and the out registers alone, which sizes a program before the
    // caller stores it. Where `steps` is not NULL, a program past `step_capacity` errors, and the count stays where it
    // was.
    typedef struct
    {
        unsigned long long extent[4];
        const TowerLiftingStep *rules;
        unsigned int rule_count;
        const unsigned int *in_registers;
        unsigned int *out_registers;
        EngineRecordStep *steps;
        unsigned int step_capacity;
        unsigned int *count;
        EngineError *error;
    } TowerRecordRequest;

    long tower_record_lift(const TowerRecordRequest *request);

    long tower_record_lower(const TowerRecordRequest *request);

#ifdef __cplusplus
}
#endif

#endif
