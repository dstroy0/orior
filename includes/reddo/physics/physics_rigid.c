// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid.c: the bodies of a world, massed, moved, pushed and compacted. A substep first adds the gravity and the
// forces to the speeds and takes the damping off. The contacts then solve, and each body moves by a part of its speeds
// and turns. The contacts solve once more with no push, and thus an overlap that goes leaves no speed behind. The
// compaction moves the columns up over each row that goes, and gives the contacts their new rows
#include "physics_rigid.h"
#include "memoria_operor/memoria_operor.h"
#include "physics_effector.h"
#include "physics_rigid_internal.h"

// the most speed of a body on an axis, 16383 pixels for each step
#define RIGID_SPEED_MOST (16383LL * PHYSICS_ONE)
// the bound of an angle in 2.30, past which its whole turns go
#define RIGID_ANGLE_MOST (1LL << 44u)
// the bits of a mass that a moment of its center takes. A place of 31 bits times such a mass fits 62 bits
#define RIGID_MOMENT_MOST (1LL << 31u)
// the most that a half of an inverse in 31.32 is, and the bound of an inertia in 39.24, 2^37 kilograms times square
// pixels
#define RIGID_HALF_INVERSE_MOST (1ULL << 59u)
#define RIGID_INERTIA_MOST (1LL << 61u)
// the columns of a row with 32 bits, and those with 64
#define RIGID_COLUMNS 13u
#define RIGID_LONG_COLUMNS 15u

// The tables of one compaction. `row` is the new row of each row, PHYSICS_RIGID_ROWS for one that goes. `first` is the
// first row of each island after the compaction. `gone` holds the serials of the rows that go, in their order
typedef struct
{
    unsigned int row[PHYSICS_RIGID_ROWS];
    unsigned int first[PHYSICS_RIGID_ROWS];
    embed_u32 gone[PHYSICS_RIGID_BODIES];
    embed_u32 spare[PHYSICS_RIGID_BODIES];
    unsigned int gone_count;
} RigidCompaction;

static RigidCompaction s_compaction;

void physics_rigid_begun(const PhysicsRigidCfg *args)
{
    PhysicsRigid *const rigid = args->rigid;
    (void)EMBED_CALL(memor.set, MemoriaCfg, .dst = rigid, .val = 0, .bytes = EMBED_SIZEOF(*rigid));
    rigid->rules = *args->rules;
    rigid->type[PHYSICS_RIGID_GROUND] = PHYSICS_RIGID_STATIC;
    rigid->flags[PHYSICS_RIGID_GROUND] = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED;
    rigid->serial[PHYSICS_RIGID_GROUND] = PHYSICS_RIGID_GROUND_SERIAL;
    rigid->cosine[PHYSICS_RIGID_GROUND] = 1LL << PHYSICS_FINE_SHIFT;
    rigid->island[PHYSICS_RIGID_GROUND] = PHYSICS_RIGID_GROUND;
}

// The inverse in 31.32 of `mass` in 31.32, 0 for a mass of 0. A mass below 2^-29 kilogram has the inverse of that one,
// and thus the inverses of a contact sum inside 63 bits
static embed_i64 rigid_inverted(embed_i64 mass)
{
    if (mass <= 0)
    {
        return 0;
    }
    // twice the quotient of 2^63 is the inverse in 31.32, within 1. It is 2^60 at most
    const embed_u64 half = (1ULL << 63u) / (embed_u64)mass;
    return (embed_i64)(((half < RIGID_HALF_INVERSE_MOST) ? half : RIGID_HALF_INVERSE_MOST) * 2ULL);
}

// The product of `one` and `other` over 2 to the power `shift`, RIGID_INERTIA_MOST at most. Each is 0 or more, and
// `shift` is from 3 to 63
static embed_i64 rigid_product(embed_i64 one, embed_i64 other, unsigned int shift)
{
    // the product over 2^63 is below this bound where the answer is below 2^61
    const int fits = physics_scaled(one, other, 63u) < (1LL << (shift - 2u));
    return fits ? physics_scaled(one, other, shift) : RIGID_INERTIA_MOST;
}

