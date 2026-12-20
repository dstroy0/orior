// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_ragdoll_internal.h: the tables of one ragdoll step, and the math that the scalar form and the lanes share.
// The step fills the tables for each point once, the parents first. Then each joint, each link and each move reads
// its point in them. The lanes take the same operators of C on each lane, and so each lane gives the scalar value
#ifndef PHYSICS_RAGDOLL_INTERNAL_H
#define PHYSICS_RAGDOLL_INTERNAL_H
#include "embed_compiler_directives.h"
#include "physics_internal.h"

#if EMBED_HAS_VECTOR_SIZE && EMBED_HAS_BUILTIN(__builtin_convertvector) &&                                             \
    EMBED_HAS_BUILTIN(__builtin_elementwise_sqrt) && EMBED_HAS_BUILTIN(__builtin_elementwise_min) &&                   \
    EMBED_HAS_BUILTIN(__builtin_elementwise_max)
#define RAGDOLL_VECTOR 1
#else
#define RAGDOLL_VECTOR 0
#endif

// the most of a part of a bone in 1/64 of a pixel, 512 pixels
#define RAGDOLL_COARSE_MOST 32767

// The tables of one step, for each point. `own` is the share of the pull of its joint that the point takes, and `kept`
// the share that its parent takes, by their masses. A joint on a root gives the point the whole pull. `given` is the
// share of a link that its parent takes.
//
// `spring` and `damper` are the shares of the gap and of the change of the gap that its drive takes in one substep.
// `rooted` is all ones for a root, else 0. The drive of a root pulls it toward its target, and the drive of a joint
// toward the end of the bone of its pose. `gravity_x` and `gravity_y` are its gravity of one substep, after the share
// that its drive holds.
//
// Each substep fills the rest. `speed` is the move of the point in one substep, and `before` that move before the
// substep solves the constraints. `start` is its place at the start of the substep. `move` is the move of its target in
// the substep. `block` is the depth of its contact with the tiles, the part of its move that they stop. `contact` is
// its place after the contacts, which the last links move from against the tiles.
//
// `low_*` and `high_*` are the cosine and the sine of the limits of its joint in 16.16, as the mirror gives them.
// `wide` is all ones where the limits span more than half a turn, and `limit` all ones where the joint has a limit.
// Last come the shares of the contacts, and the least speed into a contact that comes back on each axis
typedef struct
{
    embed_i32 own[PHYSICS_POINTS];
    embed_i32 kept[PHYSICS_POINTS];
    embed_i32 given[PHYSICS_POINTS];
    embed_i32 spring[PHYSICS_POINTS];
    embed_i32 damper[PHYSICS_POINTS];
    embed_i32 rooted[PHYSICS_POINTS];
    embed_i32 gravity_x[PHYSICS_POINTS];
    embed_i32 gravity_y[PHYSICS_POINTS];
    embed_i32 speed_x[PHYSICS_POINTS];
    embed_i32 speed_y[PHYSICS_POINTS];
    embed_i32 before_x[PHYSICS_POINTS];
    embed_i32 before_y[PHYSICS_POINTS];
    embed_i32 start_x[PHYSICS_POINTS];
    embed_i32 start_y[PHYSICS_POINTS];
    embed_i32 move_x[PHYSICS_POINTS];
    embed_i32 move_y[PHYSICS_POINTS];
    embed_i32 block_x[PHYSICS_POINTS];
    embed_i32 block_y[PHYSICS_POINTS];
    embed_i32 contact_x[PHYSICS_POINTS];
    embed_i32 contact_y[PHYSICS_POINTS];
    embed_i32 low_cosine[PHYSICS_POINTS];
    embed_i32 low_sine[PHYSICS_POINTS];
    embed_i32 high_cosine[PHYSICS_POINTS];
    embed_i32 high_sine[PHYSICS_POINTS];
    embed_i32 wide[PHYSICS_POINTS];
    embed_i32 limit[PHYSICS_POINTS];
    embed_i32 static_friction;
    embed_i32 dynamic_friction;
    embed_i32 restitution;
    embed_i32 rebound_x;
    embed_i32 rebound_y;
} RagdollStep;

