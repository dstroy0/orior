// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit.c: the transform tools of the setup mode of Spine on one bone. Rotate and Shear add the turn of the pointer to
// the value of the statement. Translate moves the origin in the world, and the parent gives the place back. Scale
// stretches the matrix of the bone along its axes. The values come back from that matrix through the parent, as the
// pose gives them (pose_internal.h). The statement takes the new values through its words (statement.h).
//
// The number fields of the toolbar read and set the values of a tool in its axes, from the same record of a drag
#include "edit_internal.h"

// the least length of an axis, a determinant or a scale that a tool divides by
#define EDIT_SMALL 0.0001f
// the values of a bone that a tool changes: the place, the turn, the scale, the shear and the length
#define EDIT_KEYS (REDDO2D_BONE_LENGTH + 1u)

// the degrees of a step of Rotate with Shift
#define EDIT_ROTATION_STEP 15.0f

// the words of the keys that a tool changes, in the order of the values of a bone (skeleton.h)
static const char *const s_edit_keys[EDIT_KEYS] = {"x",      "y",      "rotation", "scaleX",
                                                   "scaleY", "shearX", "shearY",   "length"};

// a matrix of the drag as the pose holds one
static PoseMatrix edit_matrix(Reddo2dEditMatrix matrix)
{
    return (PoseMatrix){.a = matrix.a, .b = matrix.b, .c = matrix.c, .d = matrix.d, .x = matrix.x, .y = matrix.y};
}

// the angle of the place `x`, `y` round the origin of the bone of `drag`, in degrees
static float edit_angle(const Reddo2dEditDrag *drag, float x, float y)
{
    return arith_atan2_f32(y - drag->world.y, x - drag->world.x) * POSE_DEGREES;
}

// The sign of a turn of the world on the values of the bone. It is -1 where the parent reflects and the bone takes the
// reflection of its parent, else 1
static float edit_turn_sign(const Reddo2dEditDrag *drag)
{
    const Reddo2dEditMatrix *const parent = &drag->parent;
    const int reflected = ((parent->a * parent->d) - (parent->b * parent->c)) < 0.0f;
    const unsigned int inherit = drag->local.inherit;
    const int takes = !drag->root && ((inherit == REDDO2D_INHERIT_NORMAL) || (inherit == REDDO2D_INHERIT_NO_SCALE));
    return (reflected && takes) ? -1.0f : 1.0f;
}

void reddo2d_edit_begun(const Reddo2dEditCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dPoseBone *const bone = &pose->bones[args->bone];
    const PoseMatrix parent = pose_parent(pose, args->bone);
    Reddo2dEditDrag *const drag = args->drag;
    *drag = (Reddo2dEditDrag){
        .tool = args->tool,
        .axes = args->axes,
        .parent = {parent.a, parent.b, parent.c, parent.d, parent.x, parent.y},
        .world = {bone->a, bone->b, bone->c, bone->d, bone->world_x, bone->world_y},
        .local = bone->local,
        .root = (pose->skeleton->bones[args->bone].parent == REDDO2D_NONE) ? 1u : 0u,
        .from_x = args->x,
        .from_y = args->y,
        .last_x = args->x,
        .last_y = args->y,
    };
    // Shear takes the axis of the bone that lies nearer the press
    const float across = args->x - bone->world_x;
    const float down = args->y - bone->world_y;
    const float along_x = arith_abs_f32((across * bone->a) + (down * bone->c)) /
                          arith_max_f32(arith_hypot_f32(bone->a, bone->c), EDIT_SMALL);
    const float along_y = arith_abs_f32((across * bone->b) + (down * bone->d)) /
                          arith_max_f32(arith_hypot_f32(bone->b, bone->d), EDIT_SMALL);
    drag->shear_x = (along_x >= along_y) ? 1u : 0u;
}

