// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_effector.c: the forces of the areas, the fluids and the points, and the contacts of the platforms. The forces
// go by the contacts of the last step. The contacts of two bodies stand together in their table. An effector
// pushes a collider at the first contact of the two alone.
//
// A platform marks a contact that passes. The mark stays until the two part. The table of the parts is static at the
// bound of the rows, as a world steps on one thread
#include "physics_effector.h"
#include "memoria_operor/memoria_operor.h"
#include "physics_rigid_internal.h"

#define EFFECTOR_FINE (1LL << PHYSICS_FINE_SHIFT)
// pi over 360 times 2^14 in 40 bits of fraction, which takes degrees in 16.16 to a half of them in radians in 2.30
#define EFFECTOR_HALF_RADIANS 157205283378410LL
// a unit of a distance is 100 pixels
#define EFFECTOR_UNIT 100

// the parts of the speeds that the rows keep with no effector
typedef struct
{
    embed_i64 linear[PHYSICS_RIGID_BODIES];
    embed_i64 angular[PHYSICS_RIGID_BODIES];
} EffectorParts;

static EffectorParts s_parts;

// An effector and the collider that it touches: its place in the table, or PHYSICS_NO_EFFECTOR for none. Then come the
// row and the surface of the effector, and those of the target with the piece that touches
typedef struct
{
    unsigned int effector;
    unsigned int row;
    unsigned int surface;
    unsigned int target;
    unsigned int target_surface;
    unsigned int target_piece;
} EffectorTouch;

// the place of the piece of the side `side` of the contact in its body, from the key of the contact
static unsigned int contact_place(const PhysicsRigidContact *contact, unsigned int side)
{
    return (side == 0u) ? (contact->pieces >> 16u) : (contact->pieces & 0xffffu);
}

const PhysicsPiece *rigid_contact_piece(const PhysicsRigid *rigid, const PhysicsRigidContact *contact,
                                        unsigned int side)
{
    return rigid_piece(rigid, (side == 0u) ? contact->one : contact->other, contact_place(contact, side));
}

// whether the two pieces of a contact of the last step still stand in their bodies
static int contact_stands(const PhysicsRigid *rigid, const PhysicsRigidContact *contact)
{
    int stands = 1;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const unsigned int row = (side == 0u) ? contact->one : contact->other;
        const unsigned int pieces = (row == PHYSICS_RIGID_GROUND) ? rigid->fixed_count : rigid->piece_count[row];
        stands = stands && (contact_place(contact, side) < pieces);
    }
    return stands;
}

const PhysicsEffector *rigid_effector(const PhysicsRigid *rigid, const PhysicsSurface *surface, unsigned int kind)
{
    if ((rigid->effectors == EMBED_NULL) || (surface->effector == PHYSICS_NO_EFFECTOR))
    {
        return EMBED_NULL;
    }
    const PhysicsEffector *const effector = &rigid->effectors[surface->effector];
    return (effector->kind == kind) ? effector : EMBED_NULL;
}

embed_i64 rigid_varied(const PhysicsRigid *rigid, unsigned int effector, embed_u32 serial, embed_i64 variation)
{
    // The low bits of the step give another number in each step. Each round takes one more value into the sequence
    embed_u32 value = (embed_u32)(rigid->step & PHYSICS_LOW_MASK);
    value = (value * 1664525u) + 1013904223u;
    value = ((value ^ serial) * 1664525u) + 1013904223u;
    value = ((value ^ effector) * 1664525u) + 1013904223u;
    return physics_scaled(variation, (embed_i64)(value >> 16u), 16u);
}

