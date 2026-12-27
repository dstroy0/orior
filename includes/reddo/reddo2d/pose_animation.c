// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_animation.c: the keys of an animation put on a pose at one time. The keys of a timeline lie together in the
// order of their time, as the read sorts them. A binary search finds the last key at or before the time. The value
// goes from that key to the next through the curve of the key, as the timelines of Spine give it. With a bezier of its
// own, each value goes through its own curve. A bone takes its values from its setup pose: a turn, a place and a shear
// add to it, and a scale multiplies it
#include "cellularum_laboro/cellularum_laboro.h"
#include "draw_order.h"
#include "pose_internal.h"

// the keys of one timeline: the first, and the place after the last
typedef struct
{
    const Reddo2dKey *keys;
    unsigned int first;
    unsigned int end;
} PoseTimeline;

// The last key of the timeline at or before `time`, by a binary search, REDDO2D_NONE where the first comes after it
static unsigned int pose_key_found(const PoseTimeline *timeline, double time)
{
    unsigned int low = timeline->first;
    unsigned int high = timeline->end;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int after = timeline->keys[middle].time > time;
        low = after ? low : (middle + 1u);
        high = after ? middle : high;
    }
    return (low == timeline->first) ? REDDO2D_NONE : (low - 1u);
}

// The share of the way from the key `at` to the next key at `time`, through the curve of the key. A last key holds
// its own value, and the share is 0
static float pose_share(const PoseTimeline *timeline, unsigned int at, double time)
{
    if ((at + 1u) >= timeline->end)
    {
        return 0.0f;
    }
    const Reddo2dKey *const key = &timeline->keys[at];
    // the time of a step lies inside the range of a float
    const float percent = (float)((time - key->time) / (timeline->keys[at + 1u].time - key->time));
    return EMBED_CALL(reddo2d_pose.curved, Reddo2dPoseCfg, .key_read = key, .percent = percent);
}

// A step of a timeline at one time. It holds the timeline and its key at or before the time. Then come the share of
// the way to the next key, and the time. `mix` says how the values go onto the pose
typedef struct
{
    const PoseTimeline *timeline;
    unsigned int at;
    float share;
    double time;
    const PoseMix *mix;
} PoseStep;

// The value `current` of the pose taken to the value `whole` by the alpha of the step. With `adds`, the change `change`
// of the key goes onto it by the alpha, as an additive slider of Spine adds it
static float pose_mixed(const PoseStep *step, float current, float whole, float change)
{
    const PoseMix *const mix = step->mix;
    if ((mix->alpha == 1.0f) && (mix->adds == 0u))
    {
        return whole;
    }
    return current + (((mix->adds != 0u) ? change : (whole - current)) * mix->alpha);
}

// The scale `current` of the pose taken to the scale `whole` by the alpha of the step, with the sign of `whole`. An
// additive slider adds the difference of `whole` from the scale `setup` of the setup pose
static float pose_mixed_scale(const PoseStep *step, float current, float whole, float setup)
{
    const PoseMix *const mix = step->mix;
    if ((mix->alpha == 1.0f) && (mix->adds == 0u))
    {
        return whole;
    }
    if (mix->adds != 0u)
    {
        return current + ((whole - setup) * mix->alpha);
    }
    const float base = (whole < 0.0f) ? -arith_abs_f32(current) : arith_abs_f32(current);
    return base + ((whole - base) * mix->alpha);
}

// The value at the step from `from` at its key to `to` at the next key, through the curve `curve` of the key. A
// bezier of its own goes through its handles, and each other curve goes by the share. At the key itself the value is
// that of the key
static float pose_stepped(const PoseStep *step, unsigned int curve, float from, float to)
{
    const PoseTimeline *const timeline = step->timeline;
    const Reddo2dKey *const key = &timeline->keys[step->at];
    const int last = (step->at + 1u) >= timeline->end;
    if (!last && (key->owned != 0u) && (key->own == REDDO2D_CURVE_BEZIER) && (step->time > key->time))
    {
        return EMBED_CALL(reddo2d_pose.bezier, Reddo2dPoseCfg, .start = key->time,
                          .stop = timeline->keys[step->at + 1u].time, .time = step->time, .from = from, .to = to,
                          .handles_read = key->handles[curve]);
    }
    return (step->share == 0.0f) ? from : (from + ((to - from) * step->share));
}

