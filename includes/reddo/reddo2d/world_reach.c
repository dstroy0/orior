// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_reach.c: the reaches of the ragdolls of a world. An action sets the place of a reach for the next step.
// Else a foot on the floor stays at its plant, inside the grip of the pose
#include "memoria_operor/memoria_operor.h"
#include "world_internal.h"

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
void world_ragdoll_reached(Reddo2dWorld *world, unsigned int row, unsigned int at, const Reddo2dLive *live,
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
        ((at != REDDO2D_NONE) && (sprite < world->sprites_count)) ? world->sprites[sprite].live : EMBED_NULL;
    const unsigned int reaches = (live != EMBED_NULL) ? live->rig->reaches : 0u;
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
        ((at != REDDO2D_NONE) && (sprite < world->sprites_count)) ? world->sprites[sprite].live : EMBED_NULL;
    const unsigned int reaches =
        ((live != EMBED_NULL) && (world->ragdoll_live[at] != EMBED_NULL)) ? live->rig->reaches : 0u;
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
