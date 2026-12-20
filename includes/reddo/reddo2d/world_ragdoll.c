// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_ragdoll.c: the ragdolls of the instances of a world. An object with `ragdoll` takes one at its start, and a
// row that goes gives it back. Each step puts the pose of the row in the space of the room, as the targets of its
// points. The pose is the share of the way between two frames by the image index, mirrored by the scales of the row.
//
// Then the ragdoll moves toward it through includes/reddo/physics, by the strength and the damping of the row and the
// falloff of its object. Its joints stay inside the range of the frames of its skeleton, and its contacts have the
// friction and the restitution of its object. A ragdoll whose live limbs change, or whose pose jumps far in one step,
// starts again at its pose.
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
    world->ragdolls_across &= ~(1u << at);
    world->ragdolls_down &= ~(1u << at);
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

// A pose of a sprite. It has its frame and the next frame, each in the frames of its live limbs. Then comes the share
// of the way between them
typedef struct
{
    size_t from;
    size_t to;
    embed_i32 share;
} RagdollPose;

// the pose of the sprite `sprite` at the image index `index`
static RagdollPose ragdoll_pose(const Reddo2dWorld *world, unsigned int sprite, embed_i32 index)
{
    const Reddo2dSprite *const held = &world->sprites[sprite];
    // a sprite has far fewer than 32768 frames
    const embed_i32 frames = (embed_i32)held->frames;
    const embed_i32 frame = ((index >> REDDO2D_FIXED_SHIFT) < frames) ? (index >> REDDO2D_FIXED_SHIFT) : (frames - 1);
    const embed_i32 next = ((frame + 1) == frames) ? 0 : (frame + 1);
    // a frame inside the frames of the sprite is at 0 or above
    return (RagdollPose){held->live_frame[(unsigned int)frame], held->live_frame[(unsigned int)next],
                         index & (RAGDOLL_WHOLE - 1)};
}

// The value `at` of `values` at the pose `pose`. The table `values` has `width` values for each frame
static embed_i32 ragdoll_value(const embed_i32 *values, size_t width, const RagdollPose *pose, size_t at)
{
    return ragdoll_between(values[(pose->from * width) + at], values[(pose->to * width) + at], pose->share);
}

// The targets of the points of `ragdoll` at the pose of the row `row`, whose sprite plays `live`. The targets before
// the step keep the targets of the last step.
//
// A blend after a change of the sprite goes from the pose where it starts to the pose of the row. It takes
// REDDO2D_BLEND_TICKS steps, as the draw takes. Thus a change of the sprite does not pull the limbs across in one step.
// A blend from a sprite with other limbs does not run
static void ragdoll_posed(const Reddo2dWorld *world, unsigned int row, const Reddo2dLive *live, PhysicsRagdoll *ragdoll)
{
    const RagdollPose after = ragdoll_pose(world, world->sprite[row], world->image_index[row]);
    const unsigned int start = world->blend_sprite[row];
    const embed_i32 left = world->blend_ticks[row];
    const int blends = (left > 0) && (start < world->sprites_count) && (world->sprites[start].live == live);
    const RagdollPose before = blends ? ragdoll_pose(world, start, world->blend_index[row]) : after;
    // a blend has at most REDDO2D_BLEND_TICKS steps left
    const embed_i32 mixed =
        blends ? (((REDDO2D_BLEND_TICKS - left) * RAGDOLL_WHOLE) / REDDO2D_BLEND_TICKS) : RAGDOLL_WHOLE;
    const size_t width = (size_t)REDDO2D_LIVE_POINTS * 2u;
    const embed_i32 across = (world->image_xscale[row] < 0) ? -1 : 1;
    const embed_i32 down = (world->image_yscale[row] < 0) ? -1 : 1;
    for (unsigned int at = 0u; at < live->rig->points; at += 1u)
    {
        const size_t place = 2u * (size_t)at;
        const embed_i32 x = ragdoll_between(ragdoll_value(live->targets, width, &before, place),
                                            ragdoll_value(live->targets, width, &after, place), mixed);
        const embed_i32 y = ragdoll_between(ragdoll_value(live->targets, width, &before, place + 1u),
                                            ragdoll_value(live->targets, width, &after, place + 1u), mixed);
        ragdoll->target_x_previous[at] = ragdoll->target_x[at];
        ragdoll->target_y_previous[at] = ragdoll->target_y[at];
        ragdoll->target_x[at] = world->x[row] + (across * x);
        ragdoll->target_y[at] = world->y[row] + (down * y);
        ragdoll->rest[at] = ragdoll_between(ragdoll_value(live->rests, REDDO2D_LIVE_POINTS, &before, at),
                                            ragdoll_value(live->rests, REDDO2D_LIVE_POINTS, &after, at), mixed);
    }
}

