// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_bone.c: the Create tool and the bone length tool of Spine. Create puts a new bone under its parent, at the place
// of the press. The drag from there points the bone at the pointer and gives it its length. The same drag puts a bone
// that the skeleton has in a new place, as Alt with Create does.
//
// The length tool takes the tip of a bone along the axis x of the bone. Each selected bone takes the same change of its
// length, and with Alt each child bone moves along that axis by the same amount.
// A tool on several selected bones follows the first of them. The way of the pointer goes from the axes of that bone
// onto the axes of each other bone.
// The write puts the new values of some bones into their statements as one run of the text. Another write puts one key
// of the properties into them
#include "edit_internal.h"
#include "skeleton_internal.h"

#include "memoria_operor/memoria_operor.h"

// the least determinant and the least length of an axis that a division takes
#define BONE_SMALL 0.0001f
// the names of a new bone: under a parent, and the first bone of a skeleton
#define BONE_STEM "bone"
#define BONE_ROOT "root"
// the codes of `inherit`, and the sets of its three checks
#define EDIT_INHERITS 5u
#define EDIT_CHECK_SETS 8u

unsigned int edit_bone_line(const Reddo2dSkeleton *skeleton, unsigned int parent)
{
    unsigned char under[REDDO2D_BONES] = {0u};
    unsigned int last = 0u;
    // a parent stands before its children in the table
    for (unsigned int at = parent; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int own = skeleton->bones[at].parent;
        under[at] = ((at == parent) || ((own != REDDO2D_NONE) && (under[own] != 0u))) ? 1u : 0u;
        last = ((under[at] != 0u) && (skeleton->bones[at].line > last)) ? skeleton->bones[at].line : last;
    }
    return last + 1u;
}

// The name of the new bone under the bone `parent` into `name`, or that of the first bone of a skeleton. 1, or 0 where
// it is too long or no name is free
static int bone_named(const Reddo2dSkeleton *skeleton, unsigned int parent, char *name)
{
    char stem[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(stem, EMBED_SIZEOF(stem));
    const int first = parent == REDDO2D_NONE;
    mmgr_line_put(&line, first ? BONE_ROOT : skeleton->bones[parent].name);
    mmgr_line_put(&line, first ? "" : "." BONE_STEM);
    return (mmgr_line_ok(&line) != EMBED_FALSE) && edit_name_free(skeleton, stem, 1u, name);
}

int reddo2d_edit_bone_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dPose *const pose = args->pose_read;
    const int first = args->bone == REDDO2D_NONE;
    char name[REDDO2D_CHAIN_BYTES];
    if ((skeleton->count.bones >= REDDO2D_BONES) ||
        (first ? (skeleton->count.bones != 0u) : (args->bone >= skeleton->count.bones)) ||
        !bone_named(skeleton, args->bone, name))
    {
        return 0;
    }
    // the place of the press in the axes of the parent. The first bone takes the axes of the pose
    const Reddo2dPoseBone *const parent = first ? EMBED_NULL : &pose->bones[args->bone];
    const float across = args->x - (first ? pose->x : parent->world_x);
    const float down = args->y - (first ? pose->y : parent->world_y);
    const float whole = first ? 1.0f : ((parent->a * parent->d) - (parent->b * parent->c));
    if (arith_abs_f32(whole) <= BONE_SMALL)
    {
        return 0;
    }
    const float x = first ? across : (((across * parent->d) - (down * parent->b)) / whole);
    const float y = first ? down : (((down * parent->a) - (across * parent->c)) / whole);
    EditWalk walk = {.line = 1u};
    edit_walked(args, &walk, first ? edit_skin_line(skeleton) : edit_bone_line(skeleton, args->bone), 0);
    const int ends = walk.at >= args->length;
    if (ends && (args->length != 0u) && (args->text[args->length - 1u] != '\n'))
    {
        // a statement after an open last line begins a line of its own
        mmgr_line_ch(args->out, '\n');
    }
    mmgr_line_put(args->out, "bone ");
    statement_name_put(args->out, name);
    mmgr_line_put(args->out, " x ");
    statement_value_put(args->out, (double)edit_rounded(x, EDIT_DRAG));
    mmgr_line_put(args->out, " y ");
    statement_value_put(args->out, (double)edit_rounded(y, EDIT_DRAG));
    mmgr_line_ch(args->out, '\n');
    args->places_out[0] = ends ? 0u : walk.line;
    args->places_out[1] = args->places_out[0];
    *args->lines_out = walk.line;
    return mmgr_line_ok(args->out) != EMBED_FALSE;
}

