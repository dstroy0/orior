// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_physics.c: the physics constraint of a pose, as PhysicsConstraint.update of the runtimes of Spine gives it. The
// bone of the constraint has four springs. The springs of x and y follow the moves of the bone. The springs of the turn
// and the scale follow its tip. Each spring steps on the clock of the constraint, by the fixed step of its `fps`
// (includes/reddo/physics).
//
// The skeleton is at a scale of 1, and y goes down, as Spine gives it with yDown. Thus gravity pulls to y above 0. The
// state of each constraint lies in the Reddo2dPhysics of the world call, so that it lasts from one pose to the next
#include "memoria_operor/memoria_operor.h"
#include "pose_internal.h"

// the turn of a whole circle, and its inverse
#define PHYSICS_CIRCLE (2.0f * (float)ARITH_PI)
#define PHYSICS_CIRCLE_INVERSE (1.0f / PHYSICS_CIRCLE)
// the end of the range of an offset and of a speed of a spring
#define PHYSICS_FAR 1.0e9f

// The values of one update: the weights of the springs, the limit of a move, and the mix. Then the step and the
// count of whole steps, and the damping, the strength, the mass, the wind and the gravity of one step
typedef struct
{
    float weight_x;
    float weight_y;
    float weight_rotate;
    float weight_shear;
    float weight_scale;
    unsigned int scale_mode;
    float limit;
    float mix;
    float step;
    unsigned int steps;
    float damping;
    float strength;
    float mass_step;
    float wind;
    float gravity;
    float reference;
} PhysicsUpdate;

// a value kept between `-limit` and `limit`
static float physics_limited(float value, float limit)
{
    return (value > limit) ? limit : ((value < -limit) ? -limit : value);
}

// 1 where `value` passes `limit` on either side
static unsigned int physics_passes(float value, float limit)
{
    return (unsigned int)((value > limit) | (value < -limit));
}

// The spring `spring` brought to rest where its numbers leave their range. Too few steps a second for a strong spring
// make each swing larger than the one before. 1 where it was so
static unsigned int physics_spring_held(PhysicsSpring *spring)
{
    // a number that is no number is not inside the range either
    const int inside = (arith_abs_f32(spring->offset) < PHYSICS_FAR) && (arith_abs_f32(spring->velocity) < PHYSICS_FAR);
    spring->offset = inside ? spring->offset : 0.0f;
    spring->velocity = inside ? spring->velocity : 0.0f;
    return inside ? 0u : 1u;
}

// one step of the spring `spring` under the force `force`
static void physics_spring_put(PhysicsSpring *spring, const PhysicsUpdate *update, float force)
{
    EMBED_CALL(physics_spring.stepped, PhysicsCfg, .spring = spring, .force = force, .strength = update->strength,
               .mass_step = update->mass_step, .step = update->step, .damping = update->damping);
}

void pose_physics_reset(Reddo2dPhysicsConstraint *state, double time)
{
    const float step = state->clock.step;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state, .val = 0, .bytes = EMBED_SIZEOF(*state));
    state->clock.step = step;
    state->last_time = time;
    state->reset = 1u;
}

// The x and the y springs of `state` after the move of the bone `bone` since the update before, then the bone moved by
// their offsets. A move counts by the inertia, and the limit holds it. Both springs step, and a weight of 0 keeps
// the offset of its spring off the bone
static void physics_moved(Reddo2dPhysicsConstraint *state, const PhysicsUpdate *update, Reddo2dPoseBone *bone,
                          float inertia, float limit)
{
    const float across = (state->ux - bone->world_x) * inertia;
    const float down = (state->uy - bone->world_y) * inertia;
    state->limited |= physics_passes(across, limit) | physics_passes(down, limit);
    state->x.offset += physics_limited(across, limit);
    state->ux = bone->world_x;
    state->y.offset += physics_limited(down, limit);
    state->uy = bone->world_y;
    for (unsigned int each = 0u; each < update->steps; each += 1u)
    {
        physics_spring_put(&state->x, update, update->wind * update->reference);
        physics_spring_put(&state->y, update, -update->gravity * update->reference);
    }
    state->failed |= physics_spring_held(&state->x) | physics_spring_held(&state->y);
    bone->world_x += state->x.offset * update->mix * update->weight_x;
    bone->world_y += state->y.offset * update->mix * update->weight_y;
}

