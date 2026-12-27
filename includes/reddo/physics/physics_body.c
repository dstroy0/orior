// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_body.c: a body as one rigid mass. An impulse adds its share to the speed by the inverse mass. Its turn about
// the center adds to the spin by the inverse inertia. The vector form takes eight bodies at a time, in lanes of 64
// bits, and gives the values of the scalar form.
//
// The mass of a ragdoll comes from its bones as rods, and the parallel axis moves the inertia of each rod to the
// center. A spin keeps its angular momentum where the inertia changes. The values are in 16.16 and the inverses
// in 8.24, so that each target gives the same values. Each product of two values goes in 64 bits. Each add of a speed
// or a spin goes without a sign, where C gives a wrap its value
#include "embed_compiler_directives.h"
#include "memoria_operor/memoria_operor.h"
#include "physics_internal.h"

#if EMBED_HAS_VECTOR_SIZE && EMBED_HAS_BUILTIN(__builtin_convertvector)
#define BODY_VECTOR 1
#else
#define BODY_VECTOR 0
#endif

// the bodies of one vector of lanes
#define BODY_LANES 8u
// one in 8.24, the divisor that takes a product with an inverse back to 16.16
#define BODY_INVERSE_ONE (1LL << PHYSICS_INVERSE_SHIFT)
// the low bits of an inverse that the second part of a turn takes
#define BODY_LOW_BITS 16
#define BODY_LOW_MASK ((1LL << BODY_LOW_BITS) - 1LL)
// a place in 16.16 as 1/16 of a pixel, for the squares of the inertia
#define BODY_COARSE 4096
// the sum of a mass in 16.16 times the square of 1/16 of a pixel, over this, is an inertia in 16.16
#define BODY_INERTIA_DIVISOR 256

_Static_assert(PHYSICS_INVERSE_SHIFT == (BODY_LOW_BITS + 8), "a turn takes an inverse as 16 low bits and 8 more");
_Static_assert(((embed_i64)PHYSICS_POINTS * (embed_i64)PHYSICS_BONE_MASS_MOST) <= PHYSICS_WORD_MOST,
               "the whole mass of a ragdoll must fit 32 bits");

// `one` plus `other` with a wrap: the sum of the lanes without a sign, back in the lanes with a sign
static embed_i32 body_sum(embed_i32 one, embed_i32 other)
{
    // the two forms of a value of 32 bits hold the same bits, and the cast back takes those bits
    return (embed_i32)((embed_u32)one + (embed_u32)other);
}

// The spin of the turn `turn` in 16.16 times the inverse inertia `inverse` in 8.24, in 16.16. The turn fits 46 bits,
// and a whole product with an inverse of 31 bits would not fit 64. Thus the high bits of the inverse take the turn,
// then the low 16 bits take it, over 2^16
static embed_i64 body_turn_spin(embed_i64 turn, embed_i64 inverse)
{
    // a turn below 2^46 times 15 high bits fits 61 bits, and times 16 low bits fits 62
    const embed_i64 high = turn * (inverse / (1LL << BODY_LOW_BITS));
    const embed_i64 low = (turn * (inverse & BODY_LOW_MASK)) / (1LL << BODY_LOW_BITS);
    return (high + low) / (BODY_INVERSE_ONE / (1LL << BODY_LOW_BITS));
}

// the impulse of the row `at` on the body `at`
static void body_one(PhysicsBodies *bodies, const PhysicsImpulses *impulses, unsigned int at)
{
    const embed_i64 jx = impulses->jx[at];
    const embed_i64 jy = impulses->jy[at];
    const embed_i64 mass = bodies->inverse_mass[at];
    // each impulse and inverse fits 31 bits, and so each product fits 62 bits. The speed fits 32 bits by the contract
    bodies->hspeed[at] = body_sum(bodies->hspeed[at], (embed_i32)((jx * mass) / BODY_INVERSE_ONE));
    bodies->vspeed[at] = body_sum(bodies->vspeed[at], (embed_i32)((jy * mass) / BODY_INVERSE_ONE));
    // a place inside 2^30 times an impulse inside 2^31 fits 61 bits, and their difference 62 bits
    const embed_i64 cross = ((embed_i64)impulses->rx[at] * jy) - ((embed_i64)impulses->ry[at] * jx);
    const embed_i64 spin = body_turn_spin(cross / PHYSICS_ONE, bodies->inverse_inertia[at]);
    // the spin fits 32 bits by the contract
    bodies->spin[at] = body_sum(bodies->spin[at], (embed_i32)spin);
}