// the bone `at` of `pose` in the world from the values `values`
static void bone_posed(Reddo2dPose *pose, unsigned int at, const Reddo2dPoseValues *values)
{
    pose->bones[at].local = *values;
    pose->bones[at].applied = *values;
    pose_bone_world(pose, at);
}

unsigned int reddo2d_edit_bone_drawn(const Reddo2dEditCfg *args)
{
    Reddo2dPose *const pose = args->poses;
    const Reddo2dPoseBone *const bone = &pose->bones[args->bone];
    Reddo2dPoseValues *const values = args->values_out;
    const float from_x = args->places_read[0];
    const float from_y = args->places_read[1];
    Reddo2dEditDrag drag;
    bone_posed(pose, args->bone, args->values_read);
    EMBED_CALL(reddo2d_edit_begun, Reddo2dEditCfg, .pose_read = pose, .bone = args->bone,
               .tool = REDDO2D_TOOL_TRANSLATE, .axes = REDDO2D_AXES_PARENT, .x = bone->world_x, .y = bone->world_y,
               .drag = &drag);
    const unsigned int place =
        EMBED_CALL(reddo2d_edit_moved, Reddo2dEditCfg, .drag = &drag, .x = from_x, .y = from_y, .values_out = values);
    const float across = args->x - from_x;
    const float down = args->y - from_y;
    const float far = arith_hypot_f32(across, down);
    values->length = 0.0f;
    if (far > args->grip)
    {
        bone_posed(pose, args->bone, values);
        EMBED_CALL(reddo2d_edit_begun, Reddo2dEditCfg, .pose_read = pose, .bone = args->bone,
                   .tool = REDDO2D_TOOL_ROTATE, .axes = REDDO2D_AXES_WORLD, .x = from_x, .y = from_y, .drag = &drag);
        const unsigned int turn = EMBED_CALL(reddo2d_edit_values_put, Reddo2dEditCfg, .pose_read = pose, .drag = &drag,
                                             .tool = REDDO2D_TOOL_ROTATE, .axes = REDDO2D_AXES_WORLD,
                                             .x = arith_atan2_f32(down, across) * POSE_DEGREES, .values_out = values);
        (void)edit_values_rounded(values, values, turn);
        // the scale of the axis x in the world shares the way to the pointer
        bone_posed(pose, args->bone, values);
        const float stretch = arith_hypot_f32(bone->a, bone->c);
        values->length = (stretch > BONE_SMALL) ? edit_rounded(far / stretch, EDIT_DRAG) : 0.0f;
    }
    return place | REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) | REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH);
}

// The axes that the tool of `drag` counts a way along: those of the bone, of its parent, or of the world. Translate
// counts along the turn of the bone in the units of its parent. Scale and Shear always count along the axes of the
// bone. Axes with no inverse give way to those of the world
static PoseMatrix bone_axes(const Reddo2dEditDrag *drag)
{
    const PoseMatrix plain = {.a = 1.0f, .d = 1.0f};
    const int scales = drag->tool >= REDDO2D_TOOL_SCALE;
    const int local = scales || (drag->axes == REDDO2D_AXES_LOCAL);
    const int translates = drag->tool == REDDO2D_TOOL_TRANSLATE;
    const Reddo2dEditMatrix *const from = (local && !translates) ? &drag->world : &drag->parent;
    const float cosine = (local && translates) ? pose_cos(drag->local.rotation) : 1.0f;
    const float sine = (local && translates) ? pose_sin(drag->local.rotation) : 0.0f;
    const PoseMatrix axes = {.a = (from->a * cosine) + (from->b * sine),
                             .b = (from->b * cosine) - (from->a * sine),
                             .c = (from->c * cosine) + (from->d * sine),
                             .d = (from->d * cosine) - (from->c * sine)};
    const int whole = arith_abs_f32((axes.a * axes.d) - (axes.b * axes.c)) > BONE_SMALL;
    return (whole && (scales || (drag->axes != REDDO2D_AXES_WORLD))) ? axes : plain;
}

int reddo2d_edit_bone_axed(const Reddo2dEditCfg *args)
{
    const PoseMatrix axes = bone_axes(args->drag_read);
    const float along[2] = {arith_hypot_f32(axes.a, axes.c), arith_hypot_f32(axes.b, axes.d)};
    if ((along[0] < BONE_SMALL) || (along[1] < BONE_SMALL))
    {
        return 0;
    }
    args->transform_out[0] = axes.a / along[0];
    args->transform_out[1] = axes.c / along[0];
    args->transform_out[2] = axes.b / along[1];
    args->transform_out[3] = axes.d / along[1];
    return 1;
}

