// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_clock.c: the clock of fixed steps. Each call adds the time since the call before, and gives the whole steps
// in it. The pose and the world both step by it. Thus a spring and a tick of a game see the same time
#include "../../base/arith/arith.h"
#include "physics.h"

unsigned int physics_clock_steps(const PhysicsCfg *args)
{
    PhysicsClock *const clock = args->clock;
    if ((clock->step <= 0.0f) || (args->elapsed < 0.0f))
    {
        return 0u;
    }
    // a cap is far below the range of the whole numbers that a float holds
    const float cap = (float)((clock->cap == 0u) ? PHYSICS_STEPS : clock->cap);
    const float whole = arith_floor_f32((clock->remaining + args->elapsed) / clock->step);
    const float steps = arith_min_f32(whole, cap);
    // the part of a step stays, and the whole steps past the cap go
    clock->remaining = arith_max_f32((clock->remaining + args->elapsed) - (whole * clock->step), 0.0f);
    // the steps are a whole number from 0 up to the cap
    return (unsigned int)steps;
}
