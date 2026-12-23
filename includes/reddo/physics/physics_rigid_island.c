// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_island.c: the sleep of the bodies. An island is the bodies that touch each other, and a static body
// joins none. Each step counts the steps at rest of each body. An island sleeps where each of its bodies is at rest for
// `sleep_steps`. It then has no speed, and its contacts stay as they are.
//
// A push or a force on a body wakes its island, and so does an awake body that touches it. An island also wakes where a
// body that it touches goes. The table is static at the bound of the rows, as a world steps on one thread
#include "physics_rigid_internal.h"

// 1 for the first row of each island that has a body with no rest
static unsigned int s_restless[PHYSICS_RIGID_ROWS];

// The lowest row of the island of `row`. Each row on the way then points nearer to it, so that the next find is short
static unsigned int island_first(PhysicsRigid *rigid, unsigned int row)
{
    unsigned int first = row;
    while (rigid->island[first] != first)
    {
        rigid->island[first] = rigid->island[rigid->island[first]];
        first = rigid->island[first];
    }
    return first;
}

void rigid_joined(PhysicsRigid *rigid, unsigned int one, unsigned int other)
{
    const unsigned int first = island_first(rigid, one);
    const unsigned int second = island_first(rigid, other);
    const unsigned int lower = (first < second) ? first : second;
    rigid->island[first] = lower;
    rigid->island[second] = lower;
}

// 1 where the two pieces of the contact touch and none is a trigger
static unsigned int island_touches(const PhysicsRigidContact *contact)
{
    const unsigned int state = contact->state & (PHYSICS_CONTACT_TOUCHES | PHYSICS_CONTACT_TRIGGER);
    return (unsigned int)(state == PHYSICS_CONTACT_TOUCHES);
}

// The row `row` and each row of its island awake, with no step at rest. An island sleeps and wakes whole. Thus an awake
// row has an awake island, and its own count keeps that island from a sleep
static void island_woken(PhysicsRigid *rigid, unsigned int row)
{
    if ((rigid->flags[row] & PHYSICS_RIGID_ASLEEP) == 0u)
    {
        rigid->rest[row] = 0u;
        return;
    }
    const unsigned int island = rigid->island[row];
    for (unsigned int at = 0u; at < rigid->count; at += 1u)
    {
        const unsigned int joined = (unsigned int)((at == row) || (rigid->island[at] == island));
        rigid->flags[at] &= (joined != 0u) ? ~PHYSICS_RIGID_ASLEEP : ~0u;
        rigid->rest[at] = (joined != 0u) ? 0u : rigid->rest[at];
    }
}

void physics_rigid_woken(const PhysicsRigidCfg *args)
{
    PhysicsRigid *const rigid = args->rigid;
    const unsigned int row = args->row;
    if (rigid->type[row] != PHYSICS_RIGID_STATIC)
    {
        island_woken(rigid, row);
        return;
    }
    // a static body joins no island, and thus its contacts give the bodies that touch it
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        const PhysicsRigidContact *const contact = &rigid->contact[at];
        if ((island_touches(contact) != 0u) && ((contact->one == row) || (contact->other == row)))
        {
            island_woken(rigid, (contact->one == row) ? contact->other : contact->one);
        }
    }
}

void rigid_gone_woken(PhysicsRigid *rigid, const embed_u32 *alive)
{
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        const PhysicsRigidContact *const contact = &rigid->contact[at];
        // the ground has no bit in `alive`, and it stays
        const unsigned int one = (contact->one == PHYSICS_RIGID_GROUND) ? 1u : (alive[contact->one] & 1u);
        const unsigned int other = (contact->other == PHYSICS_RIGID_GROUND) ? 1u : (alive[contact->other] & 1u);
        const unsigned int stays = (one != 0u) ? contact->one : contact->other;
        if ((island_touches(contact) != 0u) && (one != other) && ((rigid->flags[stays] & PHYSICS_RIGID_ASLEEP) != 0u))
        {
            island_woken(rigid, stays);
        }
    }
}

