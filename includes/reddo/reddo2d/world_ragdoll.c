// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_ragdoll.c: the ragdolls of the instances of a world. An object with `ragdoll` takes one at its start, and a
// row that goes gives it back. Each step puts the pose of the row in the space of the room, as the targets of its
// points. The pose is the share of the way between two frames by the image index, mirrored by the scales of the row.
//
// Then the ragdoll moves toward it through includes/reddo/physics, by the strength and the damping of the row and the
// falloff of its object. A ragdoll whose live limbs change, or whose pose jumps far in one step, starts again at its
// pose.
//
// Each bone has the mass of its length at the density of the object. The row keeps the inverse mass and the inverse
// inertia of its bones in its pose. Its pose turns by the angle of the row about the center of its mass
#include "embed_lane.h"
#include "memoria_operor/memoria_operor.h"
#include "world_internal.h"

// the whole share of the way between two frames, in 16.16
#define RAGDOLL_WHOLE 65536

// a jump of the pose in one step past which the ragdoll starts again at its pose
#define RAGDOLL_JUMP REDDO2D_FIXED(32)

// The reach of a foot of the pose from the bottom of the mask, inside which the foot is on the floor. Then the grip of
// a planted foot: the reach of the pose from the plant, past which the plant slides with the pose
#define RAGDOLL_PLANT_NEAR REDDO2D_FIXED(2)
#define RAGDOLL_PLANT_GRIP REDDO2D_FIXED(2)

// `value` kept inside -RAGDOLL_PLANT_GRIP and RAGDOLL_PLANT_GRIP
static embed_i32 ragdoll_gripped(embed_i32 value)
{
    const embed_i32 low = (value < -RAGDOLL_PLANT_GRIP) ? -RAGDOLL_PLANT_GRIP : value;
    return (low > RAGDOLL_PLANT_GRIP) ? RAGDOLL_PLANT_GRIP : low;
}

// the place the share `share` of the way from `before` to `after`, all in 16.16
static embed_i32 ragdoll_between(embed_i32 before, embed_i32 after, embed_i32 share)
{
    // two places of a pose lie inside 32767 pixels, and a share of their way stays inside 32 bits
    return before + (embed_i32)((((embed_i64)after - (embed_i64)before) * share) / RAGDOLL_WHOLE);
}

unsigned int world_ragdoll_taken(Reddo2dWorld *world, unsigned int object)
{
    const embed_u32 free = ~world->ragdolls_used & (embed_u32)((1ULL << REDDO2D_RAGDOLLS) - 1ULL);
    if ((world->game->objects[object].value[REDDO2D_OBJECT_RAGDOLL] == 0) || (free == 0u))
    {
        return REDDO2D_NONE;
    }
    const embed_u32 at = EMBED_CALL(embed_lane_mask_first, EmbedLaneMaskFirstCfg, .mask = free);
    world->ragdolls_used |= 1u << at;
    world->ragdolls_limp &= ~(1u << at);
    world->ragdoll_live[at] = NULL;
    world->ragdoll_inertia[at] = 0;
    world->reaches_set[at] = 0u;
    world->reaches_planted[at] = 0u;
    return at;
}

void world_ragdolls_given(Reddo2dWorld *world)
{
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        const unsigned int ragdoll = world->ragdoll[row];
        const int gone = ((world->flags[row] & REDDO2D_ALIVE) == 0u) && (ragdoll != REDDO2D_NONE);
        world->ragdolls_used &= gone ? ~(1u << ragdoll) : ~0u;
    }
}

