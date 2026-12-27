// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_rigid_internal.h: the math of a body that its contacts and its joints share, and the parts of a step. A place
// of a body has an arm across a unit, as a part of the reach of the body. The arm gives the speed of that place along
// the unit, and the inverse of the mass that it shows. An impulse at the arm changes the speeds of the body. Each value
// is whole, so that each target gives the same values
#ifndef PHYSICS_RIGID_INTERNAL_H
#define PHYSICS_RIGID_INTERNAL_H
#include "physics_internal.h"
#include "physics_rigid.h"

// the substeps of a step, with a sign for the math of the speeds
#define RIGID_SUBSTEPS ((embed_i64)PHYSICS_SUBSTEPS)

// the row of a box, and the place of its piece in the pieces of that row
typedef struct
{
    unsigned int row;
    unsigned int piece;
} RigidBoxed;

// The boxes of a step. `moving` names the piece of each box in `boxes` of the bodies. `box` holds the boxes of the
// static bodies and of the ground, and `fixed` names their pieces
typedef struct
{
    RigidBoxed moving[PHYSICS_RIGID_PIECES];
    RigidBoxed fixed[PHYSICS_RIGID_PIECES];
    PhysicsBox box[PHYSICS_RIGID_PIECES];
    PhysicsBox spare[PHYSICS_RIGID_PIECES];
    unsigned int moving_count;
    unsigned int fixed_count;
} RigidBoxes;

// 1 where the row `row` takes part in the step, awake, and is not static
static inline unsigned int rigid_active(const PhysicsRigid *rigid, unsigned int row)
{
    const embed_u32 kinds = PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED | PHYSICS_RIGID_ASLEEP;
    // a truth is 0 or 1
    return (unsigned int)((rigid->type[row] != PHYSICS_RIGID_STATIC) &&
                          ((rigid->flags[row] & kinds) == (PHYSICS_RIGID_USED | PHYSICS_RIGID_SIMULATED)));
}

// The arm of the place `x`, `y` in 16.16 from the center of the row `row`, across the unit, as a part of the reach in
// 2.30
static inline embed_i64 rigid_arm(const PhysicsRigid *rigid, unsigned int row, embed_i64 x, embed_i64 y,
                                  embed_i64 unit_x, embed_i64 unit_y)
{
    // a place inside 2^30 times a unit of 2^30 fits 60 bits, and 2^16 takes the product to 2.30 at a reach of 1
    return ((x * unit_y) - (y * unit_x)) / (1LL << (16u + rigid->reach[row]));
}

// the speed of the row `row` along the unit at the arm `arm`, in 16.16 pixels for each step
static inline embed_i64 rigid_speed(const PhysicsRigid *rigid, unsigned int row, embed_i64 unit_x, embed_i64 unit_y,
                                    embed_i64 arm)
{
    return physics_scaled(rigid->hspeed[row], unit_x, 30u) + physics_scaled(rigid->vspeed[row], unit_y, 30u) +
           physics_scaled(rigid->turn[row], arm, 30u);
}

// the inverse of the mass that the row `row` shows along the unit at the arm `arm`, in 31.32
static inline embed_i64 rigid_inverse(const PhysicsRigid *rigid, unsigned int row, embed_i64 unit_x, embed_i64 unit_y,
                                      embed_i64 arm)
{
    return physics_scaled(physics_scaled(unit_x, unit_x, 30u), rigid->inverse_x[row], 30u) +
           physics_scaled(physics_scaled(unit_y, unit_y, 30u), rigid->inverse_y[row], 30u) +
           physics_scaled(physics_scaled(arm, arm, 30u), rigid->inverse_turn[row], 30u);
}

// the impulse `impulse` in 39.24 along the unit at the arm `arm` on the row `row`. A minus turns it round
static inline void rigid_put(PhysicsRigid *rigid, unsigned int row, embed_i64 unit_x, embed_i64 unit_y, embed_i64 arm,
                             embed_i64 impulse)
{
    // an impulse in 39.24 times an inverse in 31.32 over 2^40 is a speed in 16.16
    rigid->hspeed[row] += physics_scaled(physics_scaled(impulse, unit_x, 30u), rigid->inverse_x[row], 40u);
    rigid->vspeed[row] += physics_scaled(physics_scaled(impulse, unit_y, 30u), rigid->inverse_y[row], 40u);
    rigid->turn[row] += physics_scaled(physics_scaled(impulse, arm, 30u), rigid->inverse_turn[row], 40u);
}

