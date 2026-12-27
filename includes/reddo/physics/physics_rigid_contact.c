// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_contact.c: the solver of the contacts. Each point has a mass along the normal and along the tangent,
// from the inverses of its two bodies. A pass takes the contacts one by one in the order of their keys. An impulse
// along the normal stops the speed of the two into each other. An impulse along the tangent is the friction, inside a
// share of it.
//
// An overlap goes by a soft spring that turns once in 8 substeps with a damping of 10. A pass with no push then takes
// the speed of that spring off, and thus a body does not jump out of an overlap. The bounce goes in once, after the
// substeps. A surface effector takes the bodies along by an impulse of its own beside the friction
#include "memoria_operor/memoria_operor.h"
#include "physics_effector.h"
#include "physics_rigid_internal.h"

// The softness of a contact in 2.30: the push rate for each step, and the part of the mass that a pass takes. The last
// one is the part of the impulse that a pass gives back
#define RIGID_PUSH_RATE 162289863LL
#define RIGID_MASS_PART 1011764717LL
#define RIGID_IMPULSE_PART 61977107LL

// What a surface effector does at the points of a contact. `speed` is the speed of the second body along the tangent
// against the first one, in 16.16 pixels for each step. `centered` is 1 for a body that takes the force at its center.
// Then come the masses of the points in 33.30, and the impulses of one substep and their most in 39.24
typedef struct
{
    embed_i64 speed;
    unsigned int centered[2];
    embed_i64 mass[PHYSICS_CONTACT_POINTS];
    embed_i64 most[PHYSICS_CONTACT_POINTS];
    embed_i64 impulse[PHYSICS_CONTACT_POINTS];
} ContactBelt;

// the belts of the contacts of the step, by the place of the contact
static ContactBelt s_belts[PHYSICS_RIGID_CONTACTS];

// the kept contacts of the step while the table of the step before still gives its own
static PhysicsRigidKept s_kept[PHYSICS_RIGID_CONTACTS];

// whether a body of the contact is awake
static int contact_awake(const PhysicsRigid *rigid, const PhysicsRigidContact *contact)
{
    return (rigid_active(rigid, contact->one) | rigid_active(rigid, contact->other)) != 0u;
}

// whether the contact has an awake body, and points that take a force on one side at least. A contact that passes takes
// none
static int contact_solves(const PhysicsRigid *rigid, const PhysicsRigidContact *contact)
{
    const unsigned int free = PHYSICS_CONTACT_ONE_FREE | PHYSICS_CONTACT_OTHER_FREE;
    const unsigned int passes = contact->state & PHYSICS_CONTACT_PASSES;
    return (contact->count != 0u) && ((contact->state & free) != free) && (passes == 0u) &&
           contact_awake(rigid, contact);
}

// the inverse of the mass that the two sides of the contact show along the unit at their arms, in 31.32. A side that
// takes no force has none
static embed_i64 contact_inverse(const PhysicsRigid *rigid, const PhysicsRigidContact *contact, embed_i64 unit_x,
                                 embed_i64 unit_y, embed_i64 arm_one, embed_i64 arm_other)
{
    const embed_i64 one = ((contact->state & PHYSICS_CONTACT_ONE_FREE) != 0u)
                              ? 0
                              : rigid_inverse(rigid, contact->one, unit_x, unit_y, arm_one);
    const embed_i64 other = ((contact->state & PHYSICS_CONTACT_OTHER_FREE) != 0u)
                                ? 0
                                : rigid_inverse(rigid, contact->other, unit_x, unit_y, arm_other);
    return one + other;
}

// the mass in 33.30 of an inverse in 31.32, 0 for an inverse of 0
static embed_i64 contact_mass(embed_i64 inverse)
{
    // 2^62 over an inverse in 31.32 is a mass in 33.30
    return (inverse > 0) ? ((1LL << 62u) / inverse) : 0;
}

// the speed of the second body less that of the first along the unit at their arms, in 16.16 pixels for each step
static embed_i64 contact_speed(const PhysicsRigid *rigid, const PhysicsRigidContact *contact, embed_i64 unit_x,
                               embed_i64 unit_y, embed_i64 arm_one, embed_i64 arm_other)
{
    return rigid_speed(rigid, contact->other, unit_x, unit_y, arm_other) -
           rigid_speed(rigid, contact->one, unit_x, unit_y, arm_one);
}