// The targets of the points of `ragdoll` at the pose of the row `row`, whose sprite plays `live`. The targets before
// the step keep the targets of the last step
static void ragdoll_posed(const Reddo2dWorld *world, unsigned int row, const Reddo2dLive *live, PhysicsRagdoll *ragdoll)
{
    const Reddo2dSprite *const sprite = &world->sprites[world->sprite[row]];
    // a sprite has far fewer than 32768 frames
    const embed_i32 frames = (embed_i32)sprite->frames;
    const embed_i32 index = world->image_index[row];
    const embed_i32 frame = ((index >> REDDO2D_FIXED_SHIFT) < frames) ? (index >> REDDO2D_FIXED_SHIFT) : (frames - 1);
    const embed_i32 next = ((frame + 1) == frames) ? 0 : (frame + 1);
    const embed_i32 share = index & (RAGDOLL_WHOLE - 1);
    // a frame inside the frames of the sprite is at 0 or above
    const size_t from = sprite->live_frame[(unsigned int)frame];
    const size_t to = sprite->live_frame[(unsigned int)next];
    const embed_i32 *const before = &live->targets[from * REDDO2D_LIVE_POINTS * 2u];
    const embed_i32 *const after = &live->targets[to * REDDO2D_LIVE_POINTS * 2u];
    const embed_i32 across = (world->image_xscale[row] < 0) ? -1 : 1;
    const embed_i32 down = (world->image_yscale[row] < 0) ? -1 : 1;
    for (unsigned int at = 0u; at < live->rig->points; at += 1u)
    {
        ragdoll->target_x_previous[at] = ragdoll->target_x[at];
        ragdoll->target_y_previous[at] = ragdoll->target_y[at];
        ragdoll->target_x[at] = world->x[row] + (across * ragdoll_between(before[2u * at], after[2u * at], share));
        ragdoll->target_y[at] =
            world->y[row] + (down * ragdoll_between(before[(2u * at) + 1u], after[(2u * at) + 1u], share));
        ragdoll->rest[at] = ragdoll_between(live->rests[(from * REDDO2D_LIVE_POINTS) + at],
                                            live->rests[(to * REDDO2D_LIVE_POINTS) + at], share);
    }
}

// The ragdoll `ragdoll` started again at its targets, at rest, with the links of the rig of `live`. Each bone has the
// mass of its length at the density `density`, and a root has no lump
static void ragdoll_started(PhysicsRagdoll *ragdoll, const Reddo2dLive *live, embed_i32 density)
{
    const unsigned int points = live->rig->points;
    ragdoll->count = points;
    for (unsigned int at = 0u; at < points; at += 1u)
    {
        // a density inside REDDO2D_DENSITY_MOST times a length inside 32768 pixels fits 51 bits
        const embed_i64 mass = ((embed_i64)density * (embed_i64)ragdoll->rest[at]) / REDDO2D_FIXED(1);
        // the mass stays inside PHYSICS_BONE_MASS_MOST, which fits 32 bits
        ragdoll->mass[at] = (embed_i32)((mass < PHYSICS_BONE_MASS_MOST) ? mass : PHYSICS_BONE_MASS_MOST);
        ragdoll->parent[at] = live->rig->parent[at];
        ragdoll->upright[at] = live->rig->upright[at];
        ragdoll->x[at] = ragdoll->target_x[at];
        ragdoll->y[at] = ragdoll->target_y[at];
        ragdoll->x_previous[at] = ragdoll->target_x[at];
        ragdoll->y_previous[at] = ragdoll->target_y[at];
        ragdoll->target_x_previous[at] = ragdoll->target_x[at];
        ragdoll->target_y_previous[at] = ragdoll->target_y[at];
    }
    EMBED_CALL(physics_ragdoll.batched, PhysicsCfg, .ragdoll = ragdoll);
}

// The body of includes/reddo/physics that holds the one row `row`
static PhysicsBodies ragdoll_body(Reddo2dWorld *world, unsigned int row)
{
    return (PhysicsBodies){.x = &world->x[row],
                           .y = &world->y[row],
                           .hspeed = &world->hspeed[row],
                           .vspeed = &world->vspeed[row],
                           .gravity_x = &world->gravity_x[row],
                           .gravity_y = &world->gravity_y[row],
                           .friction = &world->friction[row],
                           .angle = &world->phy_rotation[row],
                           .spin = &world->phy_angular_velocity[row],
                           .inverse_mass = &world->inverse_mass[row],
                           .inverse_inertia = &world->inverse_inertia[row],
                           .count = 1u};
}