// the way `across`, `down` in the world as two numbers along `axes`, into `way`
static void bone_way(PoseMatrix axes, float across, float down, float *way)
{
    const float inverse = 1.0f / ((axes.a * axes.d) - (axes.b * axes.c));
    way[0] = ((across * axes.d) - (down * axes.b)) * inverse;
    way[1] = ((down * axes.a) - (across * axes.c)) * inverse;
}

unsigned int reddo2d_edit_bone_followed(const Reddo2dEditCfg *args)
{
    const Reddo2dEditDrag *const lead = args->drag;
    Reddo2dEditDrag own = *args->drag_read;
    const PoseMatrix from_axes = bone_axes(lead);
    const PoseMatrix to_axes = bone_axes(&own);
    float x = own.from_x;
    float y = own.from_y;
    float grip = args->grip;
    if (lead->tool == REDDO2D_TOOL_TRANSLATE)
    {
        float way[2];
        bone_way(from_axes, lead->last_x - lead->from_x, lead->last_y - lead->from_y, way);
        x += (to_axes.a * way[0]) + (to_axes.b * way[1]);
        y += (to_axes.c * way[0]) + (to_axes.d * way[1]);
    }
    else if (lead->tool == REDDO2D_TOOL_SCALE)
    {
        float from[2];
        float to[2];
        bone_way(from_axes, lead->from_x - lead->world.x, lead->from_y - lead->world.y, from);
        bone_way(from_axes, lead->last_x - lead->world.x, lead->last_y - lead->world.y, to);
        const float lengths[2] = {arith_hypot_f32(from_axes.a, from_axes.c), arith_hypot_f32(from_axes.b, from_axes.d)};
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            // an axis that keeps its scale on the first bone keeps it on each
            const int keeps = (arith_abs_f32(from[axis]) * lengths[axis]) <= args->grip;
            from[axis] = keeps ? 1.0f : from[axis];
            to[axis] = keeps ? 1.0f : to[axis];
        }
        own.from_x = own.world.x + (to_axes.a * from[0]) + (to_axes.b * from[1]);
        own.from_y = own.world.y + (to_axes.c * from[0]) + (to_axes.d * from[1]);
        x = own.world.x + (to_axes.a * to[0]) + (to_axes.b * to[1]);
        y = own.world.y + (to_axes.c * to[0]) + (to_axes.d * to[1]);
        grip = 0.0f;
    }
    else
    {
        // the turn is that of the first bone on its own axes, or in the world
        const int world = lead->axes == REDDO2D_AXES_WORLD;
        const float flips = (edit_turn_sign(lead) == edit_turn_sign(&own)) ? 1.0f : -1.0f;
        own.turned = lead->turned * (world ? 1.0f : flips);
        own.shear_x = lead->shear_x;
    }
    own.last_x = x;
    own.last_y = y;
    return EMBED_CALL(reddo2d_edit_moved, Reddo2dEditCfg, .drag = &own, .x = x, .y = y, .grip = grip,
                      .keep = args->keep, .values_out = args->values_out);
}

// 1 where the bits of `picks` name the bone `bone`
int edit_bone_picked(const unsigned long long *picks, unsigned int bone)
{
    return (bone < REDDO2D_BONES) && (((picks[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL);
}

int reddo2d_edit_bone_stretched(const Reddo2dEditCfg *args)
{
    Reddo2dPose *const pose = args->poses;
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dPoseBone *const bone = &pose->bones[args->bone];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->changed_out, .val = 0,
               .bytes = REDDO2D_BONES * EMBED_SIZEOF(unsigned int));
    const float whole = (bone->a * bone->d) - (bone->b * bone->c);
    if (arith_abs_f32(whole) <= BONE_SMALL)
    {
        return 0;
    }
    // the way of the pointer along the axis x of the bone
    const float across = args->x - args->places_read[0];
    const float down = args->y - args->places_read[1];
    const float along = ((across * bone->d) - (down * bone->b)) / whole;
    float grown[REDDO2D_BONES];
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        Reddo2dPoseValues *const local = &pose->bones[at].local;
        const int picked = edit_bone_picked(args->vertex_picks, at);
        // a length is 0 at least
        const float length =
            picked ? edit_rounded(arith_max_f32(local->length + along, 0.0f), EDIT_DRAG) : local->length;
        grown[at] = length - local->length;
        local->length = length;
        args->changed_out[at] = picked ? REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH) : 0u;
        const unsigned int parent = skeleton->bones[at].parent;
        // a parent stands before its children in the table, and its change comes first
        const int carried = ((args->keep & REDDO2D_EDIT_ALONE) != 0u) && edit_bone_picked(args->vertex_picks, parent);
        local->x = carried ? edit_rounded(local->x + grown[parent], EDIT_DRAG) : local->x;
        args->changed_out[at] |= carried ? REDDO2D_EDIT_BIT(REDDO2D_BONE_X) : 0u;
    }
    return 1;
}