// the value `value` of the key of the step and of the next, through the curve `curve`
static float pose_between(const PoseStep *step, unsigned int value, unsigned int curve)
{
    const PoseTimeline *const timeline = step->timeline;
    const int last = (step->at + 1u) >= timeline->end;
    const float from = (float)timeline->keys[step->at].value[value];
    const float to = last ? from : (float)timeline->keys[step->at + 1u].value[value];
    return pose_stepped(step, curve, from, to);
}

// The color of the value `value` of the key of the step and of the next, as `count` channels. The channels take the
// curves from `curve` on
static void pose_color_between(const PoseStep *step, unsigned int value, unsigned int count, unsigned int curve,
                               float *channels)
{
    const PoseTimeline *const timeline = step->timeline;
    const int last = (step->at + 1u) >= timeline->end;
    // a color is 32 bits, which the read holds, and a dark color sits in the low 24
    const unsigned int shift = (count == 3u) ? 8u : 0u;
    const unsigned int from = (unsigned int)timeline->keys[step->at].value[value] << shift;
    const unsigned int to = last ? from : ((unsigned int)timeline->keys[step->at + 1u].value[value] << shift);
    for (unsigned int channel = 0u; channel < count; channel += 1u)
    {
        const float one = (float)((from >> (24u - (8u * channel))) & 0xffu) / 255.0f;
        const float other = (float)((to >> (24u - (8u * channel))) & 0xffu) / 255.0f;
        const float whole = pose_stepped(step, curve + channel, one, other);
        // a color mixes with no add, as in Spine
        const float alpha = step->mix->alpha;
        channels[channel] = (alpha == 1.0f) ? whole : (channels[channel] + ((whole - channels[channel]) * alpha));
    }
}

// the key of the step on a timeline of a bone put on its bone
static void pose_bone_put(Reddo2dPose *pose, const PoseStep *step)
{
    const Reddo2dKey *const key = &step->timeline->keys[step->at];
    const unsigned int index = REDDO2D_SKELETON_INDEX(key->target);
    Reddo2dPoseBone *const posed = &pose->bones[index];
    Reddo2dPoseValues *const bone = (step->mix->moved != EMBED_NULL) ? &posed->applied : &posed->local;
    const double *const setup = pose->skeleton->bones[index].value;
    const float first = pose_between(step, 0u, 0u);
    const float second = pose_between(step, 1u, 1u);
    const unsigned int line = key->timeline;
    const int both =
        (line == REDDO2D_TIMELINE_TRANSLATE) || (line == REDDO2D_TIMELINE_SCALE) || (line == REDDO2D_TIMELINE_SHEAR);
    // the second value of a pair, or the one value of a timeline of y
    const float y_value = both ? second : first;
    if (step->mix->moved != EMBED_NULL)
    {
        step->mix->moved[index] = 1u;
    }
    switch (line)
    {
    case REDDO2D_TIMELINE_ROTATE:
        bone->rotation = pose_mixed(step, bone->rotation, (float)setup[REDDO2D_BONE_ROTATION] + first, first);
        break;
    case REDDO2D_TIMELINE_TRANSLATE:
    case REDDO2D_TIMELINE_TRANSLATE_X:
    case REDDO2D_TIMELINE_TRANSLATE_Y:
        bone->x = (line != REDDO2D_TIMELINE_TRANSLATE_Y)
                      ? pose_mixed(step, bone->x, (float)setup[REDDO2D_BONE_X] + first, first)
                      : bone->x;
        bone->y = (line != REDDO2D_TIMELINE_TRANSLATE_X)
                      ? pose_mixed(step, bone->y, (float)setup[REDDO2D_BONE_Y] + y_value, y_value)
                      : bone->y;
        break;
    case REDDO2D_TIMELINE_SCALE:
    case REDDO2D_TIMELINE_SCALE_X:
    case REDDO2D_TIMELINE_SCALE_Y:
        bone->scale_x = (line != REDDO2D_TIMELINE_SCALE_Y)
                            ? pose_mixed_scale(step, bone->scale_x, (float)setup[REDDO2D_BONE_SCALE_X] * first,
                                               (float)setup[REDDO2D_BONE_SCALE_X])
                            : bone->scale_x;
        bone->scale_y = (line != REDDO2D_TIMELINE_SCALE_X)
                            ? pose_mixed_scale(step, bone->scale_y, (float)setup[REDDO2D_BONE_SCALE_Y] * y_value,
                                               (float)setup[REDDO2D_BONE_SCALE_Y])
                            : bone->scale_y;
        break;
    case REDDO2D_TIMELINE_SHEAR:
    case REDDO2D_TIMELINE_SHEAR_X:
    case REDDO2D_TIMELINE_SHEAR_Y:
        bone->shear_x = (line != REDDO2D_TIMELINE_SHEAR_Y)
                            ? pose_mixed(step, bone->shear_x, (float)setup[REDDO2D_BONE_SHEAR_X] + first, first)
                            : bone->shear_x;
        bone->shear_y = (line != REDDO2D_TIMELINE_SHEAR_X)
                            ? pose_mixed(step, bone->shear_y, (float)setup[REDDO2D_BONE_SHEAR_Y] + y_value, y_value)
                            : bone->shear_y;
        break;
    default:
        // an inherit is a code below 5, and goes in steps
        bone->inherit = (unsigned int)key->value[0];
        break;
    }
}