// the impulse `impulse` along the unit on the second body, and its minus on the first. A side that takes no force stays
static void contact_put(PhysicsRigid *rigid, const PhysicsRigidContact *contact, embed_i64 unit_x, embed_i64 unit_y,
                        embed_i64 arm_one, embed_i64 arm_other, embed_i64 impulse)
{
    if ((contact->state & PHYSICS_CONTACT_ONE_FREE) == 0u)
    {
        rigid_put(rigid, contact->one, unit_x, unit_y, arm_one, -impulse);
    }
    if ((contact->state & PHYSICS_CONTACT_OTHER_FREE) == 0u)
    {
        rigid_put(rigid, contact->other, unit_x, unit_y, arm_other, impulse);
    }
}

// the way from the place of the point on the first body to that on the second along the normal, in 16.16
static embed_i64 contact_line(const PhysicsRigid *rigid, const PhysicsRigidContact *contact,
                              const PhysicsRigidPoint *point)
{
    embed_i64 place[2];
    embed_i64 other_place[2];
    rigid_turned(rigid, contact->one, point->one_x, point->one_y, place);
    rigid_turned(rigid, contact->other, point->other_x, point->other_y, other_place);
    const embed_i64 across = rigid_way(rigid->x[contact->other], rigid->x[contact->one]) + other_place[0] - place[0];
    const embed_i64 down = rigid_way(rigid->y[contact->other], rigid->y[contact->one]) + other_place[1] - place[1];
    return physics_scaled(across, contact->normal_x, PHYSICS_FINE_SHIFT) +
           physics_scaled(down, contact->normal_y, PHYSICS_FINE_SHIFT);
}

// the gap of the point at the places of its bodies now, in 16.16
static embed_i64 contact_gap_now(const PhysicsRigid *rigid, const PhysicsRigidContact *contact,
                                 const PhysicsRigidPoint *point)
{
    return point->separation + contact_line(rigid, contact, point);
}

static void contact_point_prepared(const PhysicsRigid *rigid, const PhysicsRigidContact *contact,
                                   PhysicsRigidPoint *point)
{
    const embed_i64 normal_x = contact->normal_x;
    const embed_i64 normal_y = contact->normal_y;
    embed_i64 place[2];
    embed_i64 other_place[2];
    rigid_turned(rigid, contact->one, point->one_x, point->one_y, place);
    rigid_turned(rigid, contact->other, point->other_x, point->other_y, other_place);
    // the tangent is the normal a quarter turn on, -normal_y, normal_x
    point->arm_one = rigid_arm(rigid, contact->one, place[0], place[1], normal_x, normal_y);
    point->arm_other = rigid_arm(rigid, contact->other, other_place[0], other_place[1], normal_x, normal_y);
    point->slide_one = rigid_arm(rigid, contact->one, place[0], place[1], -normal_y, normal_x);
    point->slide_other = rigid_arm(rigid, contact->other, other_place[0], other_place[1], -normal_y, normal_x);
    point->mass_normal =
        contact_mass(contact_inverse(rigid, contact, normal_x, normal_y, point->arm_one, point->arm_other));
    point->mass_tangent =
        contact_mass(contact_inverse(rigid, contact, -normal_y, normal_x, point->slide_one, point->slide_other));
    point->speed_before = contact_speed(rigid, contact, normal_x, normal_y, point->arm_one, point->arm_other);
    // the line is the rest of two rounds, near 0, and thus the gap without it fits 32 bits
    point->separation -= (embed_i32)contact_line(rigid, contact, point);
}