// the effector of the side `side` of the contact, 0 for its first body, and the collider that it touches. Only an
// effector with a force on a dynamic body counts
static EffectorTouch effector_touch(const PhysicsRigid *rigid, const PhysicsRigidContact *contact, unsigned int side)
{
    const unsigned int target = (side == 0u) ? contact->other : contact->one;
    EffectorTouch touch = {.effector = PHYSICS_NO_EFFECTOR};
    if (!contact_stands(rigid, contact))
    {
        return touch;
    }
    const unsigned int surface = rigid_contact_piece(rigid, contact, side)->surface;
    const unsigned int effector = rigid->surfaces[surface].effector;
    if ((effector == PHYSICS_NO_EFFECTOR) || (rigid->type[target] != PHYSICS_RIGID_DYNAMIC) ||
        (rigid->effectors[effector].kind > PHYSICS_EFFECTOR_POINT) ||
        ((contact->state & PHYSICS_CONTACT_TOUCHES) == 0u))
    {
        return touch;
    }
    touch.effector = effector;
    touch.row = (side == 0u) ? contact->one : contact->other;
    touch.surface = surface;
    touch.target = target;
    touch.target_surface = rigid_contact_piece(rigid, contact, 1u - side)->surface;
    touch.target_piece = contact_place(contact, 1u - side);
    return touch;
}

// What a contact of the same two bodies from the place `from` up to the place `to` has in common with `touch` on the
// side `side`. The answer is 0 for nothing, 1 for the effector, 2 for the collider too, and 3 for its piece too
static unsigned int effector_shared(const PhysicsRigid *rigid, unsigned int from, unsigned int to,
                                    const EffectorTouch *touch, unsigned int side)
{
    unsigned int most = 0u;
    for (unsigned int at = from; at < to; at += 1u)
    {
        const EffectorTouch other = effector_touch(rigid, &rigid->contact[at], side);
        const unsigned int effector = (unsigned int)(other.effector == touch->effector);
        const unsigned int surface = effector & (unsigned int)(other.target_surface == touch->target_surface);
        const unsigned int shared =
            effector + surface + (surface & (unsigned int)(other.target_piece == touch->target_piece));
        most = (shared > most) ? shared : most;
    }
    return most;
}

// the mass of `mass` added to `sum`, with the center of the two
static void effector_mass_added(PhysicsHullMass *sum, const PhysicsHullMass *mass)
{
    embed_i64 whole = sum->mass + mass->mass;
    embed_i64 part = mass->mass;
    if (whole == 0)
    {
        return;
    }
    // the two give up the same bits, and a part below 2^32 times 2^30 fits 62 bits
    while (whole >= (1LL << 32u))
    {
        whole /= 2;
        part /= 2;
    }
    const embed_i64 share = (part * EFFECTOR_FINE) / whole;
    sum->mass += mass->mass;
    // the center lies between the two centers, and thus it fits 32 bits
    sum->x += (embed_i32)physics_scaled((embed_i64)mass->x - (embed_i64)sum->x, share, PHYSICS_FINE_SHIFT);
    sum->y += (embed_i32)physics_scaled((embed_i64)mass->y - (embed_i64)sum->y, share, PHYSICS_FINE_SHIFT);
}

// The place of the collider with the surface `surface` of the row `row` from the center of the row, into `place`. It is
// the center of the mass of its pieces at one density. Where they have none, it is the middle of their box
static void effector_collider(const PhysicsRigid *rigid, unsigned int row, unsigned int surface, embed_i64 *place)
{
    const unsigned int pieces = (row == PHYSICS_RIGID_GROUND) ? rigid->fixed_count : rigid->piece_count[row];
    PhysicsHullMass sum = {0};
    PhysicsBox all = {.left = 1, .right = 0};
    for (unsigned int at = 0u; at < pieces; at += 1u)
    {
        const PhysicsPiece *const piece = rigid_piece(rigid, row, at);
        if (piece->surface != surface)
        {
            continue;
        }
        PhysicsHullMass mass;
        PhysicsBox box;
        (void)EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &piece->hull, .density = PHYSICS_ONE,
                         .mass_out = &mass);
        EMBED_CALL(physics_hull.boxed, PhysicsHullCfg, .hull = &piece->hull, .box_out = &box);
        effector_mass_added(&sum, &mass);
        const int first = all.left > all.right;
        all.left = (first || (box.left < all.left)) ? box.left : all.left;
        all.top = (first || (box.top < all.top)) ? box.top : all.top;
        all.right = (first || (box.right > all.right)) ? box.right : all.right;
        all.bottom = (first || (box.bottom > all.bottom)) ? box.bottom : all.bottom;
    }
    const embed_i64 middle_x = ((embed_i64)all.left + (embed_i64)all.right) / 2;
    const embed_i64 middle_y = ((embed_i64)all.top + (embed_i64)all.bottom) / 2;
    rigid_turned(rigid, row, ((sum.mass != 0) ? sum.x : middle_x) - rigid->center_x[row],
                 ((sum.mass != 0) ? sum.y : middle_y) - rigid->center_y[row], place);
}