// Whether the key `key` of a deform or of a sequence is one of the attachment of `slot`, as the timelines of Spine find
// it. The attachment is that of the name of the key in the `slot` and the skin of the key. Else it is a linked mesh
// that takes the keys of that mesh, which can be in another `slot`. The read holds that the type of the attachment fits
// the key
static int pose_key_shown(const Reddo2dPose *pose, const Reddo2dPoseSlot *slot, const Reddo2dKey *key)
{
    if (slot->attachment == REDDO2D_NONE)
    {
        return 0;
    }
    const Reddo2dAttachment *attachment = &pose->skeleton->attachments[slot->attachment];
    const int linked =
        (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (attachment->value[REDDO2D_ATTACHMENT_TIMELINES] != 0.0);
    attachment = linked ? &pose->skeleton->attachments[attachment->parent] : attachment;
    return (attachment->skin == key->skin) && (attachment->slot == REDDO2D_SKELETON_INDEX(key->target)) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = attachment->name, .other = key->name,
                      .cap = REDDO2D_CHAIN_BYTES);
}

// The image that the sequence of `attachment` shows `passed` seconds after its key `key`, as SequenceTimeline of Spine
// gives it. The answer is REDDO2D_NONE for an attachment with no sequence
static unsigned int pose_image_shown(const Reddo2dAttachment *attachment, const Reddo2dKey *key, double passed)
{
    if ((attachment->given & (1u << REDDO2D_ATTACHMENT_SEQUENCE_COUNT)) == 0u)
    {
        return REDDO2D_NONE;
    }
    // the read holds the count from 1 to REDDO2D_SEQUENCE_IMAGES
    const unsigned int count = (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT];
    return EMBED_CALL(reddo2d_sequence.image, Reddo2dSequenceCfg, .amounts_read = key->value, .passed = passed,
                      .images = count);
}

// the key of the step on a deform or on a sequence put on the `slot` `slot`, where it shows the attachment of the key
static void pose_attached_put(const Reddo2dPose *pose, const PoseStep *step, Reddo2dPoseSlot *slot)
{
    const Reddo2dKey *const key = &step->timeline->keys[step->at];
    if (!pose_key_shown(pose, slot, key))
    {
        return;
    }
    if (key->timeline == REDDO2D_TIMELINE_DEFORM)
    {
        // the key lies in the table of keys, whose count fits an unsigned int
        slot->deform_key = (unsigned int)(key - pose->skeleton->keys);
        slot->deform_share = pose_stepped(step, 0u, 0.0f, 1.0f);
        return;
    }
    slot->sequence = pose_image_shown(&pose->skeleton->attachments[slot->attachment], key, step->time - key->time);
}