// The share of the stretch along each axis of `basis`, from the press to the place `x`, `y`, into `share`. An axis
// along which the press is within `grip` of the origin keeps a share of 1
static void edit_shares(const Reddo2dEditDrag *drag, PoseMatrix basis, float x, float y, float grip, float *share)
{
    const float whole = (basis.a * basis.d) - (basis.b * basis.c);
    const float inverse = (arith_abs_f32(whole) > EDIT_SMALL) ? (1.0f / whole) : 0.0f;
    const float from_x = drag->from_x - drag->world.x;
    const float from_y = drag->from_y - drag->world.y;
    const float to_x = x - drag->world.x;
    const float to_y = y - drag->world.y;
    const float from[2] = {((basis.d * from_x) - (basis.b * from_y)) * inverse,
                           ((basis.a * from_y) - (basis.c * from_x)) * inverse};
    const float to[2] = {((basis.d * to_x) - (basis.b * to_y)) * inverse,
                         ((basis.a * to_y) - (basis.c * to_x)) * inverse};
    const float lengths[2] = {arith_hypot_f32(basis.a, basis.c), arith_hypot_f32(basis.b, basis.d)};
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const int held = arith_abs_f32(from[axis]) * lengths[axis] > grip;
        share[axis] = held ? (to[axis] / from[axis]) : 1.0f;
    }
}

void edit_values_carried(const Reddo2dPoseValues *before, const Reddo2dPoseValues *after, Reddo2dPoseValues *values)
{
    const int scaled_x = arith_abs_f32(before->scale_x) > EDIT_SMALL;
    const int scaled_y = arith_abs_f32(before->scale_y) > EDIT_SMALL;
    values->rotation += pose_wrapped(after->rotation - before->rotation);
    values->scale_x *= scaled_x ? (after->scale_x / before->scale_x) : 1.0f;
    values->scale_y *= scaled_y ? (after->scale_y / before->scale_y) : 1.0f;
    values->shear_y += pose_wrapped(after->shear_y - before->shear_y);
}

// The scale of `drag` to the place `x`, `y` into `values`. In the axes Local, each share multiplies the scale of its
// axis. In the axes Parent or World, the stretch acts on the matrix of the bone, and the values come back from it
static unsigned int edit_scaled(const Reddo2dEditDrag *drag, float x, float y, float grip, Reddo2dPoseValues *values)
{
    const int local = drag->axes == REDDO2D_AXES_LOCAL;
    const PoseMatrix world = edit_matrix(drag->world);
    const PoseMatrix identity = {.a = 1.0f, .d = 1.0f};
    const PoseMatrix basis =
        local ? world : ((drag->axes == REDDO2D_AXES_PARENT) ? edit_matrix(drag->parent) : identity);
    float share[2];
    edit_shares(drag, basis, x, y, grip, share);
    if (local)
    {
        values->scale_x = drag->local.scale_x * share[0];
        values->scale_y = drag->local.scale_y * share[1];
        return REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y);
    }
    // the stretch is the basis, then the shares, then the inverse of the basis
    const float whole = (basis.a * basis.d) - (basis.b * basis.c);
    const float inverse = (arith_abs_f32(whole) > EDIT_SMALL) ? (1.0f / whole) : 0.0f;
    const float sa = ((basis.a * share[0] * basis.d) - (basis.b * share[1] * basis.c)) * inverse;
    const float sb = ((basis.b * share[1] * basis.a) - (basis.a * share[0] * basis.b)) * inverse;
    const float sc = ((basis.c * share[0] * basis.d) - (basis.d * share[1] * basis.c)) * inverse;
    const float sd = ((basis.d * share[1] * basis.a) - (basis.c * share[0] * basis.b)) * inverse;
    const PoseMatrix stretched = {.a = (sa * world.a) + (sb * world.c),
                                  .b = (sa * world.b) + (sb * world.d),
                                  .c = (sc * world.a) + (sd * world.c),
                                  .d = (sc * world.b) + (sd * world.d),
                                  .x = world.x,
                                  .y = world.y};
    const PoseMatrix parent = edit_matrix(drag->parent);
    Reddo2dPoseValues before = drag->local;
    Reddo2dPoseValues after = drag->local;
    pose_values_found(parent, world, (int)drag->root, &before);
    pose_values_found(parent, stretched, (int)drag->root, &after);
    edit_values_carried(&before, &after, values);
    return REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) |
           REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y);
}