// the force `x`, `y` in 39.24 on the row `row` at the place `at_x`, `at_y` from its center in 16.16
static void effector_put(PhysicsRigid *rigid, unsigned int row, embed_i64 x, embed_i64 y, embed_i64 at_x,
                         embed_i64 at_y)
{
    rigid->force_x[row] += x;
    rigid->force_y[row] += y;
    rigid->torque[row] += physics_scaled(y, at_x, 16u) - physics_scaled(x, at_y, 16u);
}

// The force of `effector` at its angle, with its variation for the target of `touch`, into `force`. The angle is that
// of the room, or it turns with the row of the effector where `turns` is 1
static void effector_angled(const PhysicsRigid *rigid, const EffectorTouch *touch, int turns, embed_i64 *force)
{
    const PhysicsEffector *const effector = &rigid->effectors[touch->effector];
    const embed_i64 size =
        effector->force_magnitude +
        rigid_varied(rigid, touch->effector, rigid->serial[touch->target], effector->force_variation);
    // an angle goes counterclockwise, and y goes down on the screen
    embed_i64 way[2] = {physics_cosine(effector->force_angle), -physics_sine(effector->force_angle)};
    if (turns)
    {
        rigid_turned(rigid, touch->row, way[0], way[1], way);
    }
    force[0] = physics_scaled(size, way[0], PHYSICS_FINE_SHIFT);
    force[1] = physics_scaled(size, way[1], PHYSICS_FINE_SHIFT);
}

static void effector_area(PhysicsRigid *rigid, const EffectorTouch *touch)
{
    const PhysicsEffector *const effector = &rigid->effectors[touch->effector];
    embed_i64 force[2];
    embed_i64 place[2] = {0, 0};
    effector_angled(rigid, touch, effector->global_angle == 0u, force);
    if (effector->target_rigidbody == 0u)
    {
        effector_collider(rigid, touch->target, touch->target_surface, place);
    }
    effector_put(rigid, touch->target, force[0], force[1], place[0], place[1]);
}

static void effector_point(PhysicsRigid *rigid, const EffectorTouch *touch)
{
    const PhysicsEffector *const effector = &rigid->effectors[touch->effector];
    embed_i64 source[2];
    embed_i64 place[2] = {0, 0};
    if (effector->source_rigidbody != 0u)
    {
        // the place of the body is that of its instance
        rigid_turned(rigid, touch->row, -(embed_i64)rigid->center_x[touch->row],
                     -(embed_i64)rigid->center_y[touch->row], source);
    }
    else
    {
        effector_collider(rigid, touch->row, touch->surface, source);
    }
    if (effector->target_rigidbody == 0u)
    {
        effector_collider(rigid, touch->target, touch->target_surface, place);
    }
    const embed_i64 across = rigid_way(rigid->x[touch->target], rigid->x[touch->row]) + place[0] - source[0];
    const embed_i64 down = rigid_way(rigid->y[touch->target], rigid->y[touch->row]) + place[1] - source[1];
    embed_i64 unit[2];
    const embed_i64 length = physics_unit(across, down, unit);
    if (length == 0)
    {
        // two points at one place have the unit up on the screen, as two circles have it
        unit[1] = -EFFECTOR_FINE;
    }
    // a distance under 1 unit counts as 1 unit, and thus the force never passes its magnitude
    const embed_i64 units = physics_scaled(length, effector->distance_scale, 16u) / EFFECTOR_UNIT;
    const embed_i64 distance = (units > PHYSICS_ONE) ? units : PHYSICS_ONE;
    // the inverse of a distance of 1 or more is 1 at most, in 2.30
    const embed_i64 inverse = (EFFECTOR_FINE * PHYSICS_ONE) / distance;
    embed_i64 size = effector->force_magnitude +
                     rigid_varied(rigid, touch->effector, rigid->serial[touch->target], effector->force_variation);
    for (unsigned int power = 0u; power < effector->force_mode; power += 1u)
    {
        size = physics_scaled(size, inverse, PHYSICS_FINE_SHIFT);
    }
    effector_put(rigid, touch->target, physics_scaled(size, unit[0], PHYSICS_FINE_SHIFT),
                 physics_scaled(size, unit[1], PHYSICS_FINE_SHIFT), place[0], place[1]);
}