// the way from the place `from` to the place `at` on one axis. Two places near each other have it past a wrap too
static inline embed_i32 rigid_way(embed_i32 at, embed_i32 from)
{
    // a word with no sign wraps, and each form of a word holds the same bits
    return (embed_i32)((embed_u32)at - (embed_u32)from);
}

// the edge `edge` of a box at the place `at`, kept inside 32 bits
static inline embed_i32 rigid_edge(embed_i32 at, embed_i64 edge)
{
    const embed_i64 whole = (embed_i64)at + edge;
    const embed_i64 above = (whole < PHYSICS_WORD_MOST) ? whole : PHYSICS_WORD_MOST;
    // the edge is kept inside the most of 32 bits either way
    return (embed_i32)((above > -PHYSICS_WORD_MOST) ? above : -PHYSICS_WORD_MOST);
}

// The way `x`, `y` in 16.16 of a body before its turn, turned with the row `row`, into `turned`
static inline void rigid_turned(const PhysicsRigid *rigid, unsigned int row, embed_i64 x, embed_i64 y,
                                embed_i64 *turned)
{
    // a side inside 2^31 times a sine or a cosine inside 2^30 fits 61 bits
    turned[0] = ((x * rigid->cosine[row]) - (y * rigid->sine[row])) / (1LL << PHYSICS_FINE_SHIFT);
    turned[1] = ((x * rigid->sine[row]) + (y * rigid->cosine[row])) / (1LL << PHYSICS_FINE_SHIFT);
}

// the way `x`, `y` in 16.16 of the room, turned back into the row `row`, into `back`
static inline void rigid_turned_back(const PhysicsRigid *rigid, unsigned int row, embed_i64 x, embed_i64 y,
                                     embed_i64 *back)
{
    // a side inside 2^31 times a sine or a cosine inside 2^30 fits 61 bits
    back[0] = ((x * rigid->cosine[row]) + (y * rigid->sine[row])) / (1LL << PHYSICS_FINE_SHIFT);
    back[1] = ((y * rigid->cosine[row]) - (x * rigid->sine[row])) / (1LL << PHYSICS_FINE_SHIFT);
}

// the piece `piece` of the row `row`, counted from the first one of the row or of the ground
const PhysicsPiece *rigid_piece(const PhysicsRigid *rigid, unsigned int row, unsigned int piece);
// `hull` turned with the row `row`, with the center of the mass at `x`, `y`, into `hull_out`
void rigid_hull_placed(const PhysicsRigid *rigid, unsigned int row, const PhysicsHull *hull, embed_i32 x, embed_i32 y,
                       PhysicsHull *hull_out);
// 1 where a piece of the row `row` with the surface `one` has contacts with one of the row `other_row` with the surface
// `other`. The types, the edges, the groups and the layers decide it. A contact with a trigger has no force
unsigned int rigid_filtered(const PhysicsRigid *rigid, unsigned int row, unsigned int other_row,
                            const PhysicsSurface *one, const PhysicsSurface *other);