// The batches of the reaches of one call. `below` holds the points under each point as bits. `order` holds the
// reaches in the order of the batches, with one more place that the fill writes past the last reach. `batch_end` holds
// the end of each batch in `order`. A reach goes in the first
// batch after each batch that it meets, and so two reaches that meet keep the order of the call
typedef struct
{
    embed_u32 below[PHYSICS_POINTS];
    unsigned char order[PHYSICS_REACHES + 1u];
    unsigned char batch_end[PHYSICS_REACHES];
    unsigned int batches;
} RagdollReaches;

// the share `share` in 16.16 of `value`, rounded toward 0
static inline embed_i32 ragdoll_share(embed_i32 value, embed_i32 share)
{
    // a value inside 32768 pixels times a share of at most 65536 fits 64 bits, and the quotient fits the value
    return (embed_i32)(((embed_i64)value * (embed_i64)share) / PHYSICS_ONE);
}

// a part of a bone in 16.16 as 1/64 of a pixel, kept inside 512 pixels
static inline embed_i64 ragdoll_coarse(embed_i32 value)
{
    const embed_i64 coarse = (embed_i64)(value / 1024);
    const embed_i64 most = RAGDOLL_COARSE_MOST;
    return (coarse > most) ? most : ((coarse < -most) ? -most : coarse);
}

// the base of the joint of `at` in `ragdoll`, or its parent where it has none. A base at its parent gives a reference
// bone of no length
static inline unsigned int ragdoll_base(const PhysicsRagdoll *ragdoll, unsigned int at)
{
    const unsigned int base = ragdoll->base[at];
    return (base < PHYSICS_POINTS) ? base : ragdoll->parent[at];
}

// `value` kept inside `-most` and `most`, with `most` at 0 or above
static inline embed_i32 ragdoll_clamped(embed_i32 value, embed_i32 most)
{
    const embed_i32 low = (value < -most) ? -most : value;
    return (low > most) ? most : low;
}

// the size of `value`, which stays above the least value of 32 bits
static inline embed_i32 ragdoll_size(embed_i32 value)
{
    return (value < 0) ? -value : value;
}

// The move of a target from `before` to `after` up to the end of the substep `substep`, from the start of the step
static inline embed_i32 ragdoll_part(embed_i32 before, embed_i32 after, unsigned int substep)
{
    // two targets lie inside 32768 pixels of each other, and their gap times PHYSICS_SUBSTEPS fits 64 bits
    return (embed_i32)((((embed_i64)after - (embed_i64)before) * (embed_i64)substep) / (embed_i64)PHYSICS_SUBSTEPS);
}

#if RAGDOLL_VECTOR
// The joints of `ragdoll` in `order` from `first` to `end`, at most PHYSICS_LANES, in one vector of lanes. A batch has
// no two joints that meet, and the lanes give the places of one joint after the other
void physics_ragdoll_bent_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first, unsigned int end);
// the limits of the joints of `ragdoll` in `order` from `first` to `end` in one vector of lanes, as the joints above
void physics_ragdoll_limited_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first,
                                   unsigned int end);
// the links of the joints of `ragdoll` in `order` from `first` to `end` in one vector of lanes, as the joints above
void physics_ragdoll_linked_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first,
                                  unsigned int end);
// the move of PHYSICS_LANES points of `ragdoll` from `at` in the substep `substep` from 1, and the drive of each root
void physics_ragdoll_moved_lanes(PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at, unsigned int substep);
// the floor `floor` and the static friction of PHYSICS_LANES points of `ragdoll` from `at`, after the tiles
void physics_ragdoll_floored_lanes(PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at, embed_i32 floor);
// the speed, the restitution and the dynamic friction of PHYSICS_LANES points of `ragdoll` from `at`, after the solve
void physics_ragdoll_sped_lanes(const PhysicsRagdoll *ragdoll, RagdollStep *step, unsigned int at);
// The reaches at `reaches` in `order` of `batched` from `first` to `end` in one vector of lanes, on the targets of
// `ragdoll`. No two reaches of a batch meet, and so the lanes give the targets of one reach after the other
void physics_ragdoll_reached_lanes(PhysicsRagdoll *ragdoll, const PhysicsReach *reaches, const RagdollReaches *batched,
                                   unsigned int first, unsigned int end);
#endif

#endif