int reddo2d_edit_bone_written(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    EditWalk walk = {.line = 1u};
    int written = 1;
    int begun = 0;
    // the bones stand in the order of the text
    for (unsigned int at = 0u; written && (at < skeleton->count.bones); at += 1u)
    {
        if (args->changed_read[at] == 0u)
        {
            continue;
        }
        edit_walked(args, &walk, skeleton->bones[at].line, begun);
        args->places_out[0] = begun ? args->places_out[0] : walk.line;
        begun = 1;
        written = edit_walk_statement(args, &walk, &args->pose_read->bones[at].local, args->changed_read[at]);
    }
    args->places_out[1] = (walk.at < args->length) ? walk.line : 0u;
    return written && begun && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

// The statements of the picked bones, or of the picked slots with `slots` at 1, each with its new value for the key
static int bone_statements_keyed(const Reddo2dEditCfg *args, int slots)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    EditWalk walk = {.line = 1u};
    int written = 1;
    int begun = 0;
    const unsigned int count = slots ? skeleton->count.slots : skeleton->count.bones;
    // the bones stand in the order of the text, and so do the slots
    for (unsigned int at = 0u; written && (at < count); at += 1u)
    {
        if (!edit_bone_picked(args->vertex_picks, at))
        {
            continue;
        }
        edit_walked(args, &walk, slots ? skeleton->slots[at].line : skeleton->bones[at].line, begun);
        args->places_out[0] = begun ? args->places_out[0] : walk.line;
        begun = 1;
        const unsigned int from = walk.at;
        edit_walked(args, &walk, walk.line + 1u, 0);
        const int ended = (walk.at > from) && (args->text[walk.at - 1u] == '\n');
        const Reddo2dEditCfg statement = {.text = args->text + from,
                                          .length = walk.at - from - (ended ? 1u : 0u),
                                          .key_word = args->key_word,
                                          .value_word = args->words_read[at],
                                          .out = args->out};
        written = slots ? reddo2d_edit_keyed(&statement) : edit_bone_keyed(&statement);
        if (ended)
        {
            mmgr_line_ch(args->out, '\n');
        }
    }
    args->places_out[1] = (walk.at < args->length) ? walk.line : 0u;
    return written && begun && (mmgr_line_ok(args->out) != EMBED_FALSE);
}

int reddo2d_edit_bone_keyed(const Reddo2dEditCfg *args)
{
    return bone_statements_keyed(args, 0);
}

_Static_assert(REDDO2D_SLOTS <= REDDO2D_BONES, "edit_bone.c: the bits of the picked slots fit those of the bones");

int reddo2d_edit_slots_keyed(const Reddo2dEditCfg *args)
{
    return bone_statements_keyed(args, 1);
}

unsigned int reddo2d_edit_bone_checks(const Reddo2dEditCfg *args)
{
    static const unsigned int s_checks[EDIT_INHERITS] = {
        REDDO2D_EDIT_ROTATION | REDDO2D_EDIT_SCALE | REDDO2D_EDIT_REFLECTION, 0u, REDDO2D_EDIT_SCALE,
        REDDO2D_EDIT_ROTATION | REDDO2D_EDIT_REFLECTION, REDDO2D_EDIT_ROTATION};
    return (args->options < EDIT_INHERITS) ? s_checks[args->options] : s_checks[REDDO2D_INHERIT_NORMAL];
}

unsigned int reddo2d_edit_bone_coded(const Reddo2dEditCfg *args)
{
    // The code for each set of the bits. A bone with its rotation and its scale takes the reflection too, and one with
    // no rotation takes none
    static const unsigned int s_codes[EDIT_CHECK_SETS] = {
        REDDO2D_INHERIT_ONLY_TRANSLATION,          REDDO2D_INHERIT_NO_SCALE_OR_REFLECTION,
        REDDO2D_INHERIT_NO_ROTATION_OR_REFLECTION, REDDO2D_INHERIT_NORMAL,
        REDDO2D_INHERIT_ONLY_TRANSLATION,          REDDO2D_INHERIT_NO_SCALE,
        REDDO2D_INHERIT_NO_ROTATION_OR_REFLECTION, REDDO2D_INHERIT_NORMAL};
    return s_codes[args->options & (EDIT_CHECK_SETS - 1u)];
}

const char *reddo2d_edit_bone_inherited(const Reddo2dEditCfg *args)
{
    const unsigned int code = reddo2d_edit_bone_coded(args);
    return (code != REDDO2D_INHERIT_NORMAL) ? skeleton_words()[SKELETON_WORDS_INHERIT].words[code] : EMBED_NULL;
}