// The turn and the scale springs of `state` after the move of the tip of the bone `bone` of `length`. Both springs
// step. With no turn and no shear, the mix of the turn is 0, and the turn spring leaves the angle as it is
static void physics_turned(Reddo2dPhysicsConstraint *state, const PhysicsUpdate *update, const Reddo2dPoseBone *bone,
                           float length, float inertia, float limit)
{
    const float turn = arith_atan2_f32(bone->c, bone->a);
    state->limited |=
        physics_passes(state->cx - bone->world_x, limit) | physics_passes(state->cy - bone->world_y, limit);
    const float dx = physics_limited(state->cx - bone->world_x, limit);
    const float dy = physics_limited(state->cy - bone->world_y, limit);
    const float mix_turn = (update->weight_rotate + update->weight_shear) * update->mix;
    const float r = arith_atan2_f32(dy + state->ty, dx + state->tx) - turn - (state->rotate.offset * mix_turn);
    state->rotate.offset += (r - (arith_ceil_f32((r * PHYSICS_CIRCLE_INVERSE) - 0.5f) * PHYSICS_CIRCLE)) * inertia;
    float angle = (state->rotate.offset * mix_turn) + turn;
    float cos = arith_cos_f32(angle);
    float sin = arith_sin_f32(angle);
    const float reach = length * arith_hypot_f32(bone->a, bone->c);
    // a bone of no length takes no stretch
    const float spread = (reach > 0.0f) ? (inertia / reach) : 0.0f;
    state->scale.offset += ((dx * cos) + (dy * sin)) * spread;
    const float lever = length / update->reference;
    for (unsigned int each = 0u; each < update->steps; each += 1u)
    {
        physics_spring_put(&state->scale, update, (update->wind * cos) - (update->gravity * sin));
        physics_spring_put(&state->rotate, update, -((update->wind * sin) + (update->gravity * cos)) * lever);
        angle = (state->rotate.offset * mix_turn) + turn;
        cos = arith_cos_f32(angle);
        sin = arith_sin_f32(angle);
    }
    state->failed |= physics_spring_held(&state->scale) | physics_spring_held(&state->rotate);
}

// the bone `bone` turned and scaled by the offsets of the turn and the scale springs of `state`
static void physics_posed(const Reddo2dPhysicsConstraint *state, const PhysicsUpdate *update, Reddo2dPoseBone *bone)
{
    // with a shear, the turn of the y axis is the turn alone, and the x axis takes the shear too
    const float offset = state->rotate.offset * update->mix;
    const float turn_b = offset * update->weight_rotate;
    const float turn_a = turn_b + (offset * update->weight_shear);
    // a weight of 0 gives a turn of 0 and a scale of 1, whose cosine, sine and product are exact
    const float cos_b = arith_cos_f32(turn_b);
    const float sin_b = arith_sin_f32(turn_b);
    const float b = bone->b;
    bone->b = (cos_b * b) - (sin_b * bone->d);
    bone->d = (sin_b * b) + (cos_b * bone->d);
    const float cos_a = arith_cos_f32(turn_a);
    const float sin_a = arith_sin_f32(turn_a);
    const float a = bone->a;
    const float scale = 1.0f + (state->scale.offset * update->mix * update->weight_scale);
    bone->a = ((cos_a * a) - (sin_a * bone->c)) * scale;
    bone->c = ((sin_a * a) + (cos_a * bone->c)) * scale;
    // past the least scale, the volume of Spine goes on a line and not up without a bound
    const float size = arith_abs_f32(scale);
    const float volume = (size >= 0.7f) ? (1.0f / size) : (4.0f - (3.67347f * size));
    const float other = (update->scale_mode == REDDO2D_SCALE_VOLUME) ? volume : 1.0f;
    const float down = (update->scale_mode == REDDO2D_SCALE_UNIFORM) ? scale : other;
    bone->b *= down;
    bone->d *= down;
}