// The belt of the contact from the surface effectors of its two sides, into `belt`. A side with one moves the other
// side. The impulses of a step at the scale 1 take the speed of the belt whole
static void contact_belted(const PhysicsRigid *rigid, const PhysicsRigidContact *contact, ContactBelt *belt)
{
    embed_i64 scale = 0;
    *belt = (ContactBelt){0};
    for (unsigned int side = 0u; (rigid->effectors != EMBED_NULL) && (side < 2u); side += 1u)
    {
        const PhysicsSurface *const surface = &rigid->surfaces[rigid_contact_piece(rigid, contact, side)->surface];
        const PhysicsEffector *const effector = rigid_effector(rigid, surface, PHYSICS_EFFECTOR_SURFACE);
        const unsigned int target = (side == 0u) ? contact->other : contact->one;
        if (effector == EMBED_NULL)
        {
            continue;
        }
        belt->speed +=
            effector->speed + rigid_varied(rigid, surface->effector, rigid->serial[target], effector->speed_variation);
        belt->centered[1u - side] = 1u - effector->contact_force;
        scale = (effector->force_scale > scale) ? effector->force_scale : scale;
    }
    const embed_i64 size = (belt->speed < 0) ? -belt->speed : belt->speed;
    const embed_i64 parts = RIGID_SUBSTEPS * (embed_i64)(contact->count + (unsigned int)(contact->count == 0u));
    for (unsigned int point = 0u; (scale != 0) && (point < contact->count); point += 1u)
    {
        const embed_i64 arm_one = (belt->centered[0] != 0u) ? 0 : contact->point[point].slide_one;
        const embed_i64 arm_other = (belt->centered[1] != 0u) ? 0 : contact->point[point].slide_other;
        belt->mass[point] =
            contact_mass(contact_inverse(rigid, contact, -contact->normal_y, contact->normal_x, arm_one, arm_other));
        // a mass in 33.30 times a speed in 16.16 over 2^22 is an impulse in 39.24
        belt->most[point] = physics_scaled(physics_scaled(belt->mass[point], size, 22u), scale, 16u) / parts;
    }
}

void rigid_contacts_prepared(PhysicsRigid *rigid)
{
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        PhysicsRigidContact *const contact = &rigid->contact[at];
        unsigned int fast = 0u;
        for (unsigned int point = 0u; point < contact->count; point += 1u)
        {
            contact_point_prepared(rigid, contact, &contact->point[point]);
            fast |= (unsigned int)(contact->point[point].speed_before < -(embed_i64)rigid->rules.hit_speed);
        }
        contact->state &= (fast != 0u) ? ~0u : ~PHYSICS_CONTACT_HIT;
        contact_belted(rigid, contact, &s_belts[at]);
    }
}

// The arms at which the turns of the two bodies count as speeds at one lever from their centers, into `arms`. The
// answer is that lever, as a power of 2 in pixels. An impulse there times the lever is an impulse about the center
static unsigned int contact_lever(const PhysicsRigid *rigid, const PhysicsRigidContact *contact, embed_i64 *arms)
{
    const unsigned int reach = rigid->reach[contact->one];
    const unsigned int other_reach = rigid->reach[contact->other];
    const int turns = rigid->inverse_turn[contact->one] > 0;
    const int other_turns = rigid->inverse_turn[contact->other] > 0;
    const unsigned int nearer = (reach < other_reach) ? reach : other_reach;
    const unsigned int lever = (turns && other_turns) ? nearer : (turns ? reach : other_reach);
    // a reach is 15 at most, as a room has 32768 pixels, and thus each arm is from 2^15 to 2^45
    arms[0] = 1LL << ((PHYSICS_FINE_SHIFT + lever) - reach);
    arms[1] = 1LL << ((PHYSICS_FINE_SHIFT + lever) - other_reach);
    return lever;
}

// the impulse `impulse` of the belt at the point `at` of the contact. An impulse of 0 changes no speed
static void contact_belt_put(PhysicsRigid *rigid, const PhysicsRigidContact *contact, const ContactBelt *belt,
                             unsigned int at, embed_i64 impulse)
{
    if (impulse == 0)
    {
        return;
    }
    contact_put(rigid, contact, -contact->normal_y, contact->normal_x,
                (belt->centered[0] != 0u) ? 0 : contact->point[at].slide_one,
                (belt->centered[1] != 0u) ? 0 : contact->point[at].slide_other, impulse);
}

void rigid_contacts_warmed(PhysicsRigid *rigid)
{
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        const PhysicsRigidContact *const contact = &rigid->contact[at];
        const unsigned int points = contact_solves(rigid, contact) ? contact->count : 0u;
        for (unsigned int each = 0u; each < points; each += 1u)
        {
            const PhysicsRigidPoint *const point = &contact->point[each];
            contact_put(rigid, contact, contact->normal_x, contact->normal_y, point->arm_one, point->arm_other,
                        point->normal);
            contact_put(rigid, contact, -contact->normal_y, contact->normal_x, point->slide_one, point->slide_other,
                        point->tangent);
            contact_belt_put(rigid, contact, &s_belts[at], each, s_belts[at].impulse[each]);
        }
        if ((points != 0u) && (contact->rolling > 0))
        {
            embed_i64 arms[2];
            (void)contact_lever(rigid, contact, arms);
            contact_put(rigid, contact, 0, 0, arms[0], arms[1], contact->roll);
        }
    }
}