// The mass of the ragdoll `at` of the row `row` at its pose, kept as the inverses of the row. The spin keeps its
// angular momentum as the inertia changes. A row on the floor has no spin, and a row that stands also springs its angle
// back by its strength. Then the targets turn by the angle about the center. The answer is the mass
static PhysicsMass ragdoll_weighed(Reddo2dWorld *world, unsigned int row, unsigned int at, PhysicsRagdoll *ragdoll,
                                   int standing)
{
    PhysicsMass mass = {0};
    EMBED_CALL(physics_body.massed, PhysicsCfg, .ragdoll = ragdoll, .posed = 1, .mass_out = &mass);
    world->inverse_mass[row] = mass.inverse_mass;
    world->inverse_inertia[row] = mass.inverse_inertia;
    // a ragdoll that starts has no inertia before, and it keeps its spin
    const embed_i64 before = (world->ragdoll_inertia[at] != 0) ? world->ragdoll_inertia[at] : mass.inertia;
    PhysicsBodies body = ragdoll_body(world, row);
    EMBED_CALL(physics_body.spun, PhysicsCfg, .bodies = &body, .inertia = &before);
    world->ragdoll_inertia[at] = mass.inertia;
    const embed_i32 kept = standing ? (REDDO2D_FIXED(1) - world->strength[row]) : REDDO2D_FIXED(1);
    // an angle of 31 bits times a share inside 1 fits 48 bits, and the angle after is below the angle before
    world->phy_rotation[row] = (embed_i32)(((embed_i64)world->phy_rotation[row] * kept) / REDDO2D_FIXED(1));
    world->phy_angular_velocity[row] =
        ((world->flags[row] & REDDO2D_LANDED) != 0u) ? 0 : world->phy_angular_velocity[row];
    EMBED_CALL(physics_body.turned, PhysicsCfg, .ragdoll = ragdoll, .angle = world->phy_rotation[row],
               .center_x = mass.x, .center_y = mass.y);
    return mass;
}

// Each point of `ragdoll` takes the speed of the row `row` where `fell` is 1, the step where the row goes limp. It
// also takes the spin of the row about `center`, the center of its mass. Thus the knock, the lift and the turn of a
// hit throw the whole body
static void ragdoll_thrown(const Reddo2dWorld *world, unsigned int row, PhysicsRagdoll *ragdoll, int fell,
                           const PhysicsMass *center)
{
    const embed_i32 across = fell ? world->hspeed[row] : 0;
    const embed_i32 down = fell ? world->vspeed[row] : 0;
    const embed_i64 spin = fell ? world->phy_angular_velocity[row] : 0;
    for (unsigned int point = 0u; point < ragdoll->count; point += 1u)
    {
        const embed_i64 apart_x = (embed_i64)ragdoll->x[point] - (embed_i64)center->x;
        const embed_i64 apart_y = (embed_i64)ragdoll->y[point] - (embed_i64)center->y;
        // a spin below 2^31 times a place inside 512 pixels fits 56 bits, and the turn of one step fits 32 bits
        ragdoll->x_previous[point] -= across - (embed_i32)((spin * apart_y) / REDDO2D_FIXED(1));
        ragdoll->y_previous[point] -= down + (embed_i32)((spin * apart_x) / REDDO2D_FIXED(1));
    }
}

// The row `row` and the targets of `ragdoll` move across by the gap from the root target to the root, where `rose`
// is 1. The row goes limp no more at that step. Thus the springs lift the body where it lies, and do not pull it
// across. Each target before the step is then the target. Thus the change of the pose at the rise gives no speed. The
// row also rises upright, with no spin
static void ragdoll_risen(Reddo2dWorld *world, unsigned int row, PhysicsRagdoll *ragdoll, int rose)
{
    const embed_i32 gap = rose ? (ragdoll->x[0] - ragdoll->target_x[0]) : 0;
    world->x[row] += gap;
    world->phy_rotation[row] = rose ? 0 : world->phy_rotation[row];
    world->phy_angular_velocity[row] = rose ? 0 : world->phy_angular_velocity[row];
    for (unsigned int point = 0u; point < ragdoll->count; point += 1u)
    {
        ragdoll->target_x[point] += gap;
        ragdoll->target_x_previous[point] = rose ? ragdoll->target_x[point] : ragdoll->target_x_previous[point];
        ragdoll->target_y_previous[point] = rose ? ragdoll->target_y[point] : ragdoll->target_y_previous[point];
    }
}