// The values of one update of the constraint of `values` from the time `delta` since the update before. The clock of
// `state` gives the whole steps
static PhysicsUpdate physics_update_of(const Reddo2dPose *pose, const float *values, Reddo2dPhysicsConstraint *state,
                                       float delta)
{
    PhysicsUpdate update = {.weight_x = values[REDDO2D_PHYSICS_X],
                            .weight_y = values[REDDO2D_PHYSICS_Y],
                            .weight_rotate = values[REDDO2D_PHYSICS_ROTATE],
                            .weight_shear = values[REDDO2D_PHYSICS_SHEAR_X],
                            .weight_scale = values[REDDO2D_PHYSICS_SCALE_X],
                            // the mode is a small whole number
                            .scale_mode = (unsigned int)values[REDDO2D_PHYSICS_SCALE_Y],
                            .limit = values[REDDO2D_PHYSICS_LIMIT] * delta,
                            .mix = values[REDDO2D_PHYSICS_MIX],
                            .strength = values[REDDO2D_PHYSICS_STRENGTH],
                            .wind = values[REDDO2D_PHYSICS_WIND],
                            // Spine with yDown turns the sign of the gravity of the springs of the tip
                            .gravity = -values[REDDO2D_PHYSICS_GRAVITY],
                            // the scale of the physics is far inside the range of a float
                            .reference = (float)pose->skeleton->reference_scale};
    const float fps = values[REDDO2D_PHYSICS_FPS];
    update.step = (fps > 0.0f) ? (1.0f / fps) : 0.0f;
    state->clock.step = update.step;
    update.steps = EMBED_CALL(physics_clock.steps, PhysicsCfg, .clock = &state->clock, .elapsed = delta);
    update.damping =
        EMBED_CALL(physics_spring.damping, PhysicsCfg, .damping = values[REDDO2D_PHYSICS_DAMPING], .step = update.step);
    const float mass = values[REDDO2D_PHYSICS_MASS];
    update.mass_step = (mass > 0.0f) ? (update.step / mass) : 0.0f;
    return update;
}

void pose_physics_applied(Reddo2dPose *pose, unsigned int constraint_at, unsigned char *moved)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dConstraint *const constraint = &skeleton->constraints[constraint_at];
    const float *const values = pose->constraint[constraint_at];
    const unsigned int mode = pose->physics_mode;
    if ((pose->physics == EMBED_NULL) || (mode == REDDO2D_PHYSICS_NONE) || (values[REDDO2D_PHYSICS_MIX] == 0.0f))
    {
        return;
    }
    Reddo2dPhysicsConstraint *const state = &pose->physics->constraints[constraint_at];
    const unsigned int bone_at = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link]);
    Reddo2dPoseBone *const bone = &pose->bones[bone_at];
    const float length = (float)skeleton->bones[bone_at].value[REDDO2D_BONE_LENGTH];
    if (mode == REDDO2D_PHYSICS_RESET)
    {
        pose_physics_reset(state, pose->time);
    }
    // the time since the update before is a frame or a few, far inside the range of a float
    const float delta = (mode == REDDO2D_PHYSICS_POSE)
                            ? 0.0f
                            : (float)((pose->time > state->last_time) ? (pose->time - state->last_time) : 0.0);
    PhysicsUpdate update = physics_update_of(pose, values, state, (state->reset != 0u) ? 0.0f : delta);
    state->limited = (mode == REDDO2D_PHYSICS_POSE) ? state->limited : 0u;
    state->last_time = (mode == REDDO2D_PHYSICS_POSE) ? state->last_time : pose->time;
    if (mode == REDDO2D_PHYSICS_POSE)
    {
        bone->world_x += state->x.offset * update.mix * update.weight_x;
        bone->world_y += state->y.offset * update.mix * update.weight_y;
    }
    else if (state->reset != 0u)
    {
        state->reset = 0u;
        state->ux = bone->world_x;
        state->uy = bone->world_y;
    }
    else
    {
        const float inertia = values[REDDO2D_PHYSICS_INERTIA];
        if ((update.weight_x > 0.0f) || (update.weight_y > 0.0f))
        {
            physics_moved(state, &update, bone, inertia, update.limit);
        }
        if ((update.weight_rotate > 0.0f) || (update.weight_shear > 0.0f) || (update.weight_scale > 0.0f))
        {
            physics_turned(state, &update, bone, length, inertia, update.limit);
        }
    }
    if (mode != REDDO2D_PHYSICS_POSE)
    {
        state->cx = bone->world_x;
        state->cy = bone->world_y;
    }
    physics_posed(state, &update, bone);
    if (mode != REDDO2D_PHYSICS_POSE)
    {
        state->tx = length * bone->a;
        state->ty = length * bone->c;
    }
    pose_bone_applied(pose, bone_at);
    moved[bone_at] = 1u;
}
