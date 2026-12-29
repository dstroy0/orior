// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef CLIMB_MACHINE_H
#define CLIMB_MACHINE_H

#include "base/error_frame/error_frame.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define CLIMB_MACHINE_NO_LEAF (-1)

    typedef struct
    {
        unsigned int depth;
        unsigned int height;
        unsigned int width;
        unsigned int peak_capacity;
        unsigned int frames;
        unsigned int weight_z;
        unsigned int reserve_bytes;
    } ClimbMachineExtent;

    typedef struct
    {
        unsigned int frame;
        unsigned int leaf_count;
        const unsigned int *labels;
        const unsigned long long *positive;
        const unsigned int *peaks;
        const unsigned int *contact_start;
        const unsigned int *contacts;
    } ClimbMachineFrame;

    typedef struct
    {
        unsigned int earlier;
        unsigned int later;
        int lag[3];
        unsigned int earlier_leaves;
        const unsigned int *earlier_peaks;
        unsigned int later_leaves;
        const unsigned int *later_peaks;
        int *forward_lags;
        int *forward;
        int *backward_lags;
        int *backward;
        unsigned int *forward_final_score;
        unsigned int *backward_final_score;
    } ClimbMachinePair;

    typedef struct ClimbMachine ClimbMachine;

#define CLIMB_MACHINE_BOX_NONE 0xFFFFFFFFu

#define CLIMB_MACHINE_BOX_TARGETS 64u

#define CLIMB_MACHINE_BOX_NEIGHBORS 27u

#define CLIMB_MACHINE_BOX_CENTER 13u

#define CLIMB_MACHINE_BOX_CELLS (CLIMB_MACHINE_BOX_NEIGHBORS + 1u)

    typedef struct
    {
        unsigned int climbers;
        const unsigned int *earlier;
        const unsigned int *later;
        const unsigned int *leaf;
        const unsigned int *cell_first;
        const int *cell_shift;
        const unsigned int *entry_first;
        const unsigned int *target;
        const unsigned int *count;
        unsigned int cells;
        unsigned int entries;
        unsigned int final_score_differ;
        unsigned int not_highest;
        unsigned int crowded;
        unsigned int broken;
        unsigned long long microseconds;
    } ClimbMachineBox;

#define CLIMB_MACHINE_CORE_FIELDS 10u

    typedef struct
    {
        unsigned int climbers;
        const unsigned int *earlier;
        const unsigned int *later;
        const unsigned int *side;
        const unsigned int *leaf;
        const unsigned int *match;
        const int *lag;
        const unsigned int *width_first;
        const unsigned long long *fields;
        unsigned int widths;
        unsigned long long microseconds;
    } ClimbMachineCore;

    // the machine, or EMBED_NULL with the reason in `error`
    ClimbMachine *climb_machine_open(const ClimbMachineExtent *extent, EngineError *error);

    // why a call of the machine returned 0, or a record of no error. The machine keeps the first reason until it closes
    const EngineError *climb_machine_error(const ClimbMachine *machine);

    int climb_machine_store(ClimbMachine *machine, const ClimbMachineFrame *frame);

    const unsigned int *climb_machine_labels(const ClimbMachine *machine, unsigned int frame);

    const unsigned long long *climb_machine_positive(const ClimbMachine *machine, unsigned int frame);

    int climb_machine_pend(ClimbMachine *machine, const ClimbMachinePair *pair);

    void climb_machine_land_by_mass(ClimbMachine *machine, unsigned int by_mass);

    // The offsets that a climb tries in turn from where it lands, three for each of the `steps`, along z, y and x. The
    // caller owns the table and its order. The climb takes the first `tries` of them, and the machine copies them
    typedef struct
    {
        const int *offsets;
        unsigned int steps;
        unsigned int tries;
    } ClimbMachineSpiral;

    // 1, or 0 where the machine or the table is absent, or where `tries` is past `steps`
    int climb_machine_spiral(ClimbMachine *machine, const ClimbMachineSpiral *spiral);

    int climb_machine_run(ClimbMachine *machine);
    int climb_machine_box(ClimbMachine *machine, ClimbMachineBox *box);

    int climb_machine_core(ClimbMachine *machine, ClimbMachineCore *core);

#define CLIMB_MACHINE_EXTENT_FIELDS 6u

    typedef struct
    {
        unsigned int frame;
        unsigned int *extents;
    } ClimbMachineExtentsRequest;

    int climb_machine_extents(ClimbMachine *machine, const ClimbMachineExtentsRequest *request);

    void climb_machine_close(ClimbMachine *machine);

#ifdef __cplusplus
}
#endif

#endif