// the key of the step on a timeline of a `slot` put on its `slot`
static void pose_slot_put(Reddo2dPose *pose, const PoseStep *step)
{
    const Reddo2dKey *const key = &step->timeline->keys[step->at];
    const unsigned int index = REDDO2D_SKELETON_INDEX(key->target);
    Reddo2dPoseSlot *const slot = &pose->slots[index];
    switch (key->timeline)
    {
    case REDDO2D_TIMELINE_ATTACHMENT:
        slot->attachment = pose_attachment_found(pose, index, key->name);
        break;
    case REDDO2D_TIMELINE_DEFORM:
    case REDDO2D_TIMELINE_SEQUENCE:
        pose_attached_put(pose, step, slot);
        // a linked mesh of the attachment can show in any other `slot`
        for (unsigned int other = 0u; (pose->skeleton->across != 0u) && (other < pose->skeleton->count.slots);
             other += 1u)
        {
            pose_attached_put(pose, step, &pose->slots[other]);
        }
        return;
    case REDDO2D_TIMELINE_RGBA:
    case REDDO2D_TIMELINE_RGBA2:
        pose_color_between(step, 0u, 4u, 0u, slot->color);
        break;
    case REDDO2D_TIMELINE_ALPHA: {
        const float whole = pose_between(step, 0u, 0u);
        const float alpha = step->mix->alpha;
        slot->color[3] = (alpha == 1.0f) ? whole : (slot->color[3] + ((whole - slot->color[3]) * alpha));
        break;
    }
    default:
        pose_color_between(step, 0u, 3u, 0u, slot->color);
        break;
    }
    if ((key->timeline == REDDO2D_TIMELINE_RGBA2) || (key->timeline == REDDO2D_TIMELINE_RGB2))
    {
        // the dark channels take the curves after the curves of the light color
        pose_color_between(step, 1u, 3u, (key->timeline == REDDO2D_TIMELINE_RGBA2) ? 4u : 3u, slot->dark);
        slot->has_dark = 1u;
    }
}

// the key of the step on a timeline of a constraint put on the values of the constraint `index`
static void pose_constraint_put(Reddo2dPose *pose, const PoseStep *step, unsigned int index)
{
    const Reddo2dKey *const key = &step->timeline->keys[step->at];
    const unsigned int kind = pose->skeleton->constraints[index].kind;
    float *const values = pose->constraint[index];
    static const unsigned int first[REDDO2D_CONSTRAINT_KINDS] = {
        REDDO2D_IK_MIX, REDDO2D_TRANSFORM_MIX_ROTATE, REDDO2D_PATH_MIX_ROTATE, REDDO2D_PHYSICS_MIX, REDDO2D_SLIDER_MIX};
    static const unsigned int count[REDDO2D_CONSTRAINT_KINDS] = {5u, 6u, 3u, 1u, 1u};
    // the values that an additive slider of Spine adds to. Each other value mixes
    const int adding = ((key->timeline == REDDO2D_TIMELINE_MIX) &&
                        ((kind == REDDO2D_CONSTRAINT_TRANSFORM) || (kind == REDDO2D_CONSTRAINT_SLIDER))) ||
                       (key->timeline == REDDO2D_TIMELINE_POSITION) || (key->timeline == REDDO2D_TIMELINE_WIND) ||
                       (key->timeline == REDDO2D_TIMELINE_GRAVITY);
    const PoseMix plain = {.alpha = step->mix->alpha, .adds = adding ? step->mix->adds : 0u};
    PoseStep put = *step;
    put.mix = &plain;
    if (key->timeline == REDDO2D_TIMELINE_MIX)
    {
        for (unsigned int value = 0u; value < count[kind]; value += 1u)
        {
            // the bend, the compress and the stretch of an ik go in steps
            const int stepped = (kind == REDDO2D_CONSTRAINT_IK) && (value >= 2u);
            const float whole = stepped ? (float)key->value[value] : pose_between(step, value, value);
            const unsigned int at = first[kind] + value;
            values[at] = stepped ? whole : pose_mixed(&put, values[at], whole, whole);
        }
        return;
    }
    const unsigned int place = (key->timeline == REDDO2D_TIMELINE_POSITION) ? REDDO2D_PATH_POSITION
                               : (key->timeline == REDDO2D_TIMELINE_TIME)   ? REDDO2D_SLIDER_TIME
                               : (key->timeline == REDDO2D_TIMELINE_SPACING)
                                   ? REDDO2D_PATH_SPACING
                                   : (REDDO2D_PHYSICS_INERTIA + (key->timeline - REDDO2D_TIMELINE_INERTIA));
    if (key->timeline != REDDO2D_TIMELINE_RESET)
    {
        const float whole = pose_between(step, 0u, 0u);
        values[place] = pose_mixed(&put, values[place], whole, whole);
    }
}

// The draw order at the keys of one time, from `first` to `end`, as DrawOrderTimeline of Spine gives it. Each key
// moves its `slot` by its places, and the `slot` records that no key moves fill the places left, in their order
static void pose_order_put(Reddo2dPose *pose, const Reddo2dKey *keys, unsigned int first, unsigned int end)
{
    const unsigned int slots = pose->skeleton->count.slots;
    long long places[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        places[slot] = DRAW_ORDER_UNMOVED;
    }
    for (unsigned int at = first; at < end; at += 1u)
    {
        const unsigned int slot = REDDO2D_SKELETON_INDEX(keys[at].target);
        // a place in the draw order is a whole number far inside 32 bits
        places[slot] = (long long)slot + (long long)keys[at].value[0];
    }
    draw_order_made(places, slots, pose->order);
}