// The reach `reach` of the rig as a reach of includes/reddo/physics toward `place`, with the whole mix. The bend turns
// with the side `facing` that the row faces
static PhysicsReach ragdoll_reach(const Reddo2dLiveReach *reach, const embed_i32 *place, embed_i32 facing)
{
    const unsigned char joint = (reach->joint == REDDO2D_LIVE_NO_POINT) ? PHYSICS_NO_PARENT : reach->joint;
    return (PhysicsReach){.root = reach->root,
                          .joint = joint,
                          .end = reach->end,
                          .target_x = place[0],
                          .target_y = place[1],
                          .mix = PHYSICS_ONE,
                          .softness = reach->softness,
                          .bend = reach->bend * facing};
}

// The reaches of the rig of `live` on the targets of `ragdoll`, the ragdoll `at` of the row `row`. A reach that an
// action set reaches its place. Else a foot that stays on the floor stays at its plant. A foot is on the floor where
// the row has the landed bit and some strength. The pose must also put the end of the reach at the bottom of the mask
static void ragdoll_reached(Reddo2dWorld *world, unsigned int row, unsigned int at, const Reddo2dLive *live,
                            PhysicsRagdoll *ragdoll, int limp)
{
    const Reddo2dLiveRig *const rig = live->rig;
    const PhysicsBox box = world_box(world, row, world->x[row], world->y[row]);
    const int standing = !limp && ((world->flags[row] & REDDO2D_LANDED) != 0u);
    const embed_i32 facing = ((world->image_xscale[row] < 0) ? -1 : 1) * ((world->image_yscale[row] < 0) ? -1 : 1);
    PhysicsReach reaches[REDDO2D_LIVE_REACHES];
    unsigned int count = 0u;
    embed_u32 planted = 0u;
    for (unsigned int reach = 0u; reach < rig->reaches; reach += 1u)
    {
        const Reddo2dLiveReach *const read = &rig->reach[reach];
        const embed_u32 bit = 1u << reach;
        embed_i32 *const plant = world->plant_place[at][reach];
        const embed_i32 foot_x = ragdoll->target_x[read->end];
        const embed_i32 foot_y = ragdoll->target_y[read->end];
        const embed_i32 lift = box.bottom - foot_y;
        const int floored = standing && (lift <= RAGDOLL_PLANT_NEAR) && (lift >= -RAGDOLL_PLANT_NEAR);
        // a planted foot stays inside the grip of the pose, and past it the plant slides with the pose
        const int held = floored && ((world->reaches_planted[at] & bit) != 0u);
        plant[0] = held ? (foot_x - ragdoll_gripped(foot_x - plant[0])) : foot_x;
        plant[1] = held ? (foot_y - ragdoll_gripped(foot_y - plant[1])) : foot_y;
        planted |= floored ? bit : 0u;
        const int set = (world->reaches_set[at] & bit) != 0u;
        if (set || held)
        {
            reaches[count] = ragdoll_reach(read, set ? world->reach_place[at][reach] : plant, facing);
            count += 1u;
        }
    }
    world->reaches_planted[at] = planted;
    world->reaches_set[at] = 0u;
    EMBED_CALL(physics_ragdoll.reached, PhysicsCfg, .ragdoll = ragdoll, .reaches = reaches, .count = count);
}

void world_ragdoll_reach_set(Reddo2dWorld *world, unsigned int row, const char *bone, embed_i32 x, embed_i32 y)
{
    const unsigned int at = world->ragdoll[row];
    const unsigned int sprite = world->sprite[row];
    const Reddo2dLive *const live =
        ((at != REDDO2D_NONE) && (sprite < world->sprites_count)) ? world->sprites[sprite].live : NULL;
    const unsigned int reaches = (live != NULL) ? live->rig->reaches : 0u;
    // each step of this search compares the chain of one reach, and a rig holds REDDO2D_LIVE_REACHES at most
    for (unsigned int reach = 0u; reach < reaches; reach += 1u)
    {
        const int named = EMBED_CALL(memor.cmp, MemoriaCfg, .src = live->rig->reach[reach].bone, .other = bone,
                                     .bytes = REDDO2D_CHAIN_BYTES) == 0;
        world->reach_place[at][reach][0] = named ? x : world->reach_place[at][reach][0];
        world->reach_place[at][reach][1] = named ? y : world->reach_place[at][reach][1];
        world->reaches_set[at] |= named ? (1u << reach) : 0u;
    }
}

