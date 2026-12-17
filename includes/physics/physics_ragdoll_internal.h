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

// The tables of one step, for each point. `strength` is the strength of its joint, at least PHYSICS_TONE below the
// joints on a root. `own` is the share of the pull of its joint that the point takes, and `kept` the share that its
// parent takes, by their masses. A joint on a root gives the point the whole pull.
//
// `given` is the share of a link that its parent takes. `gravity` and `damping_kept` are its own, after the share that
// its joint holds. `pull` is the stiffness of a root, else 0
typedef struct
{
    embed_i32 strength[PHYSICS_POINTS];
    embed_i32 own[PHYSICS_POINTS];
    embed_i32 kept[PHYSICS_POINTS];
    embed_i32 given[PHYSICS_POINTS];
    embed_i32 gravity[PHYSICS_POINTS];
    embed_i32 damping_kept[PHYSICS_POINTS];
    embed_i32 pull[PHYSICS_POINTS];
    embed_u32 landed;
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

#if RAGDOLL_VECTOR
// The joints of `ragdoll` in `order` from `first` to `end`, at most PHYSICS_LANES, in one vector of lanes. A batch has
// no two joints that meet, and so the lanes give the places of one joint after the other
void physics_ragdoll_bent_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first, unsigned int end);
// the links of the joints of `ragdoll` in `order` from `first` to `end` in one vector of lanes, as the joints above
void physics_ragdoll_linked_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int first,
                                  unsigned int end);
// the move of PHYSICS_LANES points of `ragdoll` from `at`
void physics_ragdoll_moved_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at);
// the floor `floor` and the rub of PHYSICS_LANES points of `ragdoll` from `at`, after the tiles
void physics_ragdoll_floored_lanes(PhysicsRagdoll *ragdoll, const RagdollStep *step, unsigned int at, embed_i32 floor);
// The reaches at `reaches` in `order` of `batched` from `first` to `end` in one vector of lanes, on the targets of
// `ragdoll`. No two reaches of a batch meet, and so the lanes give the targets of one reach after the other
void physics_ragdoll_reached_lanes(PhysicsRagdoll *ragdoll, const PhysicsReach *reaches, const RagdollReaches *batched,
                                   unsigned int first, unsigned int end);
#endif

#endif