#if BODY_VECTOR
// eight values of 32 bits with a sign, and eight of 64 bits with a sign
typedef embed_i32 BodyWords EMBED_VECTOR(32);
typedef embed_i64 BodyWides EMBED_VECTOR(64);
typedef embed_u32 BodyBits EMBED_VECTOR(32);

// the eight lanes of the table `table` from the body `at`, widened to 64 bits
static BodyWides body_wides(const embed_i32 *table, unsigned int at)
{
    BodyWords lanes = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &lanes, .src = &table[at], .bytes = EMBED_SIZEOF(lanes));
    return __builtin_convertvector(lanes, BodyWides);
}

// the eight lanes `lanes`, narrowed to 32 bits, added with a wrap to the table `table` from the body `at`
static void body_added(embed_i32 *table, unsigned int at, BodyWides lanes)
{
    BodyBits kept = {0};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &kept, .src = &table[at], .bytes = EMBED_SIZEOF(kept));
    // each lane fits 32 bits by the contract, and the lanes without a sign add with a wrap
    kept += (BodyBits) __builtin_convertvector(lanes, BodyWords);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &table[at], .src = &kept, .bytes = EMBED_SIZEOF(kept));
}

// the impulses of the eight rows from `at` on their bodies, as body_one gives each
static void body_eight(PhysicsBodies *bodies, const PhysicsImpulses *impulses, unsigned int at)
{
    const BodyWides jx = body_wides(impulses->jx, at);
    const BodyWides jy = body_wides(impulses->jy, at);
    const BodyWides mass = body_wides(bodies->inverse_mass, at);
    const BodyWides inverse = body_wides(bodies->inverse_inertia, at);
    body_added(bodies->hspeed, at, (jx * mass) / BODY_INVERSE_ONE);
    body_added(bodies->vspeed, at, (jy * mass) / BODY_INVERSE_ONE);
    const BodyWides turn = ((body_wides(impulses->rx, at) * jy) - (body_wides(impulses->ry, at) * jx)) / PHYSICS_ONE;
    const BodyWides high = turn * (inverse / (1LL << BODY_LOW_BITS));
    const BodyWides low = (turn * (inverse & BODY_LOW_MASK)) / (1LL << BODY_LOW_BITS);
    body_added(bodies->spin, at, (high + low) / (BODY_INVERSE_ONE / (1LL << BODY_LOW_BITS)));
}
#endif

void physics_body_impulsed_scalar(const PhysicsCfg *args)
{
    for (unsigned int at = 0u; at < args->bodies->count; at += 1u)
    {
        body_one(args->bodies, args->impulses, at);
    }
}

void physics_body_impulsed(const PhysicsCfg *args)
{
    PhysicsBodies *const bodies = args->bodies;
    unsigned int at = 0u;
#if BODY_VECTOR
    for (; (at + BODY_LANES) <= bodies->count; at += BODY_LANES)
    {
        body_eight(bodies, args->impulses, at);
    }
#endif
    for (; at < bodies->count; at += 1u)
    {
        body_one(bodies, args->impulses, at);
    }
}

void physics_body_massed(const PhysicsCfg *args)
{
    const PhysicsRagdoll *const ragdoll = args->ragdoll;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    const embed_i32 *const xs = args->posed ? ragdoll->target_x : ragdoll->x;
    const embed_i32 *const ys = args->posed ? ragdoll->target_y : ragdoll->y;
    const embed_i64 origin_x = xs[0];
    const embed_i64 origin_y = ys[0];
    embed_i64 middle_x[PHYSICS_POINTS];
    embed_i64 middle_y[PHYSICS_POINTS];
    embed_i64 mass = 0;
    embed_i64 moment_x = 0;
    embed_i64 moment_y = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a parent comes before its point, and a root has none: its bone is a lump at its point
        const unsigned int end = (ragdoll->parent[at] < at) ? ragdoll->parent[at] : at;
        const embed_i64 bone = ragdoll->mass[at];
        // two places inside 512 pixels of the first point sum inside 2^26
        middle_x[at] = (((embed_i64)xs[at] + (embed_i64)xs[end]) / 2) - origin_x;
        middle_y[at] = (((embed_i64)ys[at] + (embed_i64)ys[end]) / 2) - origin_y;
        mass += bone;
        // a mass below 2^26 times a place below 2^26 fits 52 bits, and 32 of them fit 57
        moment_x += bone * middle_x[at];
        moment_y += bone * middle_y[at];
    }
    const embed_i64 divisor = mass + (embed_i64)(mass == 0);
    const embed_i64 center_x = moment_x / divisor;
    const embed_i64 center_y = moment_y / divisor;
    embed_i64 inertia = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int end = (ragdoll->parent[at] < at) ? ragdoll->parent[at] : at;
        // a place 1024 pixels from the center is 2^14 in 1/16 of a pixel, and a bone of 512 pixels 2^13
        const embed_i64 apart_x = (middle_x[at] - center_x) / BODY_COARSE;
        const embed_i64 apart_y = (middle_y[at] - center_y) / BODY_COARSE;
        const embed_i64 length_x = ((embed_i64)xs[at] - (embed_i64)xs[end]) / BODY_COARSE;
        const embed_i64 length_y = ((embed_i64)ys[at] - (embed_i64)ys[end]) / BODY_COARSE;
        const embed_i64 squares =
            (apart_x * apart_x) + (apart_y * apart_y) + (((length_x * length_x) + (length_y * length_y)) / 12);
        // the squares fit 30 bits, and a mass below 2^26 times them fits 56 bits. 32 of them fit 61
        inertia += (embed_i64)ragdoll->mass[at] * squares;
    }
    PhysicsMass *const out = args->mass_out;
    // the whole mass fits 32 bits by the bound of a bone
    out->mass = (embed_i32)mass;
    out->inverse_mass = physics_inverse(mass);
    // the center is inside 512 pixels of the first point, and the first point fits 32 bits
    out->x = (embed_i32)(origin_x + center_x);
    out->y = (embed_i32)(origin_y + center_y);
    out->inertia = inertia / BODY_INERTIA_DIVISOR;
    out->inverse_inertia = physics_inverse(out->inertia);
}