// The forces of a fluid on the collider of `touch`, whose first contact is at the place `first` of the table. The part
// of the collider under the level takes the weight of the fluid in its place, against the gravity, and then the flow
static void effector_fluid(PhysicsRigid *rigid, const EffectorTouch *touch, unsigned int side, unsigned int first)
{
    const PhysicsEffector *const effector = &rigid->effectors[touch->effector];
    const unsigned int target = touch->target;
    const PhysicsRigidContact *const start = &rigid->contact[first];
    embed_i64 place[2];
    rigid_turned(rigid, touch->row, -(embed_i64)rigid->center_x[touch->row], -(embed_i64)rigid->center_y[touch->row],
                 place);
    // the level counts from the center of the target, as its pieces do. It stays inside 32 bits
    const embed_i32 level =
        rigid_edge(rigid_way(rigid->y[touch->row], rigid->y[target]), place[1] + (embed_i64)effector->surface_level);
    PhysicsHullMass sum = {0};
    for (unsigned int at = first; (at < rigid->contacts) && (rigid->contact[at].serial_one == start->serial_one) &&
                                  (rigid->contact[at].serial_other == start->serial_other);
         at += 1u)
    {
        const EffectorTouch other = effector_touch(rigid, &rigid->contact[at], side);
        if ((other.effector != touch->effector) || (other.target_surface != touch->target_surface) ||
            (effector_shared(rigid, first, at, &other, side) == 3u))
        {
            continue;
        }
        PhysicsHull hull;
        PhysicsHullMass mass;
        rigid_hull_placed(rigid, target, &rigid_piece(rigid, target, other.target_piece)->hull, 0, 0, &hull);
        EMBED_CALL(physics_effector_sunk, PhysicsEffectorCfg, .hull = &hull, .level = level,
                   .density = effector->density, .mass_out = &mass);
        effector_mass_added(&sum, &mass);
    }
    if (sum.mass == 0)
    {
        return;
    }
    const embed_i64 pull_x = physics_scaled(rigid->rules.gravity_x, rigid->gravity_scale[target], 16u);
    const embed_i64 pull_y = physics_scaled(rigid->rules.gravity_y, rigid->gravity_scale[target], 16u);
    embed_i64 flow[2];
    effector_angled(rigid, touch, 0, flow);
    // a mass in 31.32 times a pull in 16.16 over 2^24 is a force in 39.24
    effector_put(rigid, target, flow[0] - physics_scaled(sum.mass, pull_x, 24u),
                 flow[1] - physics_scaled(sum.mass, pull_y, 24u), sum.x, sum.y);
}