int world_ragdoll_end(const Reddo2dWorld *world, unsigned int row, const char *bone, embed_i32 *place)
{
    const unsigned int at = world->ragdoll[row];
    const unsigned int sprite = world->sprite[row];
    const Reddo2dLive *const live =
        ((at != REDDO2D_NONE) && (sprite < world->sprites_count)) ? world->sprites[sprite].live : NULL;
    const unsigned int reaches = ((live != NULL) && (world->ragdoll_live[at] != NULL)) ? live->rig->reaches : 0u;
    int found = 0;
    // each step of this search compares the chain of one reach, and a rig holds REDDO2D_LIVE_REACHES at most
    for (unsigned int reach = 0u; reach < reaches; reach += 1u)
    {
        const int named = EMBED_CALL(memor.cmp, MemoriaCfg, .src = live->rig->reach[reach].bone, .other = bone,
                                     .bytes = REDDO2D_CHAIN_BYTES) == 0;
        const unsigned int end = live->rig->reach[reach].end;
        place[0] = named ? world->ragdolls[at].x[end] : place[0];
        place[1] = named ? world->ragdolls[at].y[end] : place[1];
        found |= named;
    }
    return found;
}

// The row `row` of a limp ragdoll moved across under the root of `ragdoll`, with the speed of the root across. The
// row keeps its place down, and its own motion and the solid tiles move it down
static void ragdoll_followed(Reddo2dWorld *world, unsigned int row, const PhysicsRagdoll *ragdoll)
{
    const embed_i32 offset = ragdoll->target_x[0] - world->x[row];
    world->hspeed[row] = ragdoll->x[0] - ragdoll->x_previous[0];
    world->x[row] = ragdoll->x[0] - offset;
}

void world_ragdolls_stepped(Reddo2dWorld *world, unsigned int count)
{
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const unsigned int at = world->ragdoll[row];
        const unsigned int sprite = world->sprite[row];
        const Reddo2dLive *const live =
            ((at != REDDO2D_NONE) && (sprite < world->sprites_count)) ? world->sprites[sprite].live : NULL;
        if ((live == NULL) || (live->rig->points == 0u) || ((world->flags[row] & REDDO2D_ALIVE) == 0u))
        {
            // a ragdoll with no pose to follow starts again at the next pose that it has
            if (at != REDDO2D_NONE)
            {
                world->ragdoll_live[at] = NULL;
            }
            continue;
        }
        PhysicsRagdoll *const ragdoll = &world->ragdolls[at];
        ragdoll_posed(world, row, live, ragdoll);
        const embed_i32 jump_x = ragdoll->target_x[0] - ragdoll->target_x_previous[0];
        const embed_i32 jump_y = ragdoll->target_y[0] - ragdoll->target_y_previous[0];
        const int jumped =
            (jump_x > RAGDOLL_JUMP) || (jump_x < -RAGDOLL_JUMP) || (jump_y > RAGDOLL_JUMP) || (jump_y < -RAGDOLL_JUMP);
        if ((world->ragdoll_live[at] != live) || jumped)
        {
            ragdoll_started(ragdoll, live, world->game->objects[world->object[row]].value[REDDO2D_OBJECT_DENSITY]);
            world->reaches_planted[at] = 0u;
            world->ragdoll_live[at] = live;
        }
        const embed_u32 bit = 1u << at;
        const int limp = world->strength[row] == 0;
        const int fell = limp && ((world->ragdolls_limp & bit) == 0u);
        ragdoll_risen(world, row, ragdoll, !limp && ((world->ragdolls_limp & bit) != 0u));
        world->ragdolls_limp = limp ? (world->ragdolls_limp | bit) : (world->ragdolls_limp & ~bit);
        const int standing = !limp && ((world->flags[row] & REDDO2D_LANDED) != 0u);
        const PhysicsMass mass = ragdoll_weighed(world, row, at, ragdoll, standing);
        ragdoll_thrown(world, row, ragdoll, fell, &mass);
        ragdoll_reached(world, row, at, live, ragdoll, limp);
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = ragdoll, .stiffness = world->strength[row],
                   .falloff = world->game->objects[world->object[row]].value[REDDO2D_OBJECT_FALLOFF],
                   .damping_kept = REDDO2D_FIXED(1) - world->damping[row], .pull = world->gravity_y[row],
                   .tiles = world->tiles, .floor = world->room_height);
        if (limp)
        {
            ragdoll_followed(world, row, ragdoll);
        }
    }
}