// The move of the origin of `drag` by the move of the pointer, with the place given back through the parent
static unsigned int edit_translated(const Reddo2dEditDrag *drag, float x, float y, Reddo2dPoseValues *values)
{
    const Reddo2dEditMatrix *const parent = &drag->parent;
    const float across = drag->world.x + (x - drag->from_x) - parent->x;
    const float down = drag->world.y + (y - drag->from_y) - parent->y;
    const float whole = (parent->a * parent->d) - (parent->b * parent->c);
    const float inverse = (arith_abs_f32(whole) > EDIT_SMALL) ? (1.0f / whole) : 0.0f;
    values->x = ((across * parent->d) - (down * parent->b)) * inverse;
    values->y = ((down * parent->a) - (across * parent->c)) * inverse;
    return REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y);
}

// the move of the drag, with its values whole
static unsigned int edit_moved(const Reddo2dEditCfg *args)
{
    Reddo2dEditDrag *const drag = args->drag;
    drag->turned += pose_wrapped(edit_angle(drag, args->x, args->y) - edit_angle(drag, drag->last_x, drag->last_y));
    drag->last_x = args->x;
    drag->last_y = args->y;
    Reddo2dPoseValues *const values = args->values_out;
    *values = drag->local;
    const float turn = edit_turn_sign(drag) * drag->turned;
    switch (drag->tool)
    {
    case REDDO2D_TOOL_ROTATE:
        values->rotation = drag->local.rotation + turn;
        // with Shift, the rotation goes by whole steps, as in Spine
        values->rotation = ((args->keep & REDDO2D_EDIT_ANGLE) != 0u)
                               ? (arith_round_f32(values->rotation / EDIT_ROTATION_STEP) * EDIT_ROTATION_STEP)
                               : values->rotation;
        return REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION);
    case REDDO2D_TOOL_TRANSLATE:
        return edit_translated(drag, args->x, args->y, values);
    case REDDO2D_TOOL_SCALE:
        return edit_scaled(drag, args->x, args->y, args->grip, values);
    default:
        values->shear_x = drag->local.shear_x + (drag->shear_x ? turn : 0.0f);
        values->shear_y = drag->local.shear_y + (drag->shear_x ? 0.0f : turn);
        return REDDO2D_EDIT_BIT(drag->shear_x ? REDDO2D_BONE_SHEAR_X : REDDO2D_BONE_SHEAR_Y);
    }
}

float edit_rounded(float value, float round)
{
    return arith_round_f32(value * round) / round;
}

unsigned int edit_values_rounded(Reddo2dPoseValues *values, const Reddo2dPoseValues *from, unsigned int keys)
{
    const float before[EDIT_KEYS] = {from->x,       from->y,       from->rotation, from->scale_x,
                                     from->scale_y, from->shear_x, from->shear_y,  from->length};
    unsigned int differs = 0u;
    float *const value[EDIT_KEYS] = {&values->x,       &values->y,       &values->rotation, &values->scale_x,
                                     &values->scale_y, &values->shear_x, &values->shear_y,  &values->length};
    for (unsigned int key = 0u; key < EDIT_KEYS; key += 1u)
    {
        const int scale = (key == REDDO2D_BONE_SCALE_X) || (key == REDDO2D_BONE_SCALE_Y);
        const float round = scale ? EDIT_DRAG_SCALE : EDIT_DRAG;
        const float rounded = edit_rounded(*value[key], round);
        const int named = (keys & REDDO2D_EDIT_BIT(key)) != 0u;
        *value[key] = named ? rounded : *value[key];
        differs |= (named && (rounded != edit_rounded(before[key], round))) ? REDDO2D_EDIT_BIT(key) : 0u;
    }
    return differs;
}

unsigned int reddo2d_edit_moved(const Reddo2dEditCfg *args)
{
    const unsigned int changed = edit_moved(args);
    // a tool writes each of its values, also one that the round leaves the same
    (void)edit_values_rounded(args->values_out, &args->drag->local, changed);
    return changed;
}

// The degrees `turn` brought into 0 to 360, without 360
static float edit_circled(float turn)
{
    const float circled = turn - (arith_floor_f32(turn / 360.0f) * 360.0f);
    // a turn just under 0 can round up to a whole circle
    return (circled < 360.0f) ? circled : 0.0f;
}