// The ragdoll `ragdoll` started again at its targets, at rest, with the links of the rig of `live`. Each bone has the
// mass of its length at the density of `object`, and a root has no lump. The limits of the joints are the range of
// the frames of `live`, with the slack of `object` on each side
static void ragdoll_started(PhysicsRagdoll *ragdoll, const Reddo2dLive *live, const Reddo2dObject *object)
{
    const embed_i32 density = object->value[REDDO2D_OBJECT_DENSITY];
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
    EMBED_CALL(physics_ragdoll.limited, PhysicsCfg, .ragdoll = ragdoll, .poses = live->targets, .count = live->frames,
               .margin = object->value[REDDO2D_OBJECT_SLACK]);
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
// the row has the landed bit and some strength. The pose must also put the end of the reach at the bottom of the mask,
// or below it.
//
// A plant lies on the bottom of the mask. Thus the drive of a planted foot does not push it into the floor, and the
// friction of the foot comes from its weight alone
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
        const int floored = standing && (lift <= RAGDOLL_PLANT_NEAR);
        // a planted foot stays inside the grip of the pose, and past it the plant slides with the pose
        const int held = floored && ((world->reaches_planted[at] & bit) != 0u);
        plant[0] = held ? (foot_x - ragdoll_gripped(foot_x - plant[0])) : foot_x;
        plant[1] = floored ? box.bottom : foot_y;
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
// row keeps its place down, and its own motion and the solid tiles move it down. The solid tiles stop the mask of a
// solid row on that move across. Thus the mask of a limp row does not go into a wall, and the row rises outside it
static void ragdoll_followed(Reddo2dWorld *world, unsigned int row, const PhysicsRagdoll *ragdoll)
{
    const embed_i32 offset = ragdoll->target_x[0] - world->x[row];
    world->hspeed[row] = ragdoll->x[0] - ragdoll->x_previous[0];
    const embed_i32 move = (ragdoll->x[0] - offset) - world->x[row];
    PhysicsBox box = world_box(world, row, world->x[row], world->y[row]);
    const embed_i32 left = box.left;
    const int solid = (world->tiles != NULL) && ((world->flags[row] & REDDO2D_SOLID) != 0u);
    if (solid)
    {
        (void)EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = world->tiles, .box = &box, .dx = move);
    }
    world->x[row] += solid ? (box.left - left) : move;
}

// `place` mirrored about `axis`
static embed_i32 ragdoll_mirrored(embed_i32 place, embed_i32 axis)
{
    // a point of a ragdoll and a plant lie inside 512 pixels of the place of the row, and so does the mirror
    return (embed_i32)((2 * (embed_i64)axis) - (embed_i64)place);
}

