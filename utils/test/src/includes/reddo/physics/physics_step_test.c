// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_step_test.c: the check of the clock and the spring. The clock gives the whole steps of the time and keeps
// the rest. It stops at its cap, and gives no step for a time below 0 or a step of 0. One step of a spring matches
// numbers from the hand. The damping of one step is the damping of a sixtieth of a second to the power of the step
// in sixtieths. A damped spring under a steady force comes to rest at the force over the strength
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics.h"
#include "../../../ui/cli/cli_check.h"

// whether two numbers are within `within` of each other
static int near(float one, float other, float within)
{
    return ((one - other) < within) && ((other - one) < within);
}

static void clocks_checked(void)
{
    PhysicsClock clock = {.step = 0.1f};
    const unsigned int steps = EMBED_CALL(physics_clock.steps, PhysicsCfg, .clock = &clock, .elapsed = 0.35f);
    cli_check((steps == 3u) && near(clock.remaining, 0.05f, 1e-5f),
              "a clock gives the whole steps of the time and keeps the rest");
    cli_check((EMBED_CALL(physics_clock.steps, PhysicsCfg, .clock = &clock, .elapsed = 0.06f) == 1u) &&
                  near(clock.remaining, 0.01f, 1e-5f),
              "the rest of a step counts in the next call");
    PhysicsClock capped = {.step = 0.1f, .cap = 2u};
    cli_check((EMBED_CALL(physics_clock.steps, PhysicsCfg, .clock = &capped, .elapsed = 1.05f) == 2u) &&
                  (capped.remaining < capped.step),
              "a clock stops at its cap, and the steps past the cap go");
    PhysicsClock none = {.step = 0.0f};
    cli_check((EMBED_CALL(physics_clock.steps, PhysicsCfg, .clock = &none, .elapsed = 1.0f) == 0u) &&
                  (EMBED_CALL(physics_clock.steps, PhysicsCfg, .clock = &clock, .elapsed = -1.0f) == 0u),
              "a step of 0, or a time below 0, gives no step");
}

static void springs_checked(void)
{
    const float step = 1.0f / 60.0f;
    PhysicsSpring spring = {.offset = 1.0f};
    EMBED_CALL(physics_spring.stepped, PhysicsCfg, .spring = &spring, .strength = 100.0f, .mass_step = step,
               .step = step, .damping = 1.0f);
    cli_check(near(spring.velocity, -100.0f / 60.0f, 1e-4f) && near(spring.offset, 1.0f - (100.0f / 3600.0f), 1e-5f),
              "one step of a spring pulls its offset back by its strength");
    cli_check(
        near(EMBED_CALL(physics_spring.damping, PhysicsCfg, .damping = 0.9f, .step = step), 0.9f, 1e-5f) &&
            near(EMBED_CALL(physics_spring.damping, PhysicsCfg, .damping = 0.9f, .step = 2.0f * step), 0.81f, 1e-5f),
        "the damping of a step is the damping of a sixtieth to the power of the step in sixtieths");
    PhysicsSpring pulled = {.offset = 0.0f};
    for (unsigned int at = 0u; at < 600u; at += 1u)
    {
        EMBED_CALL(physics_spring.stepped, PhysicsCfg, .spring = &pulled, .force = 50.0f, .strength = 100.0f,
                   .mass_step = step, .step = step, .damping = 0.9f);
    }
    cli_check(near(pulled.offset, 0.5f, 1e-3f),
              "a damped spring under a steady force rests at the force over the strength");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    clocks_checked();
    springs_checked();
    return cli_on_check();
}