unsigned int reddo2d_edit_values_read(const Reddo2dEditCfg *args)
{
    const Reddo2dEditDrag *const drag = args->drag;
    const Reddo2dPoseValues *const local = &drag->local;
    const int world = args->axes == REDDO2D_AXES_WORLD;
    float *const value = args->transform_out;
    value[1] = 0.0f;
    switch (args->tool)
    {
    case REDDO2D_TOOL_ROTATE:
        value[0] = world ? edit_circled(arith_atan2_f32(drag->world.c, drag->world.a) * POSE_DEGREES) : local->rotation;
        return 1u;
    case REDDO2D_TOOL_TRANSLATE:
        value[0] = world ? (drag->world.x - args->pose_read->x) : local->x;
        value[1] = world ? (drag->world.y - args->pose_read->y) : local->y;
        if (args->axes == REDDO2D_AXES_LOCAL)
        {
            // the place goes onto the axes of the bone, which its rotation turns
            const float cosine = pose_cos(local->rotation);
            const float sine = pose_sin(local->rotation);
            value[0] = (local->x * cosine) + (local->y * sine);
            value[1] = (local->y * cosine) - (local->x * sine);
        }
        return 2u;
    case REDDO2D_TOOL_SCALE:
        // the scale in the world is the length of each axis of the bone, with the scale of each parent in it
        value[0] = world ? arith_hypot_f32(drag->world.a, drag->world.c) : local->scale_x;
        value[1] = world ? arith_hypot_f32(drag->world.b, drag->world.d) : local->scale_y;
        return 2u;
    default:
        value[0] = local->shear_x;
        value[1] = local->shear_y;
        return 2u;
    }
}

// The rotation of the bone of `drag` that turns its axis x to `turn` degrees in the world, nearest to its rotation now.
// The parent gives the axis back where the bone takes its whole matrix. Else the bone turns by the change of the angle
static float edit_rotation_world(const Reddo2dEditDrag *drag, float turn)
{
    const Reddo2dEditMatrix *const parent = &drag->parent;
    const float now = arith_atan2_f32(drag->world.c, drag->world.a) * POSE_DEGREES;
    const float change = pose_wrapped(edit_circled(turn) - edit_circled(now));
    const float whole = (parent->a * parent->d) - (parent->b * parent->c);
    if ((drag->local.inherit != REDDO2D_INHERIT_NORMAL) || (arith_abs_f32(whole) <= EDIT_SMALL))
    {
        return drag->local.rotation + (edit_turn_sign(drag) * change);
    }
    const float inverse = 1.0f / whole;
    const float cosine = pose_cos(turn);
    const float sine = pose_sin(turn);
    const float across = ((cosine * parent->d) - (sine * parent->b)) * inverse;
    const float down = ((sine * parent->a) - (cosine * parent->c)) * inverse;
    // a scale below 0 points the axis the other way
    const float flipped = (drag->local.scale_x < 0.0f) ? 180.0f : 0.0f;
    const float rotation = (arith_atan2_f32(down, across) * POSE_DEGREES) - drag->local.shear_x - flipped;
    return drag->local.rotation + pose_wrapped(edit_circled(rotation - drag->local.rotation));
}