// the sum of two inertias, RIGID_INERTIA_MOST at most
static embed_i64 rigid_inertia_sum(embed_i64 one, embed_i64 other)
{
    const embed_i64 sum = one + other;
    return (sum < RIGID_INERTIA_MOST) ? sum : RIGID_INERTIA_MOST;
}

// the mass of the piece `at` of the row `row` into `mass`. The answer is 0 where its hull passes the span of a mass
static unsigned int rigid_piece_massed(const PhysicsRigid *rigid, unsigned int row, unsigned int at,
                                       PhysicsHullMass *mass)
{
    const PhysicsPiece *const piece = &rigid->pieces[rigid->piece_first[row] + at];
    const PhysicsSurface *const surface = &rigid->surfaces[piece->surface];
    return EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &piece->hull,
                      .density = (surface->edge != 0u) ? 0 : surface->density, .mass_out = mass);
}

// The sum of the masses of the pieces of the row `row` into `sum`, with their center and the inertia about it. With
// PHYSICS_RIGID_GIVEN_CENTER, the center of the call holds. The answer is 0 where a hull passes the span of a mass
static unsigned int rigid_summed(const PhysicsRigidCfg *args, PhysicsHullMass *sum)
{
    const PhysicsRigid *const rigid = args->rigid;
    const unsigned int row = args->row;
    const unsigned int pieces = rigid->piece_count[row];
    unsigned int whole = 1u;
    PhysicsHullMass mass;
    *sum = (PhysicsHullMass){0};
    for (unsigned int at = 0u; at < pieces; at += 1u)
    {
        whole &= rigid_piece_massed(rigid, row, at, &mass);
        sum->mass += mass.mass;
    }
    // the masses of a moment give up the same bits, and the moments of all of the pieces then fit 62 bits
    unsigned int shift = 0u;
    while ((sum->mass / (1LL << shift)) >= RIGID_MOMENT_MOST)
    {
        shift += 1u;
    }
    embed_i64 parts = 0;
    embed_i64 moment_x = 0;
    embed_i64 moment_y = 0;
    for (unsigned int at = 0u; at < pieces; at += 1u)
    {
        (void)rigid_piece_massed(rigid, row, at, &mass);
        const embed_i64 part = mass.mass / (1LL << shift);
        parts += part;
        moment_x += part * mass.x;
        moment_y += part * mass.y;
    }
    const unsigned int centered = args->given & PHYSICS_RIGID_GIVEN_CENTER;
    const embed_i64 divisor = parts + (embed_i64)(parts == 0);
    // the center lies between the centers of the pieces, and thus it fits 32 bits
    sum->x = (centered != 0u) ? args->center_x : (embed_i32)(moment_x / divisor);
    sum->y = (centered != 0u) ? args->center_y : (embed_i32)(moment_y / divisor);
    for (unsigned int at = 0u; at < pieces; at += 1u)
    {
        (void)rigid_piece_massed(rigid, row, at, &mass);
        const embed_i64 across = (embed_i64)mass.x - (embed_i64)sum->x;
        const embed_i64 down = (embed_i64)mass.y - (embed_i64)sum->y;
        // each side is inside 2^30, and the two squares sum below 2^61. A mass in 31.32 times them over 2^40 is
        // in 39.24
        sum->inertia = rigid_inertia_sum(sum->inertia, mass.inertia);
        sum->inertia =
            rigid_inertia_sum(sum->inertia, rigid_product(mass.mass, (across * across) + (down * down), 40u));
    }
    return whole;
}

// The least power of 2 in pixels at or past each place of the pieces of the row `row` from the center `center_x`,
// `center_y`
static unsigned int rigid_reached(const PhysicsRigid *rigid, unsigned int row, embed_i32 center_x, embed_i32 center_y)
{
    embed_i64 most = 0;
    for (unsigned int at = 0u; at < rigid->piece_count[row]; at += 1u)
    {
        const PhysicsHull *const hull = &rigid->pieces[rigid->piece_first[row] + at].hull;
        for (unsigned int point = 0u; point < hull->count; point += 1u)
        {
            embed_i64 unit[2];
            const embed_i64 way = physics_unit((embed_i64)hull->x[point] - (embed_i64)center_x,
                                               (embed_i64)hull->y[point] - (embed_i64)center_y, unit) +
                                  hull->radius;
            most = (way > most) ? way : most;
        }
    }
    unsigned int reach = 0u;
    while ((1LL << (16u + reach)) < most)
    {
        reach += 1u;
    }
    return reach;
}