// The mass of the row `row`, from the bones of its ragdoll where it has one. Else it is the mass of the box of its mask
// at the density of its object
static PhysicsMass ragdoll_mass(Reddo2dWorld *world, unsigned int row)
{
    const unsigned int at = world->ragdoll[row];
    PhysicsMass mass = {0};
    if ((at != REDDO2D_NONE) && (world->ragdoll_live[at] != NULL))
    {
        EMBED_CALL(physics_body.massed, PhysicsCfg, .ragdoll = &world->ragdolls[at], .mass_out = &mass);
        return mass;
    }
    PhysicsBox box = world_box(world, row, world->x[row], world->y[row]);
    EMBED_CALL(physics_body.boxed, PhysicsCfg, .box = &box,
               .density = world->game->objects[world->object[row]].value[REDDO2D_OBJECT_DENSITY], .mass_out = &mass);
    return mass;
}

void world_ragdoll_pushed(Reddo2dWorld *world, unsigned int row, unsigned int other, embed_i32 x, embed_i32 y)
{
    if (row == REDDO2D_NONE)
    {
        return;
    }
    const PhysicsMass mass = ragdoll_mass(world, row);
    world->inverse_mass[row] = mass.inverse_mass;
    world->inverse_inertia[row] = mass.inverse_inertia;
    const int placed = other != REDDO2D_NONE;
    const unsigned int facing = placed ? other : row;
    const embed_i32 across = (world->image_xscale[facing] < 0) ? -x : x;
    const embed_i32 place_x = placed ? world->x[other] : mass.x;
    const embed_i32 place_y = placed ? world->y[other] : mass.y;
    const embed_i32 apart_x = place_x - mass.x;
    const embed_i32 apart_y = place_y - mass.y;
    const PhysicsImpulses impulse = {.rx = &apart_x, .ry = &apart_y, .jx = &across, .jy = &y};
    const embed_i32 hspeed = world->hspeed[row];
    const embed_i32 vspeed = world->vspeed[row];
    PhysicsBodies body = ragdoll_body(world, row);
    EMBED_CALL(physics_body.impulsed, PhysicsCfg, .bodies = &body, .impulses = &impulse);
    const unsigned int at = world->ragdoll[row];
    PhysicsRagdoll *const ragdoll = (at != REDDO2D_NONE) ? &world->ragdolls[at] : NULL;
    const unsigned int count = ((ragdoll != NULL) && placed) ? ragdoll->count : 0u;
    const embed_i32 speed_x = world->hspeed[row] - hspeed;
    const embed_i32 speed_y = world->vspeed[row] - vspeed;
    // the points near the place of the impulse take its speed once more, and the body bends there
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        const embed_i32 near_x = ragdoll->x[point] - place_x;
        const embed_i32 near_y = ragdoll->y[point] - place_y;
        const int near = (near_x <= REDDO2D_IMPULSE_REACH) && (near_x >= -REDDO2D_IMPULSE_REACH) &&
                         (near_y <= REDDO2D_IMPULSE_REACH) && (near_y >= -REDDO2D_IMPULSE_REACH);
        ragdoll->x_previous[point] -= near ? speed_x : 0;
        ragdoll->y_previous[point] -= near ? speed_y : 0;
    }
}
