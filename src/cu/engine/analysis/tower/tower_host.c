// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tower_host.c: the plan of the tower's floors, and its lift and lower on the host. The step is tower_lifting.h's, the
// one that the device's kernels run, in the order of tower_lift and tower_lower. Thus a host with no device gives the
// engine's coefficients, and no second transform exists
#include "tower.h"
#include "tower_lifting.h"

void tower_floors(const unsigned long long *extent, TowerFloors *floors)
{
    floors->count = 0u;
    TowerStep step;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        step.extent[axis] = extent[axis];
    }
    step.stride[3] = 1ULL;
    step.stride[2] = extent[3];
    step.stride[1] = extent[2] * extent[3];
    step.stride[0] = extent[1] * extent[2] * extent[3];
    step.count = 0ULL;
    step.axis = 0u;
    // each floor halves every extent, and so the floors stop inside TOWER_FLOORS_MAX
    while (((step.extent[0] > 1ULL) || (step.extent[1] > 1ULL) || (step.extent[2] > 1ULL) || (step.extent[3] > 1ULL)) &&
           (floors->count < TOWER_FLOORS_MAX))
    {
        step.count = step.extent[0] * step.extent[1] * step.extent[2] * step.extent[3];
        floors->step[floors->count] = step;
        floors->count += 1u;
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            step.extent[axis] = (step.extent[axis] + 1ULL) / 2ULL;
        }
    }
}

long tower_host_lift(const unsigned long long extent[4], int *values, int *scratch, unsigned int *floors)
{
    TowerFloors plan;
    tower_floors(extent, &plan);
    unsigned int overflow = 0u;
    for (unsigned int level = 0u; level < plan.count; level += 1u)
    {
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            TowerStep step = plan.step[level];
            if (step.extent[axis] < 2ULL)
            {
                continue;
            }
            step.axis = axis;
            tower_forward_span(values, scratch, step, &overflow, 0ULL, 1ULL);
            tower_copy_span(scratch, values, step, 0ULL, 1ULL);
        }
    }
    *floors = plan.count;
    return (overflow == 0u) ? 0L : TOWER_ERROR;
}

long tower_host_lower(const unsigned long long extent[4], int *values, int *scratch)
{
    TowerFloors plan;
    tower_floors(extent, &plan);
    for (unsigned int level = plan.count; level > 0u; level -= 1u)
    {
        for (unsigned int axis = 4u; axis > 0u; axis -= 1u)
        {
            TowerStep step = plan.step[level - 1u];
            if (step.extent[axis - 1u] < 2ULL)
            {
                continue;
            }
            step.axis = axis - 1u;
            tower_inverse_span(values, scratch, step, 0ULL, 1ULL);
            tower_copy_span(scratch, values, step, 0ULL, 1ULL);
        }
    }
    return 0L;
}