// The ragdoll `ragdoll`, the ragdoll `at` of the row `row`, mirrored where the row turned since the last step. A turn
// across mirrors each point, each target and each plant about the place of the row before the step. A turn upside down
// mirrors them about its place down. Each point keeps its speed, and the angle and the spin of the row change sign.
//
// Thus the body turns at once, as its sprite turns, and its limbs do not swing across. A ragdoll turns only where
// `kept` is 1, the ragdoll keeps its live limbs, and it is not limp
static void ragdoll_turned(Reddo2dWorld *world, unsigned int row, unsigned int at, PhysicsRagdoll *ragdoll, int kept)
{
    const embed_u32 bit = 1u << at;
    const int across = world->image_xscale[row] < 0;
    const int down = world->image_yscale[row] < 0;
    const int turns = kept && (world->strength[row] != 0);
    const int turned_across = turns && (across != ((world->ragdolls_across & bit) != 0u));
    const int turned_down = turns && (down != ((world->ragdolls_down & bit) != 0u));
    world->ragdolls_across = across ? (world->ragdolls_across | bit) : (world->ragdolls_across & ~bit);
    world->ragdolls_down = down ? (world->ragdolls_down | bit) : (world->ragdolls_down & ~bit);
    const embed_i32 axis_x = world->xprevious[row];
    const embed_i32 axis_y = world->yprevious[row];
    for (unsigned int point = 0u; (turned_across || turned_down) && (point < ragdoll->count); point += 1u)
    {
        const embed_i32 speed_x = ragdoll->x[point] - ragdoll->x_previous[point];
        const embed_i32 speed_y = ragdoll->y[point] - ragdoll->y_previous[point];
        ragdoll->x[point] = turned_across ? ragdoll_mirrored(ragdoll->x[point], axis_x) : ragdoll->x[point];
        ragdoll->y[point] = turned_down ? ragdoll_mirrored(ragdoll->y[point], axis_y) : ragdoll->y[point];
        ragdoll->x_previous[point] = ragdoll->x[point] - speed_x;
        ragdoll->y_previous[point] = ragdoll->y[point] - speed_y;
        ragdoll->target_x[point] =
            turned_across ? ragdoll_mirrored(ragdoll->target_x[point], axis_x) : ragdoll->target_x[point];
        ragdoll->target_y[point] =
            turned_down ? ragdoll_mirrored(ragdoll->target_y[point], axis_y) : ragdoll->target_y[point];
    }
    for (unsigned int reach = 0u; reach < REDDO2D_LIVE_REACHES; reach += 1u)
    {
        const int planted = (world->reaches_planted[at] & (1u << reach)) != 0u;
        embed_i32 *const plant = world->plant_place[at][reach];
        plant[0] = (planted && turned_across) ? ragdoll_mirrored(plant[0], axis_x) : plant[0];
        plant[1] = (planted && turned_down) ? ragdoll_mirrored(plant[1], axis_y) : plant[1];
    }
    // the angle of a row springs back inside a turn, and its spin stays far inside 32 bits. Each sign changes safely
    const int flipped = turned_across != turned_down;
    world->phy_rotation[row] = flipped ? -world->phy_rotation[row] : world->phy_rotation[row];
    world->phy_angular_velocity[row] = flipped ? -world->phy_angular_velocity[row] : world->phy_angular_velocity[row];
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
        ragdoll_turned(world, row, at, ragdoll, world->ragdoll_live[at] == live);
        ragdoll_posed(world, row, live, ragdoll);
        const embed_i32 jump_x = ragdoll->target_x[0] - ragdoll->target_x_previous[0];
        const embed_i32 jump_y = ragdoll->target_y[0] - ragdoll->target_y_previous[0];
        const int jumped =
            (jump_x > RAGDOLL_JUMP) || (jump_x < -RAGDOLL_JUMP) || (jump_y > RAGDOLL_JUMP) || (jump_y < -RAGDOLL_JUMP);
        if ((world->ragdoll_live[at] != live) || jumped)
        {
            ragdoll_started(ragdoll, live, &world->game->objects[world->object[row]]);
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
        const embed_i32 *const values = world->game->objects[world->object[row]].value;
        const int mirrored = (world->image_xscale[row] < 0) != (world->image_yscale[row] < 0);
        EMBED_CALL(physics_ragdoll.stepped, PhysicsCfg, .ragdoll = ragdoll, .stiffness = world->strength[row],
                   .falloff = values[REDDO2D_OBJECT_FALLOFF], .damping_ratio = world->damping[row],
                   .pull_x = world->gravity_x[row], .pull_y = world->gravity_y[row],
                   .static_friction = values[REDDO2D_OBJECT_STATIC_FRICTION],
                   .dynamic_friction = values[REDDO2D_OBJECT_DYNAMIC_FRICTION],
                   .restitution = values[REDDO2D_OBJECT_RESTITUTION], .mirrored = mirrored, .tiles = world->tiles,
                   .floor = world->room_height);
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

embed_i32 world_ragdoll_room(const Reddo2dWorld *world, unsigned int row, embed_i32 x)
{
    const unsigned int at = world->ragdoll[row];
    if ((at == REDDO2D_NONE) || (world->ragdoll_live[at] == NULL) || (world->strength[row] != 0) ||
        (world->tiles == NULL))
    {
        return x;
    }
    const PhysicsRagdoll *const ragdoll = &world->ragdolls[at];
    embed_i32 room = x;
    for (unsigned int point = 0u; (room != 0) && (point < ragdoll->count); point += 1u)
    {
        PhysicsBox box = {.left = ragdoll->x[point],
                          .top = ragdoll->y[point],
                          .right = ragdoll->x[point] + 1,
                          .bottom = ragdoll->y[point] + 1,
                          .body = point};
        (void)EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = world->tiles, .box = &box, .dx = room);
        const embed_i32 went = box.left - ragdoll->x[point];
        // a point that goes the other way, or no way, leaves no room. A shorter move is the new room
        const int along = (room < 0) ? (went < 0) : (went > 0);
        const int shorter = (room < 0) ? (went > room) : (went < room);
        room = !along ? 0 : (shorter ? went : room);
    }
    return room;
}

void world_ragdoll_moved(Reddo2dWorld *world, unsigned int row, embed_i32 x, embed_i32 asked)
{
    const unsigned int at = world->ragdoll[row];
    if ((at == REDDO2D_NONE) || (world->ragdoll_live[at] == NULL) || (world->strength[row] != 0))
    {
        return;
    }
    PhysicsRagdoll *const ragdoll = &world->ragdolls[at];
    for (unsigned int point = 0u; point < ragdoll->count; point += 1u)
    {
        const embed_i32 speed_x = ragdoll->x[point] - ragdoll->x_previous[point];
        // the push is a contact, and it stops the speed against it
        const int against = (asked > 0) ? (speed_x < 0) : ((asked < 0) && (speed_x > 0));
        ragdoll->x[point] += x;
        ragdoll->x_previous[point] = ragdoll->x[point] - (against ? 0 : speed_x);
    }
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