unsigned int physics_rigid_massed(const PhysicsRigidCfg *args)
{
    PhysicsRigid *const rigid = args->rigid;
    const unsigned int row = args->row;
    const int dynamic = rigid->type[row] == PHYSICS_RIGID_DYNAMIC;
    PhysicsHullMass sum;
    const unsigned int whole = rigid_summed(args, &sum);
    const embed_i64 mass = ((args->given & PHYSICS_RIGID_GIVEN_MASS) != 0u) ? args->mass : sum.mass;
    // the square pixels in 31.32 that a kilogram of the pieces has in the inertia, and the inertia of the mass there
    const embed_i64 square = rigid_product(sum.inertia, rigid_inverted(sum.mass), 24u);
    const embed_i64 scaled = (mass != sum.mass) ? rigid_product(mass, square, 40u) : sum.inertia;
    const embed_i64 inertia = ((args->given & PHYSICS_RIGID_GIVEN_INERTIA) != 0u) ? args->inertia : scaled;
    if (dynamic && ((whole == 0u) || (mass <= 0) || (inertia >= RIGID_INERTIA_MOST)))
    {
        return 0u;
    }
    const unsigned int reach = rigid_reached(rigid, row, sum.x, sum.y);
    // the reach is near the size of the body, and thus the inertia over its square is near the size of the mass
    const embed_i64 round = inertia / (1LL << (2u * reach));
    const embed_i64 turned = (round > 0) ? ((1LL << 56u) / round) : 0;
    const embed_i64 inverse = dynamic ? rigid_inverted(mass) : 0;
    const embed_u32 flags = rigid->flags[row];
    // `turn` is the spin at the reach, and it goes to the new reach. A turn below 2^46 and a reach of 16 at most keep
    // the product inside 63 bits
    rigid->turn[row] = (rigid->turn[row] * (1LL << reach)) / (1LL << rigid->reach[row]);
    rigid->mass[row] = mass;
    rigid->center_x[row] = sum.x;
    rigid->center_y[row] = sum.y;
    rigid->reach[row] = reach;
    rigid->inverse_x[row] = ((flags & PHYSICS_RIGID_FREEZE_X) != 0u) ? 0 : inverse;
    rigid->inverse_y[row] = ((flags & PHYSICS_RIGID_FREEZE_Y) != 0u) ? 0 : inverse;
    rigid->inverse_turn[row] = (dynamic && ((flags & PHYSICS_RIGID_FREEZE_TURN) == 0u)) ? turned : 0;
    return 1u;
}

embed_i64 physics_rigid_kept_part(const PhysicsRigidCfg *args)
{
    // The substeps of a second in 16.16. A speed up to 2^14 gives 2^32, and thus the product fits 62 bits. The part is
    // 1 / (1 + d t), as the damping of a Rigidbody 2D has it
    const embed_i64 rate = RIGID_SUBSTEPS * (embed_i64)args->speed * PHYSICS_ONE;
    return (rate * (1LL << PHYSICS_FINE_SHIFT)) / (rate + args->damping);
}

// the speed `speed` inside the most speed of a body either way
static embed_i64 rigid_bounded(embed_i64 speed)
{
    const embed_i64 above = (speed < RIGID_SPEED_MOST) ? speed : RIGID_SPEED_MOST;
    return (above > -RIGID_SPEED_MOST) ? above : -RIGID_SPEED_MOST;
}

// a static row has no speed, and a frozen axis has none either
static void rigid_frozen(PhysicsRigid *rigid)
{
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        const embed_u32 frozen = (rigid->type[row] == PHYSICS_RIGID_STATIC)
                                     ? (PHYSICS_RIGID_FREEZE_X | PHYSICS_RIGID_FREEZE_Y | PHYSICS_RIGID_FREEZE_TURN)
                                     : rigid->flags[row];
        rigid->hspeed[row] = ((frozen & PHYSICS_RIGID_FREEZE_X) != 0u) ? 0 : rigid->hspeed[row];
        rigid->vspeed[row] = ((frozen & PHYSICS_RIGID_FREEZE_Y) != 0u) ? 0 : rigid->vspeed[row];
        rigid->turn[row] = ((frozen & PHYSICS_RIGID_FREEZE_TURN) != 0u) ? 0 : rigid->turn[row];
    }
}