void rigid_touched_woken(PhysicsRigid *rigid)
{
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        const PhysicsRigidContact *const contact = &rigid->contact[at];
        const unsigned int one = rigid_active(rigid, contact->one);
        if (one == rigid_active(rigid, contact->other))
        {
            continue;
        }
        embed_i64 most = 0;
        for (unsigned int point = 0u; point < contact->count; point += 1u)
        {
            most += contact->point[point].most;
        }
        const unsigned int still = (one != 0u) ? contact->other : contact->one;
        // a trigger has no point, and thus no impulse
        if (((island_touches(contact) != 0u) || (most > 0)) && ((rigid->flags[still] & PHYSICS_RIGID_ASLEEP) != 0u))
        {
            island_woken(rigid, still);
        }
    }
}

void rigid_forced_woken(PhysicsRigid *rigid)
{
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        const embed_i64 forced = rigid->force_x[row] | rigid->force_y[row] | rigid->torque[row];
        if ((forced != 0) && (rigid->type[row] == PHYSICS_RIGID_DYNAMIC) &&
            ((rigid->flags[row] & PHYSICS_RIGID_ASLEEP) != 0u))
        {
            island_woken(rigid, row);
        }
    }
}

// 1 where the row `row` is at rest: no force acts on it, and each of its speeds is at most the speed of a sleep
static unsigned int island_rests(const PhysicsRigid *rigid, unsigned int row)
{
    const embed_i64 most = rigid->rules.sleep_speed;
    const embed_i64 speeds[3] = {rigid->hspeed[row], rigid->vspeed[row], rigid->turn[row]};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if ((speeds[at] > most) || (speeds[at] < -most))
        {
            return 0u;
        }
    }
    if ((rigid->force_x[row] | rigid->force_y[row] | rigid->torque[row]) != 0)
    {
        return 0u;
    }
    // each square is below 2^62, and the sum of two fits a word without a sign
    const embed_u64 squares = (embed_u64)(speeds[0] * speeds[0]) + (embed_u64)(speeds[1] * speeds[1]);
    return (unsigned int)(squares <= (embed_u64)(most * most));
}

// the islands of the step, each row with the lowest row of its island
static void islands_made(PhysicsRigid *rigid)
{
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        rigid->island[row] = row;
    }
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        const PhysicsRigidContact *const contact = &rigid->contact[at];
        if ((island_touches(contact) != 0u) && (rigid->type[contact->one] != PHYSICS_RIGID_STATIC) &&
            (rigid->type[contact->other] != PHYSICS_RIGID_STATIC))
        {
            rigid_joined(rigid, contact->one, contact->other);
        }
    }
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        rigid->island[row] = island_first(rigid, row);
    }
}

void rigid_islands_rested(PhysicsRigid *rigid)
{
    rigid_touched_woken(rigid);
    islands_made(rigid);
    const unsigned int steps = rigid->rules.sleep_steps;
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        s_restless[row] = (unsigned int)(steps == 0u);
    }
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        if (rigid_active(rigid, row) != 0u)
        {
            rigid->rest[row] = (island_rests(rigid, row) != 0u) ? (rigid->rest[row] + 1u) : 0u;
            const int ready = ((rigid->flags[row] & PHYSICS_RIGID_SLEEPS) != 0u) && (rigid->rest[row] >= steps);
            s_restless[rigid->island[row]] |= ready ? 0u : 1u;
        }
    }
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        if ((rigid_active(rigid, row) != 0u) && (s_restless[rigid->island[row]] == 0u))
        {
            rigid->flags[row] |= PHYSICS_RIGID_ASLEEP;
            rigid->hspeed[row] = 0;
            rigid->vspeed[row] = 0;
            rigid->turn[row] = 0;
        }
    }
}
