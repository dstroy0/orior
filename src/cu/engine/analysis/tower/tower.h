// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef TOWER_H
#define TOWER_H

#include "../../engine_config.h"
// the tower's format: the host's lift and lower, the subbands and the rulesets
#include "file_defs/kcr/tower_format.h"
// the requests of the tower's jobs on a device
#include "codecs/tower/tower_device.h"

#ifdef __cplusplus
extern "C"
{
#endif

    // The lift reads the lattice `device_lanes`, 16-bit samples. Where `device_values` is not EMBED_NULL, it reads that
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

    long tower_capacity(const unsigned long long extent[4], int **coefficients, EngineError *error);

    // The device bytes that the tower takes for a lattice of `lanes` values. That is its cells, each as
    // platform_cell_bytes counts it: the coefficients and the scratch as ints, the flag and the mismatch count. 0 for
    // no lanes, or for a count past 2^60. A job that lifts or lowers several lattices declares it for the largest.
    unsigned long long tower_reserve_bytes(unsigned long long lanes);

    // The cells of tower_reserve_bytes, taken once for `lanes` values, and the edge table taken once for `edge_entries`
    // entries where that is not 0. A lift or a lower takes each at its own count where nothing holds it. A job over
    // several lattices or edge widths calls this first, with the largest of each. The call refuses a request that needs
    // more than the cells contain, and it takes nothing again. 1, or 0 where the pool cannot meet them or they contain
    // less
    int tower_reserve(unsigned long long lanes, unsigned int edge_entries, EngineError *error);

    // gives back the cells and the edge table that the tower keeps between calls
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
    // Where `steps` is EMBED_NULL, the call writes the count and the out registers alone, which sizes a program before
    // the caller stores it. Where `steps` is not EMBED_NULL, a program past `step_capacity` errors, and the count stays
    // where it was.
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

    // A turn of two orthogonal axes as a ruleset of the tower: three shears. The lows of a line are the values along
    // the first axis, and its highs are those along the second. Each shear moves the values of one axis by a rounded
    // multiple of those of the other. The first and the third move the lows down by the tangent of half the angle. The
    // second moves the highs up by the sine of the angle.
    //
    // The tangent of half the angle is `part` / `whole`. A part above 0 turns the first axis toward the second. A part
    // equal to the whole is a quarter turn, which is exact: (x, y) goes to (-y, x). An angle past a quarter turn is a
    // quarter turn and a second turn.
    //
    // Each weight is over 2^shift. The turn of two integers is two integers, for each angle and shift. A lower with the
    // same rules, on the host or as record steps, gives back the first two exactly. Where both values are at most
    // 2^(shift - 4) in magnitude, each is within 3 of the exact turn.
    //
    // tower_record_lift over the extent 1, 1, 1 and 2 writes the turn of one pair as record steps. Each lane then holds
    // a pair. tower_host_lift_by over one floor of a line turns each pair of neighbors in it.
    //
    // The call refuses a whole outside 1 to TOWER_ROTATION_WHOLE_MAX, and a part past the whole in magnitude. It also
    // refuses a turn so small that a weight is 0 at its shift. A part of 0 is such a turn. 0, or TOWER_ERROR
#define TOWER_ROTATION_STEPS 3u
#define TOWER_ROTATION_WHOLE_MAX (1LL << 15)

    typedef struct
    {
        int part;
        int whole;
        unsigned int shift;
        TowerLiftingStep *rules;
        EngineError *error;
    } TowerRotationRequest;

    long tower_rotation(const TowerRotationRequest *request);

#ifdef __cplusplus
}
#endif

#endif