// the gravity, the force and the torque of one substep added to the speeds of the dynamic row `row`, then its damping
static void rigid_row_forced(PhysicsRigid *rigid, unsigned int row)
{
    const embed_i64 fall_x = physics_scaled(rigid->rules.gravity_x, rigid->gravity_scale[row], 16u);
    const embed_i64 fall_y = physics_scaled(rigid->rules.gravity_y, rigid->gravity_scale[row], 16u);
    const embed_i64 pull_x = ((rigid->flags[row] & PHYSICS_RIGID_FREEZE_X) != 0u) ? 0 : fall_x;
    const embed_i64 pull_y = ((rigid->flags[row] & PHYSICS_RIGID_FREEZE_Y) != 0u) ? 0 : fall_y;
    const embed_i64 push_x = physics_scaled(rigid->force_x[row], rigid->inverse_x[row], 40u);
    const embed_i64 push_y = physics_scaled(rigid->force_y[row], rigid->inverse_y[row], 40u);
    const embed_i64 torque = rigid->torque[row] / (1LL << rigid->reach[row]);
    const embed_i64 spin = physics_scaled(torque, rigid->inverse_turn[row], 40u);
    const embed_i64 across = rigid->hspeed[row] + ((pull_x + push_x) / RIGID_SUBSTEPS);
    const embed_i64 down = rigid->vspeed[row] + ((pull_y + push_y) / RIGID_SUBSTEPS);
    const embed_i64 turn = rigid->turn[row] + (spin / RIGID_SUBSTEPS);
    rigid->hspeed[row] = physics_scaled(across, rigid->linear_kept[row], PHYSICS_FINE_SHIFT);
    rigid->vspeed[row] = physics_scaled(down, rigid->linear_kept[row], PHYSICS_FINE_SHIFT);
    rigid->turn[row] = physics_scaled(turn, rigid->angular_kept[row], PHYSICS_FINE_SHIFT);
}

// the place `at` after a move of one substep at the speed `speed`, which is inside the most speed of a body
static embed_i32 rigid_place(embed_i32 at, embed_i64 speed)
{
    // the sum in 32 bits with no sign wraps a place past 32768 pixels, and each form of a word holds the same bits
    return (embed_i32)((embed_u32)at + (embed_u32)(embed_i32)(speed / RIGID_SUBSTEPS));
}

// one substep of the move and the turn of the row `row`, at its speeds inside the most speed of a body
static void rigid_row_moved(PhysicsRigid *rigid, unsigned int row)
{
    rigid->hspeed[row] = rigid_bounded(rigid->hspeed[row]);
    rigid->vspeed[row] = rigid_bounded(rigid->vspeed[row]);
    rigid->turn[row] = rigid_bounded(rigid->turn[row]);
    rigid->x[row] = rigid_place(rigid->x[row], rigid->hspeed[row]);
    rigid->y[row] = rigid_place(rigid->y[row], rigid->vspeed[row]);
    // a row that does not turn keeps its sine and its cosine to the bit
    if (rigid->turn[row] == 0)
    {
        return;
    }
    // a turn below 2^30 times 2^14 fits 44 bits, and an angle inside 2^44 stays inside the 2^47 of physics_sine_fine
    const embed_i64 angle =
        rigid->angle[row] + ((rigid->turn[row] * (1LL << 14u)) / (RIGID_SUBSTEPS * (1LL << rigid->reach[row])));
    const int inside = (angle < RIGID_ANGLE_MOST) && (angle > -RIGID_ANGLE_MOST);
    rigid->angle[row] = inside ? angle : (angle % PHYSICS_TURN_FINE);
    rigid->sine[row] = physics_sine_fine(rigid->angle[row]);
    rigid->cosine[row] = physics_sine_fine(rigid->angle[row] + PHYSICS_HALF_PI_FINE);
}