void physics_effector_forced(const PhysicsEffectorCfg *args)
{
    PhysicsRigid *const rigid = args->rigid;
    const embed_word bytes = rigid->count * EMBED_SIZEOF(embed_i64);
    (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_parts.linear, .src = rigid->linear_kept, .bytes = bytes);
    (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_parts.angular, .src = rigid->angular_kept, .bytes = bytes);
    unsigned int first = 0u;
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        const PhysicsRigidContact *const contact = &rigid->contact[at];
        const int same = (rigid->contact[first].serial_one == contact->serial_one) &&
                         (rigid->contact[first].serial_other == contact->serial_other);
        first = same ? first : at;
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const EffectorTouch touch = effector_touch(rigid, contact, side);
            const unsigned int shared =
                (touch.effector != PHYSICS_NO_EFFECTOR) ? effector_shared(rigid, first, at, &touch, side) : 3u;
            if (shared == 0u)
            {
                const PhysicsEffector *const effector = &rigid->effectors[touch.effector];
                rigid->linear_kept[touch.target] =
                    physics_scaled(rigid->linear_kept[touch.target], effector->linear_kept, PHYSICS_FINE_SHIFT);
                rigid->angular_kept[touch.target] =
                    physics_scaled(rigid->angular_kept[touch.target], effector->angular_kept, PHYSICS_FINE_SHIFT);
            }
            if (shared >= 2u)
            {
                continue;
            }
            switch (rigid->effectors[touch.effector].kind)
            {
            case PHYSICS_EFFECTOR_AREA:
                effector_area(rigid, &touch);
                break;
            case PHYSICS_EFFECTOR_BUOYANCY:
                effector_fluid(rigid, &touch, side, at);
                break;
            default:
                effector_point(rigid, &touch);
                break;
            }
        }
    }
}

void rigid_effectors_ended(PhysicsRigid *rigid)
{
    const embed_word bytes = rigid->count * EMBED_SIZEOF(embed_i64);
    (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rigid->linear_kept, .src = s_parts.linear, .bytes = bytes);
    (void)EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rigid->angular_kept, .src = s_parts.angular, .bytes = bytes);
}

// the way up of the platform `effector` of the row `row` in 2.30 into `up`
static void platform_up(const PhysicsRigid *rigid, const PhysicsEffector *effector, unsigned int row, embed_i64 *up)
{
    // the way up of the screen, turned counterclockwise by the offset and then with the row
    rigid_turned(rigid, row, -physics_sine(effector->up_offset), -physics_cosine(effector->up_offset), up);
}

unsigned int physics_effector_solid(const PhysicsEffectorCfg *args)
{
    const PhysicsRigid *const rigid = args->rigid;
    const PhysicsRigidContact *const contact = args->contact;
    const int first = contact->one == args->row;
    const unsigned int body = first ? contact->other : contact->one;
    const embed_i64 sign = first ? 1 : -1;
    embed_i64 up[2];
    platform_up(rigid, args->effector, args->row, up);
    const embed_i64 rise = sign * (physics_scaled(contact->normal_x, up[0], PHYSICS_FINE_SHIFT) +
                                   physics_scaled(contact->normal_y, up[1], PHYSICS_FINE_SHIFT));
    if ((args->effector->one_way == 0u) || (rise >= args->effector->surface_cosine))
    {
        return 1u;
    }
    const embed_i64 speed = physics_scaled(rigid->hspeed[body] - rigid->hspeed[args->row], up[0], PHYSICS_FINE_SHIFT) +
                            physics_scaled(rigid->vspeed[body] - rigid->vspeed[args->row], up[1], PHYSICS_FINE_SHIFT);
    return (unsigned int)(speed < 0);
}

void rigid_contact_passed(PhysicsRigidContact *contact)
{
    contact->state = (contact->state | PHYSICS_CONTACT_PASSES) & ~PHYSICS_CONTACT_HIT;
    for (unsigned int point = 0u; point < contact->count; point += 1u)
    {
        contact->point[point].normal = 0;
        contact->point[point].tangent = 0;
    }
}

unsigned int rigid_contact_passes(PhysicsRigid *rigid, const PhysicsRigidContact *contact,
                                  const PhysicsSurface *surface, const PhysicsSurface *other_surface)
{
    const PhysicsEffector *const platform = rigid_effector(rigid, surface, PHYSICS_EFFECTOR_PLATFORM);
    const PhysicsEffector *const other = rigid_effector(rigid, other_surface, PHYSICS_EFFECTOR_PLATFORM);
    const unsigned int passes = (platform != EMBED_NULL)
                                    ? (1u - EMBED_CALL(physics_effector_solid, PhysicsEffectorCfg, .rigid = rigid,
                                                       .effector = platform, .contact = contact, .row = contact->one))
                                    : 0u;
    const unsigned int other_passes =
        (other != EMBED_NULL) ? (1u - EMBED_CALL(physics_effector_solid, PhysicsEffectorCfg, .rigid = rigid,
                                                 .effector = other, .contact = contact, .row = contact->other))
                              : 0u;
    return passes | other_passes;
}