void physics_body_spun(const PhysicsCfg *args)
{
    PhysicsBodies *const bodies = args->bodies;
    for (unsigned int at = 0u; at < bodies->count; at += 1u)
    {
        // the inertia before times the inverse after is near 2^40 times their ratio, below 2^47 by the contract
        const embed_i64 share = (args->inertia[at] * (embed_i64)bodies->inverse_inertia[at]) / PHYSICS_ONE;
        // a spin of 31 bits times a share below 2^31 fits 62 bits, and the spin after fits 32 bits by the contract
        bodies->spin[at] = (embed_i32)(((embed_i64)bodies->spin[at] * share) / BODY_INVERSE_ONE);
    }
}

void physics_body_turned(const PhysicsCfg *args)
{
    PhysicsRagdoll *const ragdoll = args->ragdoll;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    const embed_i64 cosine = physics_cosine(args->angle);
    const embed_i64 sine = physics_sine(args->angle);
    const embed_i64 fine = 1LL << PHYSICS_FINE_SHIFT;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_i64 across = (embed_i64)ragdoll->target_x[at] - (embed_i64)args->center_x;
        const embed_i64 down = (embed_i64)ragdoll->target_y[at] - (embed_i64)args->center_y;
        // a place inside 2^30 times a cosine or a sine inside 2^30 fits 60 bits, and the turned place fits 32 bits
        ragdoll->target_x[at] = args->center_x + (embed_i32)(((cosine * across) - (sine * down)) / fine);
        ragdoll->target_y[at] = args->center_y + (embed_i32)(((sine * across) + (cosine * down)) / fine);
    }
}

void physics_body_boxed(const PhysicsCfg *args)
{
    const PhysicsBox *const box = args->box;
    // a side of 32 bits is inside 2^20 in 1/16 of a pixel
    const embed_i64 width = ((embed_i64)box->right - (embed_i64)box->left) / BODY_COARSE;
    const embed_i64 height = ((embed_i64)box->bottom - (embed_i64)box->top) / BODY_COARSE;
    // the area is inside 2^40 in 1/256 of a square pixel, and a density of 16 at most, 2^20, times it fits 61 bits
    const embed_i64 whole = ((embed_i64)args->density * width * height) / BODY_INERTIA_DIVISOR;
    const embed_i64 mass = (whole < PHYSICS_WORD_MOST) ? whole : PHYSICS_WORD_MOST;
    PhysicsMass *const out = args->mass_out;
    // the mass is kept inside 32 bits
    out->mass = (embed_i32)mass;
    out->inverse_mass = physics_inverse(mass);
    // the middle of a box inside 32 bits is inside 32 bits
    out->x = (embed_i32)(((embed_i64)box->left + (embed_i64)box->right) / 2);
    out->y = (embed_i32)(((embed_i64)box->top + (embed_i64)box->bottom) / 2);
    const embed_i64 squares = (width * width) + (height * height);
    const embed_i64 divisor = 12 * BODY_INERTIA_DIVISOR;
    // a mass below 2^31 times a quotient below 2^30 fits 61 bits, and the rest of the divide is below 2^12
    out->inertia = (mass * (squares / divisor)) + ((mass * (squares % divisor)) / divisor);
    out->inverse_inertia = physics_inverse(out->inertia);
}