// the impulse along the normal goes to `next`, 0 at the least
static void contact_normal_put(PhysicsRigid *rigid, const PhysicsRigidContact *contact, PhysicsRigidPoint *point,
                               embed_i64 next)
{
    const embed_i64 kept = (next > 0) ? next : 0;
    const embed_i64 change = kept - point->normal;
    point->normal = kept;
    point->most = (kept > point->most) ? kept : point->most;
    contact_put(rigid, contact, contact->normal_x, contact->normal_y, point->arm_one, point->arm_other, change);
}

static void contact_normal(PhysicsRigid *rigid, const PhysicsRigidContact *contact, PhysicsRigidPoint *point, int push)
{
    const embed_i64 gap = contact_gap_now(rigid, contact, point);
    const embed_i64 speed =
        contact_speed(rigid, contact, contact->normal_x, contact->normal_y, point->arm_one, point->arm_other);
    const int soft = (gap <= 0) && push;
    const embed_i64 least = -(embed_i64)rigid->rules.contact_speed;
    const embed_i64 rate = physics_scaled(gap, RIGID_PUSH_RATE, PHYSICS_FINE_SHIFT);
    const embed_i64 pushed = (rate > least) ? rate : least;
    // a gap that stays closes in one substep at most. An overlap goes at the push rate, up to the contact speed
    const embed_i64 bias = (gap > 0) ? (gap * RIGID_SUBSTEPS) : (soft ? pushed : 0);
    // a mass in 33.30 times a speed in 16.16 over 2^22 is an impulse in 39.24
    const embed_i64 whole = physics_scaled(speed + bias, point->mass_normal, 22u);
    const embed_i64 given = soft ? (physics_scaled(whole, RIGID_MASS_PART, PHYSICS_FINE_SHIFT) +
                                    physics_scaled(point->normal, RIGID_IMPULSE_PART, PHYSICS_FINE_SHIFT))
                                 : whole;
    contact_normal_put(rigid, contact, point, point->normal - given);
}

// `value` kept inside `most` either way
static embed_i64 contact_bounded(embed_i64 value, embed_i64 most)
{
    const embed_i64 above = (value < most) ? value : most;
    return (above > -most) ? above : -most;
}

static void contact_friction(PhysicsRigid *rigid, const PhysicsRigidContact *contact, PhysicsRigidPoint *point)
{
    const embed_i64 across = -contact->normal_y;
    const embed_i64 down = contact->normal_x;
    const embed_i64 speed = contact_speed(rigid, contact, across, down, point->slide_one, point->slide_other);
    const embed_i64 most = physics_scaled(point->normal, contact->friction, 16u);
    // a mass in 33.30 times a speed in 16.16 over 2^22 is an impulse in 39.24
    const embed_i64 whole = physics_scaled(speed - contact->tangent_speed, point->mass_tangent, 22u);
    const embed_i64 next = contact_bounded(point->tangent - whole, most);
    const embed_i64 change = next - point->tangent;
    point->tangent = next;
    contact_put(rigid, contact, across, down, point->slide_one, point->slide_other, change);
}

// The impulse of the belt at the point `at` of the contact, inside its most either way. A point with no impulse along
// the normal takes none. Most contacts have no belt, and their most is 0
static void contact_belt(PhysicsRigid *rigid, const PhysicsRigidContact *contact, ContactBelt *belt, unsigned int at)
{
    if (belt->most[at] == 0)
    {
        return;
    }
    const embed_i64 speed = contact_speed(rigid, contact, -contact->normal_y, contact->normal_x,
                                          (belt->centered[0] != 0u) ? 0 : contact->point[at].slide_one,
                                          (belt->centered[1] != 0u) ? 0 : contact->point[at].slide_other);
    const embed_i64 most = (contact->point[at].normal > 0) ? belt->most[at] : 0;
    const embed_i64 whole = physics_scaled(speed - belt->speed, belt->mass[at], 22u);
    const embed_i64 next = contact_bounded(belt->impulse[at] - whole, most);
    const embed_i64 change = next - belt->impulse[at];
    belt->impulse[at] = next;
    contact_belt_put(rigid, contact, belt, at, change);
}