unsigned int reddo2d_edit_values_put(const Reddo2dEditCfg *args)
{
    const Reddo2dEditDrag *const drag = args->drag;
    Reddo2dPoseValues *const values = args->values_out;
    const int second = args->options != 0u;
    const int world = args->axes == REDDO2D_AXES_WORLD;
    *values = drag->local;
    switch (args->tool)
    {
    case REDDO2D_TOOL_ROTATE:
        values->rotation = world ? edit_rotation_world(drag, args->x) : args->x;
        return REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION);
    case REDDO2D_TOOL_TRANSLATE:
        if (world)
        {
            // the move in the world from the place of the drag is that of the one number
            const float place[2] = {drag->world.x - args->pose_read->x, drag->world.y - args->pose_read->y};
            return edit_translated(drag, drag->from_x + (second ? 0.0f : (args->x - place[0])),
                                   drag->from_y + (second ? (args->x - place[1]) : 0.0f), values);
        }
        if (args->axes == REDDO2D_AXES_LOCAL)
        {
            const float cosine = pose_cos(values->rotation);
            const float sine = pose_sin(values->rotation);
            const float across = second ? ((values->x * cosine) + (values->y * sine)) : args->x;
            const float down = second ? args->x : ((values->y * cosine) - (values->x * sine));
            values->x = (across * cosine) - (down * sine);
            values->y = (across * sine) + (down * cosine);
            return REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y);
        }
        values->x = second ? values->x : args->x;
        values->y = second ? args->x : values->y;
        return REDDO2D_EDIT_BIT(second ? REDDO2D_BONE_Y : REDDO2D_BONE_X);
    case REDDO2D_TOOL_SCALE:
        values->scale_x = second ? values->scale_x : args->x;
        values->scale_y = second ? args->x : values->scale_y;
        return REDDO2D_EDIT_BIT(second ? REDDO2D_BONE_SCALE_Y : REDDO2D_BONE_SCALE_X);
    default:
        values->shear_x = second ? values->shear_x : args->x;
        values->shear_y = second ? args->x : values->shear_y;
        return REDDO2D_EDIT_BIT(second ? REDDO2D_BONE_SHEAR_Y : REDDO2D_BONE_SHEAR_X);
    }
}

// The key of the word `word` among the keys that a tool changes, EDIT_KEYS where it is none of them
static unsigned int edit_key_of(StatementWord word)
{
    unsigned int found = EDIT_KEYS;
    for (unsigned int at = 0u; at < EDIT_KEYS; at += 1u)
    {
        found = statement_word_is(word, s_edit_keys[at]) ? at : found;
    }
    return found;
}

// the value of the key `key` onto `out`
static void edit_key_put(VerbaLinea *out, const Reddo2dPoseValues *values, unsigned int key)
{
    const float numbers[EDIT_KEYS] = {values->x,       values->y,       values->rotation, values->scale_x,
                                      values->scale_y, values->shear_x, values->shear_y,  values->length};
    statement_value_put(out, (double)numbers[key]);
}

int reddo2d_edit_written(const Reddo2dEditCfg *args)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    if ((statement_words_split(args->text, args->length, words, &count) != REDDO2D_READ) || (count < 2u))
    {
        return 0;
    }
    const int region =
        (count > 2u) && statement_word_is(words[0], "attachment") && statement_word_is(words[2], "region");
    if (!region && !statement_word_is(words[0], "bone"))
    {
        return 0;
    }
    unsigned int left = args->changed & (REDDO2D_EDIT_BIT(EDIT_KEYS) - 1u);
    const char *put = args->text;
    const char *const end = args->text + args->length;
    // the keys follow the name of a bone, or the type of a region
    for (unsigned int at = region ? 3u : 2u; (at + 1u) < count; at += 2u)
    {
        const unsigned int key = edit_key_of(words[at]);
        if ((key == EDIT_KEYS) || ((left & REDDO2D_EDIT_BIT(key)) == 0u))
        {
            continue;
        }
        // a quoted value takes its quotes with it
        const StatementWord value = words[at + 1u];
        const int quoted = (value.text > args->text) && (value.text[-1] == '"');
        const char *const from = quoted ? value.text - 1 : value.text;
        const char *const to = value.text + value.length + (quoted ? 1u : 0u);
        // the text before the value is inside the statement, after the last place put
        (void)mmgr_line_put_n(args->out, put, (size_t)(from - put));
        edit_key_put(args->out, args->values_read, key);
        put = to;
        left &= ~REDDO2D_EDIT_BIT(key);
    }
    (void)mmgr_line_put_n(args->out, put, (size_t)(end - put));
    for (unsigned int key = 0u; key < EDIT_KEYS; key += 1u)
    {
        if ((left & REDDO2D_EDIT_BIT(key)) != 0u)
        {
            mmgr_line_ch(args->out, ' ');
            mmgr_line_put(args->out, s_edit_keys[key]);
            mmgr_line_ch(args->out, ' ');
            edit_key_put(args->out, args->values_read, key);
        }
    }
    return mmgr_line_ok(args->out) ? 1 : 0;
}