// the contacts of the step, with the impulses that the step before kept (physics_rigid_pairs.c)
void rigid_contacts_made(PhysicsRigid *rigid);
// The boxes of the bodies that are not static, at their places now, into `boxes` of `rigid` in the order of their left
// edges. The answer is the table of the boxes, and those of the static bodies in it are of the start of the step
const RigidBoxes *rigid_boxes_moved(PhysicsRigid *rigid);
// 1 where the piece of `other_box` stops the piece of `box` on its way: the filter gives the two a contact with a force
// on the body of `box`
unsigned int rigid_stops(const PhysicsRigid *rigid, RigidBoxed box, RigidBoxed other_box);
// 1 where a platform lets the piece of `box` through, or the piece of `other_box` through it. `normal` is the unit from
// the piece of `other_box` to that of `box`
unsigned int rigid_lets_pass(PhysicsRigid *rigid, RigidBoxed box, RigidBoxed other_box, const embed_i64 *normal);
// The seams of the piece `piece` of the row `row`, whose hull at its place is `hull`, taken into the unit `normal` from
// it to `body`. `x`, `y` is the center of the row. The answer is 0 where the contact belongs to the next segment of its
// edge
unsigned int rigid_piece_seams(const PhysicsRigid *rigid, unsigned int row, const PhysicsPiece *piece,
                               const PhysicsHull *hull, const PhysicsHull *body, embed_i32 x, embed_i32 y,
                               embed_i64 *normal);

// The continuous collision of the bodies (physics_rigid_sweep.c). The first call keeps the places before the step. The
// second one puts each fast body with PHYSICS_RIGID_CONTINUOUS back to the first piece that stops it on its way
void rigid_ways_begun(const PhysicsRigid *rigid);
void rigid_ways_stopped(PhysicsRigid *rigid);

// The parts of the solver, in the order of the step (physics_rigid_contact.c). The first gives each point its arms, its
// masses and its speed. In each substep, the kept impulses go in after the forces. The contacts then solve with the
// push before the move, and with none after it. Last, the bounce goes in once, and the table of the next step fills
void rigid_contacts_prepared(PhysicsRigid *rigid);
void rigid_contacts_warmed(PhysicsRigid *rigid);
void rigid_contacts_solved(PhysicsRigid *rigid, int push);
void rigid_contacts_bounced(PhysicsRigid *rigid);
void rigid_contacts_kept(PhysicsRigid *rigid);

// The parts of the effectors (physics_effector.c). First is the piece of the side `side` of a contact, 0 for its first
// body. Then comes the effector of a surface where it has the kind `kind`, else EMBED_NULL. Last is the part of a
// variation for the body with the serial `serial` in this step
const PhysicsPiece *rigid_contact_piece(const PhysicsRigid *rigid, const PhysicsRigidContact *contact,
                                        unsigned int side);
const PhysicsEffector *rigid_effector(const PhysicsRigid *rigid, const PhysicsSurface *surface, unsigned int kind);
embed_i64 rigid_varied(const PhysicsRigid *rigid, unsigned int effector, embed_u32 serial, embed_i64 variation);
// 1 where a platform of the two surfaces of the contact lets the other body through
unsigned int rigid_contact_passes(PhysicsRigid *rigid, const PhysicsRigidContact *contact,
                                  const PhysicsSurface *surface, const PhysicsSurface *other_surface);
// the contact marked with PHYSICS_CONTACT_PASSES, with no impulse and no hit
void rigid_contact_passed(PhysicsRigidContact *contact);
// the friction and the bounce of the contact set to 0 where the effector of `surface`, of the row `row`, turns them off
void rigid_contact_sides(const PhysicsRigid *rigid, PhysicsRigidContact *contact, const PhysicsSurface *surface,
                         unsigned int row);
// each contact of two bodies marked where one of them passes a platform with the grouping
void rigid_contacts_grouped(PhysicsRigid *rigid);
// the parts of the speeds of the rows as they were before physics_effector_forced
void rigid_effectors_ended(PhysicsRigid *rigid);

// The sleep of the bodies (physics_rigid_island.c). The first call joins the islands of the rows `one` and `other`
// under the lower of their first rows. The next three wake the islands that sleep. One wakes those that an awake body
// touches, and one those that a force acts on. One wakes those that touch a row whose bit 1 in `alive` is 0. The last
// call ends a step: it makes the islands, counts the steps at rest, and puts the islands at rest to sleep
void rigid_joined(PhysicsRigid *rigid, unsigned int one, unsigned int other);
void rigid_touched_woken(PhysicsRigid *rigid);
void rigid_forced_woken(PhysicsRigid *rigid);
void rigid_gone_woken(PhysicsRigid *rigid, const embed_u32 *alive);
void rigid_islands_rested(PhysicsRigid *rigid);

#endif