// The keys of the draw order from `first` to `end`, which go by time: the keys of the last time at or before `time`
// put on the pose
static void pose_orders_put(Reddo2dPose *pose, const Reddo2dKey *keys, unsigned int first, unsigned int end,
                            double time)
{
    const PoseTimeline timeline = {.keys = keys, .first = first, .end = end};
    const unsigned int last = pose_key_found(&timeline, time);
    if (last == REDDO2D_NONE)
    {
        return;
    }
    unsigned int from = last;
    while ((from > first) && (keys[from - 1u].time == keys[last].time))
    {
        from -= 1u;
    }
    pose_order_put(pose, keys, from, last + 1u);
}

void reddo2d_pose_animated(const Reddo2dPoseCfg *args)
{
    static const PoseMix s_whole = {.alpha = 1.0f};
    // the keys go onto the values that the sliders of the last world did not change
    pose_slid_undone(args->pose);
    pose_animation_put(args, &s_whole);
}

void pose_animation_put(const Reddo2dPoseCfg *args, const PoseMix *mix)
{
    Reddo2dPose *const pose = args->pose;
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    const Reddo2dKey *const keys = &skeleton->keys[animation->first_key];
    unsigned int at = 0u;
    while (at < animation->keys)
    {
        const unsigned int line = keys[at].timeline;
        const int whole = (line == REDDO2D_TIMELINE_DRAWORDER) || (line == REDDO2D_TIMELINE_EVENT);
        const int attached = REDDO2D_TIMELINE_ATTACHED(line);
        const int foldered = line == REDDO2D_TIMELINE_FOLDER;
        unsigned int end = at + 1u;
        // the deform keys and the sequence keys of one `slot` make a timeline for each attachment that they name
        while ((end < animation->keys) && (keys[end].timeline == line) &&
               (whole || ((keys[end].target == keys[at].target) &&
                          (!foldered || (draw_order_folder_order(&keys[end], &keys[at]) == 0)) &&
                          ((!attached) || ((keys[end].skin == keys[at].skin) &&
                                           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = keys[end].name,
                                                      .other = keys[at].name, .cap = REDDO2D_CHAIN_BYTES))))))
        {
            end += 1u;
        }
        const PoseTimeline timeline = {.keys = keys, .first = at, .end = end};
        const unsigned int key = whole ? REDDO2D_NONE : pose_key_found(&timeline, args->time);
        // a sequence shows its images in time, also with Stepped on
        const int holds = (args->stepped != 0u) && (key != REDDO2D_NONE) && (line != REDDO2D_TIMELINE_SEQUENCE);
        const double time = holds ? keys[key].time : args->time;
        const float share = (key == REDDO2D_NONE) ? 0.0f : pose_share(&timeline, key, time);
        const PoseStep step = {&timeline, key, share, time, mix};
        const unsigned int kind = REDDO2D_SKELETON_KIND(keys[at].target);
        if (line == REDDO2D_TIMELINE_DRAWORDER)
        {
            pose_orders_put(pose, keys, at, end, args->time);
        }
        else if (foldered)
        {
            // the slots of a folder with no key yet keep the order that the draw order gives them
            if (key != REDDO2D_NONE)
            {
                draw_order_folder_put(&keys[key], skeleton->count.slots, pose->order);
            }
        }
        else if ((key != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_BONE))
        {
            pose_bone_put(pose, &step);
        }
        else if ((key != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_SLOT))
        {
            pose_slot_put(pose, &step);
        }
        else if ((key != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_CONSTRAINT))
        {
            pose_constraint_put(pose, &step, REDDO2D_SKELETON_INDEX(keys[at].target));
        }
        else if ((key != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_EVERY))
        {
            // the key goes to each physics constraint whose value is global
            for (unsigned int each = 0u; each < skeleton->count.constraints; each += 1u)
            {
                if (EMBED_CALL(reddo2d_skeleton.global, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                               .constraint = each, .timeline = line))
                {
                    pose_constraint_put(pose, &step, each);
                }
            }
        }
        at = end;
    }
}