// The turn of the second body against the first one, inside `rolling` of the contact times its normal impulse
static void contact_roll(PhysicsRigid *rigid, PhysicsRigidContact *contact)
{
    embed_i64 arms[2];
    const unsigned int lever = contact_lever(rigid, contact, arms);
    embed_i64 normal = 0;
    for (unsigned int point = 0u; point < contact->count; point += 1u)
    {
        normal += contact->point[point].normal;
    }
    const embed_i64 mass = contact_mass(contact_inverse(rigid, contact, 0, 0, arms[0], arms[1]));
    const embed_i64 speed = contact_speed(rigid, contact, 0, 0, arms[0], arms[1]);
    const embed_i64 most = physics_scaled(normal, contact->rolling, 16u + lever);
    // a mass in 33.30 times a speed in 16.16 over 2^22 is an impulse in 39.24
    const embed_i64 next = contact_bounded(contact->roll - physics_scaled(speed, mass, 22u), most);
    const embed_i64 change = next - contact->roll;
    contact->roll = next;
    contact_put(rigid, contact, 0, 0, arms[0], arms[1], change);
}

void rigid_contacts_solved(PhysicsRigid *rigid, int push)
{
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        PhysicsRigidContact *const contact = &rigid->contact[at];
        const unsigned int points = contact_solves(rigid, contact) ? contact->count : 0u;
        for (unsigned int point = 0u; point < points; point += 1u)
        {
            contact_normal(rigid, contact, &contact->point[point], push);
        }
        for (unsigned int point = 0u; point < points; point += 1u)
        {
            contact_friction(rigid, contact, &contact->point[point]);
            contact_belt(rigid, contact, &s_belts[at], point);
        }
        if ((points != 0u) && (contact->rolling > 0))
        {
            contact_roll(rigid, contact);
        }
    }
}

void rigid_contacts_bounced(PhysicsRigid *rigid)
{
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        const PhysicsRigidContact *const contact = &rigid->contact[at];
        const unsigned int points = (contact_solves(rigid, contact) && (contact->bounciness > 0)) ? contact->count : 0u;
        for (unsigned int each = 0u; each < points; each += 1u)
        {
            PhysicsRigidPoint *const point = &rigid->contact[at].point[each];
            if ((point->speed_before >= -(embed_i64)rigid->rules.bounce_speed) || (point->most == 0))
            {
                continue;
            }
            const embed_i64 speed =
                contact_speed(rigid, contact, contact->normal_x, contact->normal_y, point->arm_one, point->arm_other);
            // the speed goes to the minus of the bounce times the speed before the step
            const embed_i64 back = speed + physics_scaled(point->speed_before, contact->bounciness, 16u);
            contact_normal_put(rigid, contact, point, point->normal - physics_scaled(back, point->mass_normal, 22u));
        }
    }
}

// the contact of the step before with the key of `contact`, at the place `from` of its table or past it. Each contact
// that sleeps has one
static unsigned int contact_kept_at(const PhysicsRigid *rigid, const PhysicsRigidContact *contact, unsigned int from)
{
    unsigned int at = from;
    while (((at + 1u) < rigid->kept) && ((rigid->kept_contact[at].serial_one != contact->serial_one) ||
                                         (rigid->kept_contact[at].serial_other != contact->serial_other) ||
                                         (rigid->kept_contact[at].pieces != contact->pieces)))
    {
        at += 1u;
    }
    return at;
}

void rigid_contacts_kept(PhysicsRigid *rigid)
{
    // both tables have the order of the keys, and thus one walk over the older one finds each contact that sleeps
    unsigned int before = 0u;
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        PhysicsRigidContact *const contact = &rigid->contact[at];
        if (!contact_awake(rigid, contact))
        {
            before = contact_kept_at(rigid, contact, before);
            s_kept[at] = rigid->kept_contact[before];
            s_kept[at].state = contact->state;
            continue;
        }
        PhysicsRigidKept kept = {.serial_one = contact->serial_one,
                                 .serial_other = contact->serial_other,
                                 .pieces = contact->pieces,
                                 .count = contact->count};
        for (unsigned int point = 0u; point < contact->count; point += 1u)
        {
            contact->state |= (contact->point[point].most > 0) ? PHYSICS_CONTACT_TOUCHES : 0u;
            kept.feature[point] = contact->point[point].feature;
            kept.normal[point] = contact->point[point].normal;
            kept.tangent[point] = contact->point[point].tangent;
        }
        contact->state &= ((contact->state & PHYSICS_CONTACT_TOUCHES) != 0u) ? ~0u : ~PHYSICS_CONTACT_HIT;
        kept.state = contact->state;
        s_kept[at] = kept;
    }
    rigid->kept = rigid->contacts;
    (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rigid->kept_contact, .src = s_kept,
                     .bytes = rigid->kept * EMBED_SIZEOF(PhysicsRigidKept));
}