void physics_rigid_stepped(const PhysicsRigidCfg *args)
{
    PhysicsRigid *const rigid = args->rigid;
    rigid_ways_begun(rigid);
    if (rigid->effectors != EMBED_NULL)
    {
        EMBED_CALL(physics_effector.forced, PhysicsEffectorCfg, .rigid = rigid);
    }
    rigid_forced_woken(rigid);
    rigid_frozen(rigid);
    rigid_contacts_made(rigid);
    rigid_contacts_prepared(rigid);
    for (unsigned int substep = 0u; substep < PHYSICS_SUBSTEPS; substep += 1u)
    {
        // a body that wakes takes part from here on, and thus no impulse waits in a body that sleeps
        rigid_touched_woken(rigid);
        for (unsigned int row = 0u; row < rigid->count; row += 1u)
        {
            if ((rigid_active(rigid, row) != 0u) && (rigid->type[row] == PHYSICS_RIGID_DYNAMIC))
            {
                rigid_row_forced(rigid, row);
            }
        }
        rigid_contacts_warmed(rigid);
        rigid_contacts_solved(rigid, 1);
        rigid_touched_woken(rigid);
        for (unsigned int row = 0u; row < rigid->count; row += 1u)
        {
            if (rigid_active(rigid, row) != 0u)
            {
                rigid_row_moved(rigid, row);
            }
        }
        rigid_contacts_solved(rigid, 0);
    }
    rigid_contacts_bounced(rigid);
    rigid_contacts_kept(rigid);
    rigid_ways_stopped(rigid);
    rigid_islands_rested(rigid);
    const embed_word bytes = rigid->count * EMBED_SIZEOF(embed_i64);
    (void)EMBED_CALL(memor.set, MemoriaCfg, .dst = rigid->force_x, .val = 0, .bytes = bytes);
    (void)EMBED_CALL(memor.set, MemoriaCfg, .dst = rigid->force_y, .val = 0, .bytes = bytes);
    (void)EMBED_CALL(memor.set, MemoriaCfg, .dst = rigid->torque, .val = 0, .bytes = bytes);
    if (rigid->effectors != EMBED_NULL)
    {
        rigid_effectors_ended(rigid);
    }
    rigid->step += 1ULL;
}

void physics_rigid_pushed(const PhysicsRigidCfg *args)
{
    PhysicsRigid *const rigid = args->rigid;
    const unsigned int row = args->row;
    const embed_i64 across = (embed_i64)args->at_x - (embed_i64)rigid->x[row];
    const embed_i64 down = (embed_i64)args->at_y - (embed_i64)rigid->y[row];
    const embed_i64 turned = physics_scaled(args->y, across, 16u) - physics_scaled(args->x, down, 16u);
    // an impulse in 39.24 times an inverse in 31.32 over 2^40 is a speed in 16.16
    rigid->hspeed[row] += physics_scaled(args->x, rigid->inverse_x[row], 40u);
    rigid->vspeed[row] += physics_scaled(args->y, rigid->inverse_y[row], 40u);
    rigid->turn[row] += physics_scaled(turned / (1LL << rigid->reach[row]), rigid->inverse_turn[row], 40u);
    physics_rigid_woken(args);
}

// the order of two serials, the lower first
static int rigid_serial_order(const void *left, const void *right)
{
    // each pointer is a serial of the table that the sort takes
    const embed_u32 one = *(const embed_u32 *)left;
    const embed_u32 other = *(const embed_u32 *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// the new row of each row and the serials of the rows that go, from the bits of `alive`. The answer is the new count
static unsigned int rigid_rows_placed(const PhysicsRigid *rigid, const embed_u32 *alive)
{
    unsigned int kept = 0u;
    s_compaction.gone_count = 0u;
    s_compaction.row[PHYSICS_RIGID_GROUND] = PHYSICS_RIGID_GROUND;
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        const unsigned int stays = alive[row] & 1u;
        s_compaction.first[row] = PHYSICS_RIGID_ROWS;
        s_compaction.row[row] = (stays != 0u) ? kept : PHYSICS_RIGID_ROWS;
        // each row that goes has its own place, and thus the count stays inside the bound of the bodies
        s_compaction.gone[s_compaction.gone_count] = rigid->serial[row];
        s_compaction.gone_count += 1u - stays;
        kept += stays;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_compaction.gone, .scratch = s_compaction.spare,
                     .count = s_compaction.gone_count, .bytes = EMBED_SIZEOF(embed_u32), .order = rigid_serial_order);
    return kept;
}

// 1 where the row with the serial `serial` goes
static unsigned int rigid_gone(embed_u32 serial)
{
    unsigned int low = 0u;
    unsigned int high = s_compaction.gone_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        low = (s_compaction.gone[middle] < serial) ? (middle + 1u) : low;
        high = (s_compaction.gone[middle] < serial) ? high : middle;
    }
    return (unsigned int)((low < s_compaction.gone_count) && (s_compaction.gone[low] == serial));
}