void rigid_contact_sides(const PhysicsRigid *rigid, PhysicsRigidContact *contact, const PhysicsSurface *surface,
                         unsigned int row)
{
    const PhysicsEffector *const belt = rigid_effector(rigid, surface, PHYSICS_EFFECTOR_SURFACE);
    const PhysicsEffector *const platform = rigid_effector(rigid, surface, PHYSICS_EFFECTOR_PLATFORM);
    int friction = (belt == EMBED_NULL) || (belt->friction != 0u);
    int bounce = (belt == EMBED_NULL) || (belt->bounce != 0u);
    if ((platform != EMBED_NULL) && (platform->side_cosine < EFFECTOR_FINE))
    {
        embed_i64 up[2];
        platform_up(rigid, platform, row, up);
        // the unit against the way to the right of the platform, a quarter turn after its way up
        const embed_i64 across = physics_scaled(contact->normal_y, up[0], PHYSICS_FINE_SHIFT) -
                                 physics_scaled(contact->normal_x, up[1], PHYSICS_FINE_SHIFT);
        const int side = ((across < 0) ? -across : across) >= platform->side_cosine;
        friction = !side || (platform->side_friction != 0u);
        bounce = !side || (platform->side_bounce != 0u);
    }
    contact->friction = friction ? contact->friction : 0;
    contact->bounciness = bounce ? contact->bounciness : 0;
}

// 1 where the contact passes a platform with the grouping
static unsigned int platform_grouped(const PhysicsRigid *rigid, const PhysicsRigidContact *contact)
{
    unsigned int grouped = 0u;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const PhysicsSurface *const surface = &rigid->surfaces[rigid_contact_piece(rigid, contact, side)->surface];
        const PhysicsEffector *const platform = rigid_effector(rigid, surface, PHYSICS_EFFECTOR_PLATFORM);
        grouped |= (platform != EMBED_NULL) ? platform->one_way_grouping : 0u;
    }
    return ((contact->state & PHYSICS_CONTACT_PASSES) != 0u) ? grouped : 0u;
}

void rigid_contacts_grouped(PhysicsRigid *rigid)
{
    unsigned int first = 0u;
    while (first < rigid->contacts)
    {
        const PhysicsRigidContact *const start = &rigid->contact[first];
        unsigned int grouped = 0u;
        unsigned int end = first;
        while ((end < rigid->contacts) && (rigid->contact[end].serial_one == start->serial_one) &&
               (rigid->contact[end].serial_other == start->serial_other))
        {
            grouped |= platform_grouped(rigid, &rigid->contact[end]);
            end += 1u;
        }
        for (unsigned int at = first; (grouped != 0u) && (at < end); at += 1u)
        {
            if ((rigid->contact[at].state & PHYSICS_CONTACT_TRIGGER) == 0u)
            {
                rigid_contact_passed(&rigid->contact[at]);
            }
        }
        first = end;
    }
}

embed_i64 physics_effector_arc_cosine(const PhysicsEffectorCfg *args)
{
    // a half of 360 degrees is pi in 2.30
    const embed_i64 half = physics_scaled(args->arc, EFFECTOR_HALF_RADIANS, 40u);
    const embed_i64 back = PHYSICS_PI_FINE - half;
    const embed_i64 near = (half < back) ? half : back;
    const embed_i64 sign = (half < back) ? 1 : -1;
    if (near > (PHYSICS_HALF_PI_FINE / 2))
    {
        return sign * physics_sine_fine(PHYSICS_HALF_PI_FINE - near);
    }
    // 1 less two squares of the sine of the half keeps the bits of a small angle
    const embed_i64 sine = physics_sine_fine(near / 2);
    return sign * (EFFECTOR_FINE - physics_scaled(2 * sine, sine, PHYSICS_FINE_SHIFT));
}