// each island named by its lowest row that stays, and that row by its new place
static void rigid_islands_placed(PhysicsRigid *rigid)
{
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        const unsigned int to = s_compaction.row[row];
        const unsigned int island = rigid->island[row];
        const unsigned int first = (s_compaction.first[island] < to) ? s_compaction.first[island] : to;
        s_compaction.first[island] = first;
        rigid->island[row] = first;
    }
}

// the columns of each row moved to its new place
static void rigid_columns_moved(PhysicsRigid *rigid)
{
    // the two forms of a word of 32 bits, with a sign and with none, hold the same bits
    embed_u32 *const columns[RIGID_COLUMNS] = {rigid->type,
                                               rigid->flags,
                                               rigid->serial,
                                               rigid->piece_first,
                                               rigid->piece_count,
                                               (embed_u32 *)rigid->x,
                                               (embed_u32 *)rigid->y,
                                               (embed_u32 *)rigid->center_x,
                                               (embed_u32 *)rigid->center_y,
                                               rigid->reach,
                                               (embed_u32 *)rigid->gravity_scale,
                                               rigid->rest,
                                               rigid->island};
    embed_i64 *const longs[RIGID_LONG_COLUMNS] = {
        rigid->angle,       rigid->sine,         rigid->cosine,    rigid->hspeed,       rigid->vspeed,
        rigid->turn,        rigid->inverse_x,    rigid->inverse_y, rigid->inverse_turn, rigid->mass,
        rigid->linear_kept, rigid->angular_kept, rigid->force_x,   rigid->force_y,      rigid->torque};
    for (unsigned int row = 0u; row < rigid->count; row += 1u)
    {
        const unsigned int to = s_compaction.row[row];
        for (unsigned int column = 0u; (to < row) && (column < RIGID_COLUMNS); column += 1u)
        {
            columns[column][to] = columns[column][row];
        }
        for (unsigned int column = 0u; (to < row) && (column < RIGID_LONG_COLUMNS); column += 1u)
        {
            longs[column][to] = longs[column][row];
        }
    }
}

// the contacts of the rows that go taken out of both tables, and the new rows of the others
static void rigid_contacts_moved(PhysicsRigid *rigid)
{
    unsigned int contacts = 0u;
    for (unsigned int at = 0u; at < rigid->contacts; at += 1u)
    {
        const unsigned int one = s_compaction.row[rigid->contact[at].one];
        const unsigned int other = s_compaction.row[rigid->contact[at].other];
        rigid->contact[contacts] = rigid->contact[at];
        rigid->contact[contacts].one = one;
        rigid->contact[contacts].other = other;
        contacts += (unsigned int)((one < PHYSICS_RIGID_ROWS) && (other < PHYSICS_RIGID_ROWS));
    }
    rigid->contacts = contacts;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < rigid->kept; at += 1u)
    {
        const unsigned int gone =
            rigid_gone(rigid->kept_contact[at].serial_one) | rigid_gone(rigid->kept_contact[at].serial_other);
        rigid->kept_contact[kept] = rigid->kept_contact[at];
        kept += 1u - gone;
    }
    rigid->kept = kept;
}

void physics_rigid_compacted(const PhysicsRigidCfg *args)
{
    PhysicsRigid *const rigid = args->rigid;
    const unsigned int kept = rigid_rows_placed(rigid, args->alive);
    if (kept == rigid->count)
    {
        return;
    }
    rigid_gone_woken(rigid, args->alive);
    rigid_islands_placed(rigid);
    rigid_columns_moved(rigid);
    rigid_contacts_moved(rigid);
    rigid->count = kept;
}
